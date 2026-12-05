# Simple Makefile for bondpricing engine
CXX = g++
CXXFLAGS = -std=c++17 -O3 -pthread -fno-fast-math -ffp-contract=off -Wall -Wextra
LDFLAGS = -static-libstdc++ -static-libgcc

SRC = src/core/*.cpp src/cli/*.cpp
BIN = bondprice

build:
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) -o $(BIN) $(LDFLAGS)

test:
	@echo "Run pytest manually"

run:
	./$(BIN) --help

clean:
	rm -rf build $(BIN)

docker-build:
	docker build -t bondengine .

docker-run:
	docker run --rm bondengine

.PHONY: build test run clean docker-build docker-run
