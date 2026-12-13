#!/usr/bin/env bash
# Cross-build the portable native client. Use the 64-bit SDL2 MinGW SDK.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${SDL2_MINGW:?Set SDL2_MINGW to the Windows x64 SDL2 development tree}"
compiler=${WINCXX:-x86_64-w64-mingw32-g++-posix}
out=build/mill-win64
mkdir -p "$out"
"$compiler" -O3 -std=c++20 -Wall -Wextra -Wpedantic -DNDEBUG -ffp-contract=off \
    -DVOXICS_DESKTOP -Iinclude -I"$SDL2_MINGW/include/SDL2" -pthread \
    src/narrowphase_executor.cpp src/lab/collapse/contact.cpp \
    src/lab/mill/{site,skin,support,rigid,grains,world}.cpp \
    apps/mill/{render,overlay,game,gl,main}.cpp \
    -static -Wl,--no-insert-timestamp -s -mwindows -o "$out/Voxics-Mill.exe" \
    -L"$SDL2_MINGW/lib" -lmingw32 -lSDL2 \
    -lm -ldinput8 -ldxguid -ldxerr8 -luser32 -lgdi32 -lwinmm -limm32 \
    -lole32 -loleaut32 -lshell32 -lsetupapi -lversion -luuid
cp "$SDL2_MINGW/../LICENSE.txt" "$out/SDL2-LICENSE.txt"
cp docs/licenses/OpenSans.txt "$out/OpenSans.txt"
echo "Built $out/Voxics-Mill.exe"
