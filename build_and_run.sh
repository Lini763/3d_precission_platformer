#!/usr/bin/env bash
set -uo pipefail

# Use current directory (or optional $1 path) so the project can live anywhere.
DIR="${1:-$PWD}"
LOG_FILE="$DIR/build.log"
RUN_LOG="$DIR/run.log"

cd "$DIR" || {
  echo "ERROR: Cannot cd into $DIR"
  read -r -p "Press Enter to exit..."
  exit 1
}

: > "$LOG_FILE"

RED='\033[1;31m'
YEL='\033[1;33m'
GRN='\033[1;32m'
RST='\033[0m'

warn_danger() {
  printf "${RED}[DANGER] %s${RST}\n" "$1" | tee -a "$LOG_FILE"
}

warn_check() {
  printf "${YEL}[CHECK]  %s${RST}\n" "$1" | tee -a "$LOG_FILE"
}

mapfile -t SRCS < <(
  find . -maxdepth 3 -name "*.cpp" \
    ! -path "./dead_code/*" \
    ! -path "./old/*" \
    ! -path "./level.cpp" \
    | sort
)

if [ "${#SRCS[@]}" -eq 0 ]; then
  warn_danger "No .cpp files found in $DIR"
  read -r -p "Press Enter to exit..."
  exit 1
fi

# Collect -I paths dynamically from existing project folders (no hardcoded layout required).
INCLUDE_FLAGS=( "-I." )
for d in camera levelsystem player physicsystem shadowsystem Collisionsystem enemysystem collision level; do
  [ -d "$DIR/$d" ] && INCLUDE_FLAGS+=( "-I$d" )
done
[ -d "/mingw64/include" ] && INCLUDE_FLAGS+=( "-I/mingw64/include" )

LIB_FLAGS=()
[ -d "/mingw64/lib" ] && LIB_FLAGS+=( "-L/mingw64/lib" )
LIB_FLAGS+=( -lraylib -lopengl32 -lgdi32 -lwinmm )

DANGER_FOUND=0

echo "=== Reference & Danger Gate ===" | tee -a "$LOG_FILE"

# 1. Check local #include "..." targets against ., source dir, and -I folders.
while IFS= read -r cpp_file; do
  cpp_dir="$(dirname "$cpp_file")"
  while IFS= read -r inc_path; do
    case "$inc_path" in
      raylib.h|raymath.h|rlgl.h|rcamera.h) continue ;;
    esac
    found=0
    for base in "$DIR" "$cpp_dir" "${INCLUDE_FLAGS[@]#-I}"; do
      if [ -f "$base/$inc_path" ]; then
        found=1
        break
      fi
    done
    if [ "$found" -eq 0 ]; then
      warn_danger "Missing #include \"$inc_path\" in $cpp_file"
      DANGER_FOUND=1
    fi
  done < <(grep -oE '#include[[:space:]]+"[^"]+"' "$cpp_file" | awk -F'"' '{print $2}')
done < <(printf '%s\n' "${SRCS[@]}")

# 2. Scan for high-risk out-of-bounds / stream / lifetime patterns (blocks compile).
DANGER_REGEX='(<=.*[Gg]ridSize|>=.*[Gg]ridSize|\[[[:space:]]*numVoxels[[:space:]]*\]|reinterpret_cast<[^>]*>\([^)]*\)[[:space:]]*;|strcpy\(|sprintf\(|gets\()'
while IFS= read -r hit; do
  warn_danger "Potential OOB/unsafe pattern: $hit"
  DANGER_FOUND=1
done < <(grep -rnE "$DANGER_REGEX" "${SRCS[@]}" 2>/dev/null || true)

# 3. Advisory check for .vox assets (warn, don't block if running a synthetic test).
if ! compgen -G "$DIR/levels/*.vox" > /dev/null && ! compgen -G "$DIR/*.vox" > /dev/null; then
  warn_check "No .vox files found in levels/ or project root."
fi

if [ "$DANGER_FOUND" -ne 0 ]; then
  echo "" | tee -a "$LOG_FILE"
  warn_danger "COMPILE BLOCKED: Fix dangerous/missing references above before building."
  read -r -p "Press Enter to close..."
  exit 1
fi

rm -f main.exe

echo "=== Compiling (${SRCS[*]}) ===" | tee -a "$LOG_FILE"
COMPILE_OUT="$DIR/.compile_warn.tmp"
if ! g++ -std=c++17 -O2 -Wall -Wextra -Werror=return-type \
  "${SRCS[@]}" \
  -o main.exe \
  "${INCLUDE_FLAGS[@]}" \
  "${LIB_FLAGS[@]}" \
  2>&1 | tee "$COMPILE_OUT" | tee -a "$LOG_FILE"; then
  echo "" | tee -a "$LOG_FILE"
  warn_danger "BUILD FAILED! Undefined/missing symbols:"
  grep -iE "undefined reference|no such file or directory" "$COMPILE_OUT" || true
  rm -f "$COMPILE_OUT"
  read -r -p "Press Enter to close..."
  exit 1
fi

# Block launch/accepting build if dangerous compiler diagnostics appeared.
if grep -qE "warning: (array subscript .* is above array bounds|array subscript .* is below array bounds|misleading-indentation|type-limits|unused-variable|uninitialized)" "$COMPILE_OUT"; then
  warn_danger "BUILD BLOCKED BY DANGEROUS WARNINGS (see above)."
  rm -f "$COMPILE_OUT" main.exe
  exit 1
fi
rm -f "$COMPILE_OUT"

printf "${GRN}=== Build succeeded! Launching main.exe ===${RST}\n" | tee -a "$LOG_FILE"
./main.exe 2>&1 | tee "$RUN_LOG"
EXIT_CODE=${PIPESTATUS[0]}

echo "=== main.exe exited with code $EXIT_CODE ===" | tee -a "$RUN_LOG"
if [ "$EXIT_CODE" -ne 0 ]; then
  read -r -p "Game crashed/exited non-zero. Press Enter to close..."
fi