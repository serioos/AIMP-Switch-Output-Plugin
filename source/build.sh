#!/usr/bin/env bash
# Build SwitchOutput for 64-bit AIMP on Windows using MinGW-w64.
# Usage: ./build.sh /path/to/AIMP-SDK/Sources/Cpp [output.dll]
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SDK_INPUT="${1:-}"
OUT_INPUT="${2:-$SCRIPT_DIR/../aimp_switchOutput.dll}"

if [[ -z "$SDK_INPUT" || ! -d "$SDK_INPUT" ]]; then
  echo "Usage: $0 /path/to/AIMP-SDK/Sources/Cpp [output.dll]" >&2
  exit 2
fi
SDK_DIR="$(cd -- "$SDK_INPUT" && pwd)"

for header in \
  apiActions.h apiCore.h apiMUI.h apiMessages.h \
  apiObjects.h apiOptions.h apiPlayer.h apiPlugin.h; do
  if [[ ! -f "$SDK_DIR/$header" ]]; then
    echo "Error: required AIMP SDK header not found: $SDK_DIR/$header" >&2
    echo "Pass the AIMP SDK Sources/Cpp directory (the one containing apiCore.h)." >&2
    exit 2
  fi
done

CXX="${CXX:-x86_64-w64-mingw32-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
  echo "Error: $CXX (MinGW-w64 x86-64 C++ compiler) was not found in PATH." >&2
  exit 127
fi

TARGET="$($CXX -dumpmachine)"
if [[ "$TARGET" != x86_64-w64-mingw32* ]]; then
  echo "Error: expected an x86_64-w64-mingw32 compiler, got: $TARGET" >&2
  exit 2
fi

mkdir -p "$(dirname -- "$OUT_INPUT")"

"$CXX" \
  -std=c++17 -O2 -s \
  -fno-devirtualize -fno-devirtualize-speculatively \
  -Wall -Wextra -Wno-overloaded-virtual \
  -shared -static -static-libgcc -static-libstdc++ \
  -Wl,--kill-at -Wl,--no-undefined \
  -I"$SDK_DIR" \
  -o "$OUT_INPUT" \
  "$SCRIPT_DIR/switchoutput.cpp" \
  -luser32 -lgdi32 -lole32 -luuid

echo "Built: $OUT_INPUT"
