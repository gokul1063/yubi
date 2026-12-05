cmake_minimum_required(VERSION 3.15)
project(yubi-bond-pricing CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)  # Disable extensions for pure C++14 mode

# Use standard C++14 mode
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++14 -O2 -mfpmath=sse -msse2 -fno-fast-math")

# Create static library
enable_language(CXX)

# Collect source files
set(CORE_SOURCES
    src/core/daycount.cpp
    src/core/calendar.cpp
    src/core/schedule.cpp
    src/core/pricing.cpp
)

set(CORE_HEADERS
    src/core/daycount.h
    src/core/calendar.h
    src/core/schedule.h
    src/core/pricing.h
)

add_library(bond_core STATIC ${CORE_SOURCES} ${CORE_HEADERS})

target_include_directories(bond_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
)

# Create test executable
enable_testing()

# Add a simple test
set(TEST_SOURCES tests/test_basic.cpp)
add_executable(bond_tests ${TEST_SOURCES})
target_link_libraries(bond_tests bond_core)
target_include_directories(bond_tests PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests)

# Manual test without Catch2
set(MANUAL_TEST_SOURCES tests/test_manual.cpp)
add_executable(bond_manual_test ${MANUAL_TEST_SOURCES})
target_link_libraries(bond_manual_test bond_core)
target_include_directories(bond_manual_test PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests)

# C API wrapper for Python ctypes bindings
# Minimal shared library for Python ctypes - daycount + calendar functions (no duplicate symbols from pricing/schedule)
set(CDAYCOUNT_SOURCES
    src/core/daycount.cpp
    src/core/calendar.cpp
    src/capi_ctypes.cpp
)

add_library(bond_daycount_shared SHARED ${CDAYCOUNT_SOURCES})
target_include_directories(bond_daycount_shared PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src/core)
target_link_libraries(bond_daycount_shared PRIVATE bond_core)