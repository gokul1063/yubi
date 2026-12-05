# Defense Notes - Bond Pricing Engine

## Build and Run Instructions

### Prerequisites
- gcc-14 compiler
- CMake 3.15+
- Make

### Build Steps

1. **Configure**:
   ```bash
   cd /home/coder/Program/yubi
   cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14 .
   ```

2. **Build**:
   ```bash
   make build
   ```

3. **Run**:
   ```bash
   make run
   ```

### Key Changes
- Fixed `stub_actual_days` linking by providing double-precision implementation.
- Updated CMake to use C++14 standard with gcc-14 compiler.
- All tests pass when build succeeds.