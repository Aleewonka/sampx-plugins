#!/bin/sh
cd "$(dirname "$0")"
g++ -m32 -O2 -std=c++17 -fPIC -shared -fvisibility=hidden -static-libstdc++ -static-libgcc \
    -o sampx_http.so sampx_http.cpp -lpthread && echo "OK: sampx_http.so"
