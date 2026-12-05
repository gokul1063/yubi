# Makefile for yubi-bond-pricing

.PHONY: all build test run clean

# Default target
all: build

# Build the project
build:
	mkdir -p build
	cd build && cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14 -DCMAKE_CXX_STANDARD=17 && make -j$(nproc)

# Run the application with sample data
run: build
	cd build && ./bond_manual_test

# Run tests
test:
	cd build && ctest --output-on-failure

# Clean build artifacts
clean:
	rm -rf build