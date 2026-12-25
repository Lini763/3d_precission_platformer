#!/usr/bin/env bash
set -euo pipefail

DIR="/c/Users/korta/Desktop/3d_precission_platformer"
DIST="$DIR/dist"
OUT="$DIST/platformer.exe"

cd "$DIR"
mkdir -p "$DIST"

# Collect all C++ source files in the project folder
mapfile -t SRCS < <(find . -maxdepth 1 -name "*.cpp" | sort)
if [ "${#SRCS[@]}" -eq 0 ]; then
    echo "ERROR: No .cpp files found in $DIR"
    exit 1
fi

echo "=== Compiling standalone executable from: ${SRCS[*]} ==="
g++ -std=c++17 -O2 -DNDEBUG \
    "${SRCS[@]}" \
    -o "$OUT" \
    -I. \
    -I/mingw64/include \
    -L/mingw64/lib \
    -static-libgcc -static-libstdc++ \
    -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic \
    -lraylib -lopengl32 -lgdi32 -lwinmm -lshlwapi -lole32 -luuid

# Copy common runtime folders if they exist
for folder in shaders assets resources textures sounds fonts; do
    if [ -d "$DIR/$folder" ]; then
        rm -rf "$DIST/$folder"
        cp -r "$DIR/$folder" "$DIST/"
    fi
done

# Copy raylib example lighting shaders if your code expects them and none exist yet
if [ ! -f "$DIST/shaders/glsl330/lighting.vs" ] && [ -f /tmp/raylib-build/examples/shaders/resources/shaders/glsl330/lighting.vs ]; then
    mkdir -p "$DIST/shaders/glsl330"
    cp /tmp/raylib-build/examples/shaders/resources/shaders/glsl330/lighting.vs "$DIST/shaders/glsl330/"
    cp /tmp/raylib-build/examples/shaders/resources/shaders/glsl330/lighting.fs "$DIST/shaders/glsl330/"
fi

echo "=== Checking DLL dependencies ==="
objdump -p "$OUT" | grep -i "DLL Name:" || true

echo "=== Done! Standalone folder: $DIST ==="
cd "$DIST" && ./platformer.exe
