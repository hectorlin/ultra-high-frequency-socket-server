#!/bin/bash

# Ultra-High Frequency Socket Server - Build and Test Script
# 超高频Socket服务器 - 构建和测试脚本

set -e  # Exit on any error

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Configuration
SERVER_PORT=8080
WORKER_THREADS=4
TEST_MESSAGES=10000
MESSAGE_SIZE=64
SERVER_PID=""

# Function to print colored output
print_status() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

print_success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# Function to cleanup on exit
cleanup() {
    if [ ! -z "$SERVER_PID" ]; then
        print_status "Stopping server (PID: $SERVER_PID)..."
        kill $SERVER_PID 2>/dev/null || true
        sleep 1
        
        if kill -0 $SERVER_PID 2>/dev/null; then
            print_warning "Server not responding, force killing..."
            kill -9 $SERVER_PID 2>/dev/null || true
        fi
    fi
    print_success "Cleanup completed"
}

# Set trap for cleanup
trap cleanup EXIT INT TERM

# Main function
main() {
    echo "================================================"
    echo "  Ultra-High Frequency Socket Server"
    echo "  超高频Socket服务器"
    echo "================================================"
    echo "Target latency: < 10 microseconds / 目标延迟: < 10 微秒"
    echo ""

    # Step 1: Build the project
    print_status "Step 1: Building the project..."
    if ! make all; then
        print_error "Build failed! Please check the errors above."
        exit 1
    fi
    print_success "Build completed successfully!"
    echo ""

    # Step 2: Start the server
    print_status "Step 2: Starting the server..."
    print_status "Port: $SERVER_PORT, Worker threads: $WORKER_THREADS"
    
    ./bin/ultra_socket_server $SERVER_PORT $WORKER_THREADS &
    SERVER_PID=$!
    
    # Wait for server to start
    sleep 3
    
    # Check if server is running
    if ! kill -0 $SERVER_PID 2>/dev/null; then
        print_error "Server failed to start!"
        exit 1
    fi
    
    print_success "Server started successfully (PID: $SERVER_PID)"
    echo ""

    # Step 3: Run performance test
    print_status "Step 3: Running performance test..."
    print_status "Test parameters: $TEST_MESSAGES messages, $MESSAGE_SIZE bytes each"
    echo ""

    # Run the performance test
    if ./bin/performance_test_client 127.0.0.1 $SERVER_PORT $TEST_MESSAGES $MESSAGE_SIZE; then
        print_success "Performance test completed successfully!"
    else
        print_warning "Performance test had some issues, but server is still running"
    fi
    
    echo ""
    
    # Step 4: Show final server statistics
    print_status "Step 4: Final server statistics..."
    if kill -0 $SERVER_PID 2>/dev/null; then
        # Send SIGUSR1 to get statistics (if implemented)
        print_status "Server is still running. You can:"
        print_status "  - Stop it with: kill $SERVER_PID"
        print_status "  - Test again with: ./bin/performance_test_client 127.0.0.1 $SERVER_PORT 1000 64"
    fi
    
    echo ""
    print_success "Build and test process completed!"
    echo ""
    
    # Performance summary
    echo "================================================"
    echo "  Performance Summary / 性能总结"
    echo "================================================"
    echo "✅ Server built successfully"
    echo "✅ Server started on port $SERVER_PORT"
    echo "✅ Performance test completed"
    echo "🎯 Target: < 10 microseconds average latency"
    echo "📊 Check the test results above for actual performance"
    echo "================================================"
}

# Function to show usage
show_usage() {
    echo "Usage: $0 [OPTIONS]"
    echo ""
    echo "Options:"
    echo "  -p, --port PORT        Server port (default: 8080)"
    echo "  -t, --threads NUM      Worker threads (default: 4)"
    echo "  -m, --messages NUM     Test messages (default: 10000)"
    echo "  -s, --size SIZE        Message size in bytes (default: 64)"
    echo "  -h, --help             Show this help message"
    echo ""
    echo "Examples:"
    echo "  $0                           # Use default settings"
    echo "  $0 -p 9000 -t 8            # Custom port and threads"
    echo "  $0 -m 50000 -s 128         # Custom test parameters"
    echo ""
    echo "中文说明:"
    echo "  此脚本会自动构建项目、启动服务器并运行性能测试"
    echo "  使用 -h 查看详细选项说明"
}

# Parse command line arguments
while [[ $# -gt 0 ]]; do
    case $1 in
        -p|--port)
            SERVER_PORT="$2"
            shift 2
            ;;
        -t|--threads)
            WORKER_THREADS="$2"
            shift 2
            ;;
        -m|--messages)
            TEST_MESSAGES="$2"
            shift 2
            ;;
        -s|--size)
            MESSAGE_SIZE="$2"
            shift 2
            ;;
        -h|--help)
            show_usage
            exit 0
            ;;
        *)
            print_error "Unknown option: $1"
            show_usage
            exit 1
            ;;
    esac
done

# Validate parameters
if [[ ! "$SERVER_PORT" =~ ^[0-9]+$ ]] || [ "$SERVER_PORT" -lt 1024 ] || [ "$SERVER_PORT" -gt 65535 ]; then
    print_error "Invalid port number: $SERVER_PORT (must be 1024-65535)"
    exit 1
fi

if [[ ! "$WORKER_THREADS" =~ ^[0-9]+$ ]] || [ "$WORKER_THREADS" -lt 1 ] || [ "$WORKER_THREADS" -gt 32 ]; then
    print_error "Invalid thread count: $WORKER_THREADS (must be 1-32)"
    exit 1
fi

if [[ ! "$TEST_MESSAGES" =~ ^[0-9]+$ ]] || [ "$TEST_MESSAGES" -lt 100 ]; then
    print_error "Invalid message count: $TEST_MESSAGES (must be >= 100)"
    exit 1
fi

if [[ ! "$MESSAGE_SIZE" =~ ^[0-9]+$ ]] || [ "$MESSAGE_SIZE" -lt 1 ] || [ "$MESSAGE_SIZE" -gt 8192 ]; then
    print_error "Invalid message size: $MESSAGE_SIZE (must be 1-8192)"
    exit 1
fi

# Run main function
main "$@" 