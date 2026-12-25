#!/usr/bin/env bash
set -e

REPO_DIR="/c/Users/korta/Desktop/3d_precission_platformer"
cd "$REPO_DIR"

echo "=== Files in $REPO_DIR ==="
ls -la

if [ -f "CMakeLists.txt" ]; then
    echo "=== Building with CMake ==="
    cmake -B build -G "MinGW Makefiles"
    cmake --build build
    EXE=$(find build -maxdepth 3 -name "*.exe" | head -n 1)
    [ -n "$EXE" ] && echo "=== Running $EXE ===" && "$EXE"
elif [ -f "Makefile" ]; then
    echo "=== Building with Make ==="
    make
    EXE=$(find . -maxdepth 2 -name "*.exe" | head -n 1)
    [ -n "$EXE" ] && echo "=== Running $EXE ===" && "$EXE"
elif [ -f "main.cpp" ]; then
    echo "=== Compiling main.cpp ==="
    g++ -std=c++17 main.cpp -o main.exe -I/mingw64/include -L/mingw64/lib -lraylib -lopengl32 -lgdi32 -lwinmm 2>/dev/null || \
    g++ -std=c++17 main.cpp -o main.exe -I/mingw64/include -L/mingw64/lib
    echo "=== Running main.exe ==="
    ./main.exe
else
    echo "No CMakeLists.txt, Makefile, or main.cpp found at top level."
    echo "Listing .cpp and build files:"
    find . -maxdepth 3 \( -name "*.cpp" -o -name "*.c" -o -name "CMakeLists.txt" -o -name "Makefile" \)
fi
