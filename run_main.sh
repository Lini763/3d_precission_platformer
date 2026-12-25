#!/usr/bin/env bash
set -e

DIR="/c/Users/korta/Desktop/3d_precission_platformer"
if [ ! -d "$DIR" ] && [ -d "/c/Users/korta/Desktop/3d-Game" ]; then
    DIR="/c/Users/korta/Desktop/3d-Game"
fi

cd "$DIR"

SRCS=(main.cpp)
for f in level.cpp player.cpp colliionsysem.cpp; do
    [ -f "$f" ] && SRCS+=("$f")
done

echo "=== Compiling ${SRCS[*]} in $DIR ==="
g++ -std=c++17 "${SRCS[@]}" -o main.exe \
  -I. \
  -I/mingw64/include \
  -L/mingw64/lib \
  -lraylib -lopengl32 -lgdi32 -lwinmm

echo "=== Running main.exe ==="
./main.exe
