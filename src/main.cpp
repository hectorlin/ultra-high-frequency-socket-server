#include "ultra_socket_server.hpp"
#include <iostream>
#include <csignal>
#include <thread>
#include <chrono>

std::atomic<bool> running(true);

void signal_handler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
    running = false;
}

int main(int argc, char* argv[]) {
    int port = 8080;
    int num_worker_threads = 4;
    
    if (argc > 1) {
        port = std::atoi(argv[1]);
    }
    if (argc > 2) {
        num_worker_threads = std::atoi(argv[2]);
    }
    
    // Set up signal handling
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    std::cout << "=== Ultra-High Frequency Socket Server ===" << std::endl;
    std::cout << "Port: " << port << std::endl;
    std::cout << "Worker threads: " << num_worker_threads << std::endl;
    std::cout << "Target latency: < 10 microseconds" << std::endl;
    std::cout << "=========================================" << std::endl;
    
    // Create and initialize server
    UltraSocketServer server;
    
    if (!server.initialize(port, num_worker_threads)) {
        std::cerr << "Failed to initialize server" << std::endl;
        return 1;
    }
    
    // Start server
    server.start();
    
    // Performance monitoring loop
    auto last_stats_time = std::chrono::steady_clock::now();
    const auto stats_interval = std::chrono::seconds(5);
    
    while (running) {
        auto now = std::chrono::steady_clock::now();
        
        if (now - last_stats_time >= stats_interval) {
            server.print_statistics();
            last_stats_time = now;
            
            // Check if we're meeting latency targets
            double avg_latency = server.get_average_latency_us();
            if (avg_latency > 0) {
                if (avg_latency < 10.0) {
                    std::cout << "✓ Target latency achieved: " << avg_latency << " us < 10 us" << std::endl;
                } else {
                    std::cout << "⚠ Latency above target: " << avg_latency << " us > 10 us" << std::endl;
                }
            }
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // Stop server
    server.stop();
    
    // Final statistics
    std::cout << "\n=== Final Statistics ===" << std::endl;
    server.print_statistics();
    
    return 0;
} 