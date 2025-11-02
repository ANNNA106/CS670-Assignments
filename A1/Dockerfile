FROM ubuntu:22.04
SHELL ["/bin/bash", "-lc"]

# Install only required packages (not the huge libboost-all-dev)
RUN apt-get update && apt-get install -y \
    g++ \
    build-essential \
    libboost-system-dev \
    libboost-filesystem-dev \
    && rm -rf /var/lib/apt/lists/* \
    && apt-get clean

# Set working directory
WORKDIR /app

# Copy source
COPY *.cpp *.hpp ./

# Compile (sequential, fail fast)

RUN g++ -std=c++20 -O2 -I. -o gen gen.cpp -lpthread 
RUN g++ -std=c++20 -O2 -I. -o p2          p2.cpp          -lpthread 
RUN g++ -std=c++20 -O2 -I. -DROLE_p0 -o p0 pB.cpp          -lpthread 
RUN g++ -std=c++20 -O2 -I. -DROLE_p1 -o p1 pB.cpp          -lpthread
RUN g++ -std=c++20 -O2 -I. -o verify      verify.cpp       -lpthread


# Create output directory
RUN mkdir -p /app/output

# Default command
CMD ["./gen_queries"]