#!/usr/bin/env bash
# Build AudioOutputSwitcher.dll and OutputSwitcherHelper.exe (Windows x64).
# Usage: bash source/build.sh /path/to/AIMP-SDK/Source/Cpp [output-directory]
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"
cd "$PROJECT_ROOT"
SDK_CPP="${1:?Pass the path to the AIMP SDK C++ headers}"
OUT_DIR="${2:-build}"
CXX="${CXX:-x86_64-w64-mingw32-g++}"

if [[ ! -f "$SDK_CPP/apiCore.h" ]]; then
  echo "ERROR: '$SDK_CPP' does not contain apiCore.h (wrong AIMP SDK include directory)." >&2
  exit 2
fi
if ! command -v "$CXX" >/dev/null 2>&1; then
  echo "ERROR: MinGW-w64 compiler '$CXX' was not found." >&2
  exit 3
fi

mkdir -p "$OUT_DIR"
COMMON=(
  -std=c++17 -O2 -Wall -Wextra -Wno-overloaded-virtual
  -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00
  -static-libgcc -static-libstdc++
)

"$CXX" "${COMMON[@]}" -shared -Wl,--kill-at \
  -I"$SDK_CPP" \
  -o "$OUT_DIR/AudioOutputSwitcher.dll" \
  src/OutputSwitcher.cpp \
  -luser32 -lgdi32 -lole32 -luuid -lpropsys

"$CXX" "${COMMON[@]}" -mwindows \
  -o "$OUT_DIR/OutputSwitcherHelper.exe" \
  src/OutputSwitcherHelper.cpp \
  -lole32 -luuid -lpropsys -lshell32

file "$OUT_DIR/AudioOutputSwitcher.dll" | grep -F 'PE32+' >/dev/null
file "$OUT_DIR/OutputSwitcherHelper.exe" | grep -F 'PE32+' >/dev/null

echo "Built: $OUT_DIR/AudioOutputSwitcher.dll"
echo "Built: $OUT_DIR/OutputSwitcherHelper.exe"
