#!/bin/sh
# Knight Station engine test suite. Needs g++, python3, numpy, scipy.
set -e
cd "$(dirname "$0")"
g++ -O2 -std=c++17 -Wall -Wextra -o ksrender ksrender.cpp
OFF=0.25; export OFF
for t in t_timing t_sine t_thd t_echo t_x10 t_stability t_misc; do echo "== $t"; python3 $t.py; done
echo "== decay (T60 @ 500 Hz, LONG, ROOM 4)"; python3 t_decay2.py 10
