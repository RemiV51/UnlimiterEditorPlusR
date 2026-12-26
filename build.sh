#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$root"

CXX=${CXX:-i686-w64-mingw32-g++}
WINDRES=${WINDRES:-i686-w64-mingw32-windres}
mkdir -p build

"$WINDRES" -I src -o build/version.o src/version.rc
"$CXX" -m32 -std=c++17 -O2 -s -DWIN32 -D_WIN32 -municode \
    -shared src/editor_plus.cpp build/version.o src/UnlimiterEditorPlus.def \
    -lgdi32 -luser32 -lkernel32 \
    -static-libgcc -static-libstdc++ \
    -Wl,--enable-auto-import \
    -o build/UnlimiterEditorPlus.dll
