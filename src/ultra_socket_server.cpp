#include "ultra_socket_server.hpp"
#include <sys/resource.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <errno.h>
#include <cassert>

// MessagePool implementation
MessagePool::MessagePool(size_t pool_size, size_t num_pools) 
    : pool_size_(pool_size), num_pools_(num_pools) {
    
    pools_.reserve(num_pools);
    pool_indexes_.resize(num_pools, 0);
    
    for (size_t i = 0; i < num_pools; ++i) {
        pools_.push_back(new Message[pool_size]);
    }
}

MessagePool::~MessagePool() {
    for (auto pool : pools_) {
        delete[] pool;
    }
}

Message* MessagePool::allocate() {
    // Round-robin allocation across pools to reduce contention
    static std::atomic<size_t> current_pool{0};
    size_t pool_idx = current_pool.fetch_add(1) % num_pools_;
    
    std::lock_guard<std::mutex> lock(pool_mutex_);
    size_t idx = pool_indexes_[pool_idx] % pool_size_;
    pool_indexes_[pool_idx]++;
    return &pools_[pool_idx][idx];
}

void MessagePool::deallocate(Message* msg) {
    // No-op for memory pool - messages are reused
    (void)msg;
}

// UltraSocketServer implementation
UltraSocketServer::UltraSocketServer() 
    : server_fd_(-1), epoll_fd_(-1), running_(false),
      total_messages_(0), total_latency_ns_(0),
      min_latency_ns_(UINT64_MAX), max_latency_ns_(0) {
    
    message_pool_ = std::unique_ptr<MessagePool>(new MessagePool());
}

UltraSocketServer::~UltraSocketServer() {
    stop();
    if (server_fd_ >= 0) close(server_fd_);
    if (epoll_fd_ >= 0) close(epoll_fd_);
}

void UltraSocketServer::setup_huge_pages() {
    // Try to enable huge pages for better TLB performance
    struct rlimit rlim;
    if (getrlimit(RLIMIT_MEMLOCK, &rlim) == 0) {
        rlim.rlim_cur = rlim.rlim_max;
        setrlimit(RLIMIT_MEMLOCK, &rlim);
    }
}

void UltraSocketServer::optimize_socket_options(int fd) {
    // Set TCP_NODELAY to disable Nagle's algorithm
    int flag = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));
    
    // Set SO_REUSEADDR
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &flag, sizeof(flag));
    
    // Set SO_REUSEPORT for better load distribution
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &flag, sizeof(flag));
    
    // Set send and receive buffer sizes
    int buffer_size = 1024 * 1024; // 1MB
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &buffer_size, sizeof(buffer_size));
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &buffer_size, sizeof(buffer_size));
    
    // Set non-blocking mode
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

bool UltraSocketServer::initialize(int port, int num_worker_threads) {
    setup_huge_pages();
    
    // Create server socket
    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0) {
        std::cerr << "Failed to create socket: " << strerror(errno) << std::endl;
        return false;
    }
    
    optimize_socket_options(server_fd_);
    
    // Bind to port
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(server_fd_, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Failed to bind: " << strerror(errno) << std::endl;
        return false;
    }
    
    // Listen for connections
    if (listen(server_fd_, SOMAXCONN) < 0) {
        std::cerr << "Failed to listen: " << strerror(errno) << std::endl;
        return false;
    }
    
    // Create epoll instance
    epoll_fd_ = epoll_create1(0);
    if (epoll_fd_ < 0) {
        std::cerr << "Failed to create epoll: " << strerror(errno) << std::endl;
        return false;
    }
    
    // Add server socket to epoll
    struct epoll_event ev;
    ev.events = EPOLLIN;
    ev.data.ptr = nullptr;
    epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, server_fd_, &ev);
    
    // Create worker threads
    worker_threads_.reserve(num_worker_threads);
    for (int i = 0; i < num_worker_threads; ++i) {
        worker_threads_.emplace_back(&UltraSocketServer::worker_thread_function, this, i);
    }
    
    std::cout << "Ultra-high frequency socket server initialized on port " << port << std::endl;
    std::cout << "Worker threads: " << num_worker_threads << std::endl;
    
    return true;
}

void UltraSocketServer::set_thread_affinity(int cpu_core) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_core, &cpuset);
    
    pthread_t current_thread = pthread_self();
    if (pthread_setaffinity_np(current_thread, sizeof(cpu_set_t), &cpuset) != 0) {
        std::cerr << "Failed to set thread affinity for core " << cpu_core << std::endl;
    }
}

void UltraSocketServer::worker_thread_function(int thread_id) {
    // Set thread affinity to specific CPU core
    set_thread_affinity(thread_id);
    
    // Set real-time priority
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO);
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &param);
    
    std::cout << "Worker thread " << thread_id << " started on CPU " << thread_id << std::endl;
    
    struct epoll_event events[EPOLL_MAX_EVENTS];
    
    while (running_) {
        int nfds = epoll_wait(epoll_fd_, events, EPOLL_MAX_EVENTS, 1); // 1ms timeout
        
        if (nfds < 0) {
            if (errno == EINTR) continue;
            std::cerr << "epoll_wait error: " << strerror(errno) << std::endl;
            break;
        }
        
        // Process events in batch for better performance
        for (int i = 0; i < nfds; ++i) {
            if (events[i].data.ptr == nullptr) {
                // Server socket event - accept new connections
                accept_connections();
            } else {
                // Client socket event
                int client_fd = *(int*)events[i].data.ptr;
                if (events[i].events & EPOLLIN) {
                    handle_client_data(client_fd);
                }
            }
        }
    }
}

void UltraSocketServer::accept_connections() {
    while (true) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_fd = accept(server_fd_, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            std::cerr << "Failed to accept connection: " << strerror(errno) << std::endl;
            break;
        }
        
        optimize_socket_options(client_fd);
        
        // Add client to epoll
        struct epoll_event ev;
        ev.events = EPOLLIN | EPOLLET; // Edge-triggered
        int* client_ptr = new int(client_fd);
        ev.data.ptr = client_ptr;
        epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client_fd, &ev);
        
        std::cout << "New client connected: " << inet_ntoa(client_addr.sin_addr) 
                  << ":" << ntohs(client_addr.sin_port) << std::endl;
    }
}

void UltraSocketServer::handle_client_data(int client_fd) {
    static char buffer[BUFFER_SIZE];
    
    while (true) {
        ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer), MSG_DONTWAIT);
        if (bytes_read <= 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            // Client disconnected
            close(client_fd);
            break;
        }
        
        // Process message with latency measurement
        auto start_time = Clock::now();
        
        // Allocate message from pool
        Message* msg = message_pool_->allocate();
        msg->timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(
            start_time.time_since_epoch()).count();
        msg->sequence = total_messages_.fetch_add(1);
        msg->size = static_cast<uint32_t>(bytes_read);
        memcpy(msg->data, buffer, bytes_read);
        
        // Echo back for latency measurement
        send(client_fd, buffer, bytes_read, MSG_NOSIGNAL);
        
        auto end_time = Clock::now();
        auto latency_ns = std::chrono::duration_cast<Duration>(end_time - start_time).count();
        
        // Update statistics atomically
        total_latency_ns_.fetch_add(static_cast<uint64_t>(latency_ns));
        
        uint64_t current_min = min_latency_ns_.load();
        while (static_cast<uint64_t>(latency_ns) < current_min && 
               !min_latency_ns_.compare_exchange_weak(current_min, static_cast<uint64_t>(latency_ns)));
        
        uint64_t current_max = max_latency_ns_.load();
        while (static_cast<uint64_t>(latency_ns) > current_max && 
               !max_latency_ns_.compare_exchange_weak(current_max, static_cast<uint64_t>(latency_ns)));
        
        // Deallocate message back to pool
        message_pool_->deallocate(msg);
    }
}

void UltraSocketServer::start() {
    running_ = true;
    std::cout << "Ultra-high frequency socket server started" << std::endl;
}

void UltraSocketServer::stop() {
    running_ = false;
    
    for (auto& thread : worker_threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    
    std::cout << "Ultra-high frequency socket server stopped" << std::endl;
}

double UltraSocketServer::get_average_latency_us() {
    uint64_t total = total_messages_.load();
    if (total == 0) return 0.0;
    
    uint64_t total_latency = total_latency_ns_.load();
    return static_cast<double>(total_latency) / total / 1000.0; // Convert to microseconds
}

uint64_t UltraSocketServer::get_total_messages() {
    return total_messages_.load();
}

void UltraSocketServer::print_statistics() {
    uint64_t total = total_messages_.load();
    uint64_t min_latency = min_latency_ns_.load();
    uint64_t max_latency = max_latency_ns_.load();
    
    std::cout << "\n=== Performance Statistics ===" << std::endl;
    std::cout << "Total messages: " << total << std::endl;
    std::cout << "Average latency: " << get_average_latency_us() << " us" << std::endl;
    std::cout << "Min latency: " << min_latency / 1000.0 << " us" << std::endl;
    std::cout << "Max latency: " << max_latency / 1000.0 << " us" << std::endl;
    std::cout << "=============================" << std::endl;
} 