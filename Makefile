# Yubi Engineering Campus Challenge - Problem 1
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O3 -pthread -fno-fast-math -ffp-contract=off -Wall -Wextra
LDFLAGS  ?= -static-libstdc++ -static-libgcc
CPPFLAGS ?= -Isrc

BIN      := build/bondprice
SAN_BIN  := build/bondprice-asan
SRC      := $(wildcard src/core/*.cpp src/cli/*.cpp)
PYTHON   ?= python3
PYTEST   := $(PYTHON) -m pytest

.PHONY: all build test test-fast run bench ui sanitize clean docker-build docker-run help

all: build

build: $(BIN)

$(BIN): $(SRC) $(wildcard src/core/*.h src/cli/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(SRC) -o $(BIN) $(LDFLAGS)

test: build
	$(PYTEST) -q tests

test-fast: build
	$(PYTEST) -q -m "not slow" tests

bench: build
	$(PYTHON) bench/bench.py

ui: build
	$(PYTHON) src/ui/server.py --port 8080

sanitize:
	@mkdir -p build
	$(CXX) -std=c++17 -O1 -g -pthread -fno-omit-frame-pointer \
		-fsanitize=address,undefined -Wall -Wextra $(CPPFLAGS) $(SRC) -o $(SAN_BIN)
	BONDPRICE_BIN=$(CURDIR)/$(SAN_BIN) $(PYTEST) -q -m "not slow" tests

run: docker-build docker-run

docker-build:
	docker build -t bondengine .

docker-run:
	docker run --rm bondengine

clean:
	rm -rf build .pytest_cache .hypothesis tests/__pycache__ src/ui/__pycache__

help:
	@echo "make build        compile build/bondprice"
	@echo "make test         build and run the full pytest suite"
	@echo "make test-fast    run tests that do not need the full parity sweep"
	@echo "make run          docker build + docker run (prices sample data, runs tests)"
	@echo "make bench        measured throughput/latency benchmark"
	@echo "make ui           optional local web UI on 127.0.0.1:8080"
	@echo "make sanitize     ASan/UBSan build and fast test run"
	@echo "make clean        remove build and cache artifacts"
