CXX = g++
CXXFLAGS = -std=c++11 -O3 -march=native -mtune=native -flto -DNDEBUG
CXXFLAGS += -Wall -Wextra -Werror
CXXFLAGS += -pthread

# Performance optimization flags
CXXFLAGS += -ffast-math -funroll-loops -ftree-vectorize
CXXFLAGS += -fomit-frame-pointer -fno-exceptions

# Debug flags (uncomment for debugging)
# CXXFLAGS += -g -O0 -DDEBUG

# Linker flags
LDFLAGS = -pthread

# Source files
SERVER_SOURCES = src/ultra_socket_server.cpp src/main.cpp
CLIENT_SOURCES = src/performance_test_client.cpp

# Object files
SERVER_OBJECTS = $(SERVER_SOURCES:.cpp=.o)
CLIENT_OBJECTS = $(CLIENT_SOURCES:.cpp=.o)

# Executables
SERVER_EXEC = bin/ultra_socket_server
CLIENT_EXEC = bin/performance_test_client

# Default target
all: $(SERVER_EXEC) $(CLIENT_EXEC)

# Create bin directory if it doesn't exist
$(shell mkdir -p bin)

# Build server
$(SERVER_EXEC): $(SERVER_OBJECTS)
	@echo "Linking $@..."
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "Server built successfully!"

# Build client
$(CLIENT_EXEC): $(CLIENT_OBJECTS)
	@echo "Linking $@..."
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "Client built successfully!"

# Compile source files
%.o: %.cpp
	@echo "Compiling $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	rm -f $(SERVER_OBJECTS) $(CLIENT_OBJECTS)
	rm -f $(SERVER_EXEC) $(CLIENT_EXEC)
	@echo "Clean complete!"

# Install dependencies (for Ubuntu/Debian)
install-deps:
	@echo "Installing system dependencies..."
	sudo apt-get update
	sudo apt-get install -y build-essential g++ make

# Install dependencies (for Fedora/RHEL)
install-deps-fedora:
	@echo "Installing system dependencies..."
	sudo dnf install -y gcc-c++ make

# Performance test
test: $(SERVER_EXEC) $(CLIENT_EXEC)
	@echo "Starting performance test..."
	@echo "1. Start server in one terminal:"
	@echo "   ./$(SERVER_EXEC) 8080 4"
	@echo ""
	@echo "2. Run client test in another terminal:"
	@echo "   ./$(CLIENT_EXEC) 127.0.0.1 8080 50000 64"
	@echo ""
	@echo "3. Press Ctrl+C to stop server"

# Run server
run-server: $(SERVER_EXEC)
	@echo "Starting ultra-high frequency socket server..."
	./$(SERVER_EXEC) 8080 4

# Run client test
run-client: $(CLIENT_EXEC)
	@echo "Starting performance test client..."
	./$(CLIENT_EXEC) 127.0.0.1 8080 10000 64

# Show help
help:
	@echo "Ultra-High Frequency Socket Server Build System"
	@echo "=============================================="
	@echo ""
	@echo "Available targets:"
	@echo "  all              - Build server and client (default)"
	@echo "  clean            - Remove build artifacts"
	@echo "  install-deps     - Install dependencies (Ubuntu/Debian)"
	@echo "  install-deps-fedora - Install dependencies (Fedora/RHEL)"
	@echo "  test             - Show how to run performance test"
	@echo "  run-server       - Start the server on port 8080"
	@echo "  run-client       - Run client test"
	@echo "  help             - Show this help message"
	@echo ""
	@echo "Usage examples:"
	@echo "  make                    # Build everything"
	@echo "  make run-server         # Start server"
	@echo "  make run-client         # Run client test"
	@echo "  make clean              # Clean build files"

.PHONY: all clean install-deps install-deps-fedora test run-server run-client help 