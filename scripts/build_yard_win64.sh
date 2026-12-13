#!/usr/bin/env bash
# A standalone x86-64 Windows program using the POSIX MinGW-w64 toolchain.
# Point SDL2_MINGW at the x86_64-w64-mingw32 directory in the SDL2 MinGW
# development archive. No other executables or runtime downloads are needed.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${SDL2_MINGW:?Set SDL2_MINGW to the Windows x64 SDL2 development tree}"
compiler=${WINCXX:-x86_64-w64-mingw32-g++-posix}
impl=src/lab/collapse
yard=apps/collapse
out=build/win64
mkdir -p "$out"
"$compiler" -O3 -std=c++20 -Wall -Wextra -Wpedantic -DNDEBUG -ffp-contract=off \
    -Iinclude -I"$SDL2_MINGW/include/SDL2" -DVOXICS_DESKTOP \
    src/brickmap.cpp src/narrowphase_executor.cpp \
    "$impl"/{building,contact,dynamics,simulation}.cpp \
    "$yard"/{main,scene,render,hud,player,art}.cpp \
    -o "$out/Voxics.exe" -static -pthread -L"$SDL2_MINGW/lib" -lmingw32 -lSDL2 \
    -mwindows -Wl,--no-insert-timestamp -lm -ldinput8 -ldxguid -ldxerr8 \
    -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lshell32 -lsetupapi \
    -lversion -luuid -s
cp "$SDL2_MINGW/../LICENSE.txt" "$out/SDL2-LICENSE.txt"
echo "Built $out/Voxics.exe"
