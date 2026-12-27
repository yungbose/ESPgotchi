#!/usr/bin/env bash
# Builds and runs the desktop tests, with address and undefined-behaviour checks: tools/test.sh [NAME_PATTERN]
# Needs a C compiler, CMake, and Python with numpy and Pillow. Uses Ninja if it is there.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd); B=$R/firmware/tests/build; L=$B/build.log
command -v cmake >/dev/null || { echo "test: cmake is missing. On a Mac: brew install cmake. On Debian or Ubuntu: sudo apt install cmake" >&2; exit 1; }
python3 -c "import numpy, PIL" 2>/dev/null || { echo "test: Python needs numpy and Pillow: python3 -m venv .venv && . .venv/bin/activate && pip install -r requirements.txt" >&2; exit 1; }
mkdir -p "$B"
G="Unix Makefiles"; command -v ninja >/dev/null && G=Ninja
# A folder set up for the other generator, or moved, has to start again.
if [ -f "$B/CMakeCache.txt" ] && ! { grep -qF "CMAKE_GENERATOR:INTERNAL=$G" "$B/CMakeCache.txt" && grep -qF "CMAKE_HOME_DIRECTORY:INTERNAL=$R/firmware/tests" "$B/CMakeCache.txt"; }; then rm -rf "$B"; mkdir -p "$B"; fi
cmake -S "$R/firmware/tests" -B "$B" -G "$G" -DPython3_EXECUTABLE="$(command -v python3)" >"$L" 2>&1 || { cat "$L"; exit 1; }
cmake --build "$B" --parallel 6 >"$L" 2>&1 || { cat "$L"; exit 1; }
ctest --test-dir "$B" -j 6 --output-on-failure ${1:+-R "$1"} | grep -vE '^(Internal|Test project)|^$|Start +[0-9]+:'
