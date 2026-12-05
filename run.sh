#!/bin/bash
set -e

# Configure
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14 .

# Build
make build

# Run
make run