# Bond Pricing Engine Documentation

## Build and Run

1. **Prerequisites**
   - gcc-14
   - CMake 3.15+
   - Make

2. **Build**
   ```bash
   cd /home/coder/Program/yubi
   cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14 .
   make build
   ```

3. **Run**
   ```bash
   make run
   ```

## Notes
- The build uses gcc-14 and C++14.
- All tests should pass.
- The `run.sh` script automates the process.