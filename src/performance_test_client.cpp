#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <iostream>
#include <chrono>
#include <vector>
#include <thread>
#include <atomic>
#include <cstring>
#include <iomanip>
#include <mutex>
#include <algorithm>

using Clock = std::chrono::high_resolution_clock;
using TimePoint = Clock::time_point;
using Duration = std::chrono::nanoseconds;

struct TestResult {
    uint64_t sequence;
    uint64_t send_time_ns;
    uint64_t receive_time_ns;
    uint64_t latency_ns;
};

class PerformanceTestClient {
private:
    std::string server_ip_;
    int server_port_;
    int client_fd_;
    std::atomic<uint64_t> sequence_counter_{0};
    std::vector<TestResult> results_;
    std::mutex results_mutex_;
    
public:
    PerformanceTestClient(const std::string& server_ip, int server_port)
        : server_ip_(server_ip), server_port_(server_port), client_fd_(-1) {}
    
    ~PerformanceTestClient() {
        if (client_fd_ >= 0) close(client_fd_);
    }
    
    bool connect() {
        client_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (client_fd_ < 0) {
            std::cerr << "Failed to create socket" << std::endl;
            return false;
        }
        
        // Optimize socket options
        int flag = 1;
        setsockopt(client_fd_, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));
        
        struct sockaddr_in server_addr;
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(server_port_);
        inet_pton(AF_INET, server_ip_.c_str(), &server_addr.sin_addr);
        
        if (::connect(client_fd_, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
            std::cerr << "Failed to connect to server" << std::endl;
            return false;
        }
        
        std::cout << "Connected to server " << server_ip_ << ":" << server_port_ << std::endl;
        return true;
    }
    
    void run_latency_test(int num_messages, int message_size) {
        if (client_fd_ < 0) {
            std::cerr << "Not connected to server" << std::endl;
            return;
        }
        
        std::cout << "Starting latency test: " << num_messages << " messages, " 
                  << message_size << " bytes each" << std::endl;
        
        results_.clear();
        results_.reserve(num_messages);
        
        std::vector<char> send_buffer(message_size);
        std::vector<char> recv_buffer(message_size);
        
        // Fill buffer with test data
        for (int i = 0; i < message_size; ++i) {
            send_buffer[i] = static_cast<char>(i % 256);
        }
        
        auto start_time = Clock::now();
        
        for (int i = 0; i < num_messages; ++i) {
            uint64_t seq = sequence_counter_++;
            uint64_t send_time = std::chrono::duration_cast<Duration>(
                Clock::now().time_since_epoch()).count();
            
            // Send message
            ssize_t sent = send(client_fd_, send_buffer.data(), message_size, 0);
            if (sent != message_size) {
                std::cerr << "Failed to send message " << i << std::endl;
                continue;
            }
            
            // Receive echo
            ssize_t received = recv(client_fd_, recv_buffer.data(), message_size, 0);
            if (received != message_size) {
                std::cerr << "Failed to receive message " << i << std::endl;
                continue;
            }
            
            uint64_t receive_time = std::chrono::duration_cast<Duration>(
                Clock::now().time_since_epoch()).count();
            
            uint64_t latency = receive_time - send_time;
            
            TestResult result{seq, send_time, receive_time, latency};
            
            {
                std::lock_guard<std::mutex> lock(results_mutex_);
                results_.push_back(result);
            }
            
            // Progress indicator
            if ((i + 1) % 1000 == 0) {
                std::cout << "Processed " << (i + 1) << " messages..." << std::endl;
            }
        }
        
        auto end_time = Clock::now();
        auto total_time = std::chrono::duration_cast<Duration>(end_time - start_time);
        
        std::cout << "Test completed in " << total_time.count() / 1000000.0 << " ms" << std::endl;
        print_statistics();
    }
    
    void print_statistics() {
        if (results_.empty()) {
            std::cout << "No results to analyze" << std::endl;
            return;
        }
        
        std::lock_guard<std::mutex> lock(results_mutex_);
        
        uint64_t total_latency = 0;
        uint64_t min_latency = UINT64_MAX;
        uint64_t max_latency = 0;
        
        for (const auto& result : results_) {
            total_latency += result.latency_ns;
            min_latency = std::min(min_latency, result.latency_ns);
            max_latency = std::max(max_latency, result.latency_ns);
        }
        
        double avg_latency_us = static_cast<double>(total_latency) / results_.size() / 1000.0;
        double min_latency_us = static_cast<double>(min_latency) / 1000.0;
        double max_latency_us = static_cast<double>(max_latency) / 1000.0;
        
        std::cout << "\n=== Latency Test Results ===" << std::endl;
        std::cout << "Total messages: " << results_.size() << std::endl;
        std::cout << "Average latency: " << std::fixed << std::setprecision(3) 
                  << avg_latency_us << " us" << std::endl;
        std::cout << "Min latency: " << std::fixed << std::setprecision(3) 
                  << min_latency_us << " us" << std::endl;
        std::cout << "Max latency: " << std::fixed << std::setprecision(3) 
                  << max_latency_us << " us" << std::endl;
        
        // Check if target latency is achieved
        if (avg_latency_us < 10.0) {
            std::cout << "✓ Target latency achieved: " << avg_latency_us << " us < 10 us" << std::endl;
        } else {
            std::cout << "⚠ Target latency not achieved: " << avg_latency_us << " us > 10 us" << std::endl;
        }
        
        // Calculate percentiles
        std::vector<uint64_t> latencies;
        latencies.reserve(results_.size());
        for (const auto& result : results_) {
            latencies.push_back(result.latency_ns);
        }
        std::sort(latencies.begin(), latencies.end());
        
        size_t p50_idx = results_.size() * 50 / 100;
        size_t p95_idx = results_.size() * 95 / 100;
        size_t p99_idx = results_.size() * 99 / 100;
        
        double p50_us = static_cast<double>(latencies[p50_idx]) / 1000.0;
        double p95_us = static_cast<double>(latencies[p95_idx]) / 1000.0;
        double p99_us = static_cast<double>(latencies[p99_idx]) / 1000.0;
        
        std::cout << "50th percentile: " << std::fixed << std::setprecision(3) << p50_us << " us" << std::endl;
        std::cout << "95th percentile: " << std::fixed << std::setprecision(3) << p95_us << " us" << std::endl;
        std::cout << "99th percentile: " << std::fixed << std::setprecision(3) << p99_us << " us" << std::endl;
        std::cout << "=============================" << std::endl;
    }
};

int main(int argc, char* argv[]) {
    std::string server_ip = "127.0.0.1";
    int server_port = 8080;
    int num_messages = 10000;
    int message_size = 64;
    
    if (argc > 1) server_ip = argv[1];
    if (argc > 2) server_port = std::atoi(argv[2]);
    if (argc > 3) num_messages = std::atoi(argv[3]);
    if (argc > 4) message_size = std::atoi(argv[4]);
    
    std::cout << "=== Ultra-High Frequency Socket Client ===" << std::endl;
    std::cout << "Server: " << server_ip << ":" << server_port << std::endl;
    std::cout << "Messages: " << num_messages << std::endl;
    std::cout << "Message size: " << message_size << " bytes" << std::endl;
    std::cout << "Target latency: < 10 microseconds" << std::endl;
    std::cout << "=========================================" << std::endl;
    
    PerformanceTestClient client(server_ip, server_port);
    
    if (!client.connect()) {
        std::cerr << "Failed to connect to server" << std::endl;
        return 1;
    }
    
    // Warm-up run
    std::cout << "\nRunning warm-up test..." << std::endl;
    client.run_latency_test(1000, message_size);
    
    // Main test
    std::cout << "\nRunning main latency test..." << std::endl;
    client.run_latency_test(num_messages, message_size);
    
    return 0;
} 