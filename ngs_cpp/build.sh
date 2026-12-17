#!/bin/bash
# Build bin/ngs_bdsp
set -e
cd "$(dirname "$0")"
mkdir -p bin
g++ -std=c++17 -O2 -ffp-contract=off -Wall -Wextra \
    src/data.cpp src/employee.cpp src/algorithm.cpp src/main.cpp -o bin/ngs_bdsp
echo "built bin/ngs_bdsp"
