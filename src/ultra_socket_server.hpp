#pragma once

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/mman.h>
#include <pthread.h>
#include <sched.h>
#include <atomic>
#include <vector>
#include <queue>
#include <memory>
#include <functional>
#include <chrono>
#include <iostream>
#include <cstring>
#include <thread>
#include <mutex>
#include <condition_variable>

// Performance tuning constants
constexpr size_t MAX_CONNECTIONS = 10000;
constexpr size_t BUFFER_SIZE = 8192;
constexpr size_t BATCH_SIZE = 64;
constexpr int EPOLL_MAX_EVENTS = 1024;

// High-resolution timer
using Clock = std::chrono::high_resolution_clock;
using TimePoint = Clock::time_point;
using Duration = std::chrono::nanoseconds;

// Lock-free message structure
struct Message {
    uint64_t timestamp;
    uint32_t sequence;
    uint32_t size;
    char data[BUFFER_SIZE];
    
    Message() : timestamp(0), sequence(0), size(0) {}
};

// Memory pool for zero-allocation message handling
class MessagePool {
private:
    std::vector<Message*> pools_;
    std::vector<size_t> pool_indexes_;
    size_t pool_size_;
    size_t num_pools_;
    std::mutex pool_mutex_;
    
public:
    MessagePool(size_t pool_size = 1000, size_t num_pools = 4);
    ~MessagePool();
    Message* allocate();
    void deallocate(Message* msg);
};

// Ultra-high frequency socket server
class UltraSocketServer {
private:
    int server_fd_;
    int epoll_fd_;
    std::atomic<bool> running_;
    std::vector<std::thread> worker_threads_;
    std::unique_ptr<MessagePool> message_pool_;
    
    // Performance monitoring
    std::atomic<uint64_t> total_messages_;
    std::atomic<uint64_t> total_latency_ns_;
    std::atomic<uint64_t> min_latency_ns_;
    std::atomic<uint64_t> max_latency_ns_;
    
    // Thread management
    void set_thread_affinity(int cpu_core);
    void worker_thread_function(int thread_id);
    void accept_connections();
    void handle_client_data(int client_fd);
    
    // Performance optimization
    void optimize_socket_options(int fd);
    void setup_huge_pages();
    
public:
    UltraSocketServer();
    ~UltraSocketServer();
    
    bool initialize(int port, int num_worker_threads = 4);
    void start();
    void stop();
    
    // Performance statistics
    void print_statistics();
    double get_average_latency_us();
    uint64_t get_total_messages();
}; 