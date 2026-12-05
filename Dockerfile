# Use Debian as base image
FROM debian:bullseye

# Install necessary packages
RUN apt-get update && apt-get install -y \
    gcc-14 \
    g++-14 \
    cmake \
    make \
    && rm -rf /var/lib/apt/lists/*

# Set up alternatives for gcc
RUN update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-14 100 \
    && update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-14 100 \
    && update-alternatives --config gcc

# Set working directory
WORKDIR /app

# Copy source files
COPY . /app

# Build the project
RUN mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14 && make -j$(nproc)

# Set the entrypoint to run the manual test
ENTRYPOINT ["/app/build/bond_manual_test"]