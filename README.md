# Bond Pricing Engine Build Instructions

## Requirements
- gcc-14 compiler
- CMake 3.15 or newer
- Make

## Build Steps

1. **Configure the build**:
   ```bash
   cd /home/coder/Program/yubi
   cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14 .
   ```

2. **Build the project**:
   ```bash
   make build
   ```

3. **Run the engine**:
   ```bash
   make run
   ```

## Notes
- The build uses gcc-14 and C++14 standard.
- All tests should pass if the build succeeds.
- The `make run` command executes the bond pricing engine with sample data.