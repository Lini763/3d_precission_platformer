#!/usr/bin/env bash
set -uo pipefail

DIR="/c/Users/korta/Desktop/3d_precission_platformer"
LOG_FILE="$DIR/build.log"
RUN_LOG="$DIR/run.log"

cd "$DIR" || {
  echo "ERROR: Cannot cd into $DIR"
  read -r -p "Press Enter to exit..."
  exit 1
}

: > "$LOG_FILE"

mapfile -t SRCS < <(
  find . -maxdepth 2 -name "*.cpp" \
    ! -path "./dead_code/*" \
    ! -path "./old/*" \
    ! -path "./level.cpp" \
    | sort
)
if [ "${#SRCS[@]}" -eq 0 ]; then
  echo "ERROR: No .cpp files found in $DIR" | tee -a "$LOG_FILE"
  read -r -p "Press Enter to exit..."
  exit 1
fi

rm -f main.exe

echo "=== Compiling Raylib 3D program (${SRCS[*]}) in $DIR ===" | tee -a "$LOG_FILE"
if ! g++ -std=c++17 -O2 -Wall -Wextra \
  "${SRCS[@]}" \
  -o main.exe \
  -I. \
  -ICollisionsystem \
  -I/mingw64/include \
  -L/mingw64/lib \
  -lraylib -lopengl32 -lgdi32 -lwinmm \
  2>&1 | tee -a "$LOG_FILE"; then
  echo "" | tee -a "$LOG_FILE"
  echo "=== BUILD FAILED! Full log saved to: $LOG_FILE ==="
  read -r -p "Press Enter to close..."
  exit 1
fi

echo "=== Build succeeded! Launching main.exe (log: $RUN_LOG) ===" | tee -a "$LOG_FILE"
./main.exe 2>&1 | tee "$RUN_LOG"
EXIT_CODE=${PIPESTATUS[0]}

echo "=== main.exe exited with code $EXIT_CODE ===" | tee -a "$RUN_LOG"
if [ "$EXIT_CODE" -ne 0 ]; then
  read -r -p "Game crashed/exited non-zero. Press Enter to close..."
fi