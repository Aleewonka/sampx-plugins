#!/bin/sh
cd "$(dirname "$0")"
gcc -x c++ -m32 -O2 -std=c++17 -fPIC -shared -fvisibility=hidden -fno-exceptions -fno-rtti \
    -o sampx_http.so sampx_http.cpp \
    -lstdc++ -Wl,--as-needed \
    && strip sampx_http.so && echo "OK: sampx_http.so"
