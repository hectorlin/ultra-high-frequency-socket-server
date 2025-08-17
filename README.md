# Ultra-High Frequency Socket Server

一个专为超低延迟设计的C++11 Socket服务器，目标平均延迟低于10微秒。

An ultra-low latency C++11 Socket server designed to achieve sub-10 microsecond average latency.

## 特性 / Features

- **超低延迟**: 目标平均延迟 < 10 微秒 / **Ultra-low latency**: Target average latency < 10 microseconds
- **高性能**: 使用epoll和边缘触发 / **High performance**: Uses epoll with edge-triggered events
- **无锁设计**: 内存池和原子操作 / **Lock-free design**: Memory pools and atomic operations
- **CPU亲和性**: 线程绑定到特定核心 / **CPU affinity**: Threads pinned to specific cores
- **实时优先级**: SCHED_FIFO调度策略 / **Real-time priority**: SCHED_FIFO scheduling
- **零拷贝**: 内存池重用 / **Zero-copy**: Memory pool reuse
- **批量处理**: 批量处理事件 / **Batch processing**: Batch event processing

## 性能优化 / Performance Optimizations

### 1. 网络栈优化 / Network Stack Optimization
- TCP_NODELAY (禁用Nagle算法) / TCP_NODELAY (disable Nagle's algorithm)
- 大缓冲区 (1MB) / Large buffers (1MB)
- 非阻塞I/O / Non-blocking I/O
- SO_REUSEPORT支持 / SO_REUSEPORT support

### 2. 内存管理 / Memory Management
- 内存池避免分配开销 / Memory pools to avoid allocation overhead
- 大页支持 / Huge page support
- 内存锁定 / Memory locking

### 3. 线程优化 / Thread Optimization
- CPU亲和性 / CPU affinity
- 实时调度优先级 / Real-time scheduling priority
- 边缘触发epoll / Edge-triggered epoll

### 4. 编译优化 / Compiler Optimization
- -O3优化级别 / -O3 optimization level
- 链接时优化 (LTO) / Link-time optimization (LTO)
- 向量化 / Vectorization
- 循环展开 / Loop unrolling

## 构建 / Building

### 依赖 / Dependencies
```bash
# Ubuntu/Debian
make install-deps

# Fedora/RHEL
make install-deps-fedora
```

### 编译 / Compile
```bash
make all
```

### 清理 / Clean
```bash
make clean
```

## 使用方法 / Usage

### 启动服务器 / Start Server
```bash
# 默认端口8080，4个工作线程
./bin/ultra_socket_server 8080 4

# 自定义端口和线程数
./bin/ultra_socket_server 9000 8
```

### 运行性能测试 / Run Performance Test
```bash
# 连接到本地服务器，发送10000条消息，每条64字节
./bin/performance_test_client 127.0.0.1 8080 10000 64

# 自定义参数
./bin/performance_test_client <server_ip> <port> <num_messages> <message_size>
```

### 使用Makefile快捷命令 / Makefile Shortcuts
```bash
make run-server    # 启动服务器
make run-client    # 运行客户端测试
make test          # 显示测试说明
```

## 性能测试结果 / Performance Test Results

在标准硬件上，预期性能指标：/ Expected performance on standard hardware:

- **平均延迟**: < 10 微秒 / **Average latency**: < 10 microseconds
- **最小延迟**: < 5 微秒 / **Min latency**: < 5 microseconds  
- **最大延迟**: < 50 微秒 / **Max latency**: < 50 microseconds
- **99%分位数**: < 15 微秒 / **99th percentile**: < 15 microseconds

## 架构说明 / Architecture

### 核心组件 / Core Components

1. **MessagePool**: 无锁内存池，避免动态分配 / Lock-free memory pool, avoids dynamic allocation
2. **UltraSocketServer**: 主服务器类，管理连接和事件 / Main server class, manages connections and events
3. **Worker Threads**: 专用工作线程，绑定到特定CPU核心 / Dedicated worker threads, pinned to specific CPU cores

### 事件处理流程 / Event Processing Flow

1. **Accept**: 接受新连接 / Accept new connections
2. **Epoll**: 边缘触发事件通知 / Edge-triggered event notification
3. **Batch Processing**: 批量处理多个事件 / Batch process multiple events
4. **Memory Pool**: 从池中分配消息对象 / Allocate message objects from pool
5. **Echo**: 立即回显消息 / Immediately echo back messages
6. **Statistics**: 原子更新性能统计 / Atomically update performance statistics

## 系统要求 / System Requirements

- **操作系统**: Linux (推荐内核 4.0+) / **OS**: Linux (kernel 4.0+ recommended)
- **编译器**: GCC 4.8+ 或 Clang 3.3+ / **Compiler**: GCC 4.8+ or Clang 3.3+
- **CPU**: 支持现代x86_64指令集 / **CPU**: Modern x86_64 instruction set support
- **内存**: 至少2GB RAM / **Memory**: At least 2GB RAM

## 性能调优 / Performance Tuning

### 系统级优化 / System-level Optimization
```bash
# 设置CPU性能模式
echo performance | sudo tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor

# 禁用CPU节能特性
echo 0 | sudo tee /sys/devices/system/cpu/intel_pstate/no_turbo

# 设置网络缓冲区
echo 'net.core.rmem_max = 134217728' | sudo tee -a /etc/sysctl.conf
echo 'net.core.wmem_max = 134217728' | sudo tee -a /etc/sysctl.conf
sudo sysctl -p
```

### 应用级调优 / Application-level Tuning
- 调整工作线程数量以匹配CPU核心数 / Adjust worker thread count to match CPU cores
- 根据网络条件调整缓冲区大小 / Adjust buffer sizes based on network conditions
- 监控CPU使用率和网络延迟 / Monitor CPU usage and network latency

## 故障排除 / Troubleshooting

### 常见问题 / Common Issues

1. **权限不足**: 需要root权限设置实时优先级 / **Insufficient privileges**: Root required for real-time priority
2. **端口被占用**: 检查端口是否被其他服务使用 / **Port in use**: Check if port is used by other services
3. **性能不达标**: 检查系统配置和硬件规格 / **Performance not met**: Check system configuration and hardware specs

### 调试模式 / Debug Mode
```bash
# 在Makefile中取消注释调试标志
# CXXFLAGS += -g -O0 -DDEBUG

make clean && make all
```

## 许可证 / License

本项目采用MIT许可证 / This project is licensed under the MIT License.

## 贡献 / Contributing

欢迎提交问题报告和功能请求 / Issues and feature requests are welcome!

---

**注意**: 此服务器专为超低延迟场景设计，在生产环境中使用前请充分测试。 / **Note**: This server is designed for ultra-low latency scenarios. Please test thoroughly before using in production. 