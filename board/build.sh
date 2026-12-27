#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
export PATH="$PWD/.local/cross/bin:$PATH"
sdk=${EUTHERTV:-/run/media/nichlas/Liteon500MB/EutherTV}/sdk/doom
src=$PWD/.local/dg/doomgeneric
mkdir -p .local/board
cp .local/native/{i_sound,p_pspr,s_sound}.c .local/board/
sed 's/"doom2.wad"/"e1m1.wad"/' "$sdk/runtime.c" >.local/board/runtime.c
sed 's/DOOMGENERIC_RESY \* 4/DOOMGENERIC_RESY * sizeof(pixel_t)/' "$src/doomgeneric.c" >.local/board/doomgeneric.c
# One browser pull advances a bounded step. Skip blocking wipe transitions.
sed 's/if (gamestate != wipegamestate)/if (0)/' "$src/d_main.c" >.local/board/d_main.c
sed 's/gamemap = wminfo.next+1;/gamemap = 1;/' "$src/g_game.c" >.local/board/g_game.c
python3 - <<'PY'
from pathlib import Path
src=Path('host/play.html').read_bytes().replace(b'<html lang="sv">',b'<html lang="sv" data-target="board">')
Path('.local/board/client.h').write_text('static const unsigned char ui[]={' + ','.join(map(str,src)) + ',0};\n')
PY
make -j8 -C .local/board -f ../../board/board.mk SRC="$src" SDK="$sdk" board.elf
