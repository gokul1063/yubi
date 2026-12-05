# Assumptions

## Build Environment

- **Compiler:** gcc-14 (version 14.2.0) or higher
- **C++ Standard:** C++17
- **Build System:** CMake 3.15+
- **Dependencies:** None (pure C++ implementation)

## Build Instructions

1. **Install dependencies:**
   ```bash
   sudo apt-get update
   sudo apt-get install -y gcc-14 g++-14 cmake make
   ```

2. **Build the project:**
   ```bash
   mkdir -p build
   cd build
   cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14
   make -j$(nproc)
   ```

3. **Run the application:**
   ```bash
   cd build
   ./bond_manual_test
   ```