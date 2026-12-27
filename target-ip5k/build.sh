#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PWD/.local/cross/bin:$PATH"
sdk=${EUTHERTV:-/run/media/nichlas/Liteon500MB/EutherTV}/sdk/doom
src=$PWD/.local/dg/doomgeneric
mkdir -p .local/gamev3
cp .local/native/{i_sound,p_pspr,s_sound}.c .local/gamev3/
sed 's/"doom2.wad"/"e1m1.wad"/' "$sdk/runtime.c" >.local/gamev3/runtime.c
sed 's/DOOMGENERIC_RESY \* 4/DOOMGENERIC_RESY * sizeof(pixel_t)/' "$src/doomgeneric.c" >.local/gamev3/doomgeneric.c
make -j6 -k -C .local/gamev3 -f ../../target-ip5k/game.mk SRC="$src" SDK="$sdk" game.elf
