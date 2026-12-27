#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tv=${EUTHERTV:-/run/media/nichlas/Liteon500MB/EutherTV}
sdk=$tv/sdk/doom
mkdir -p .local/native private
chmod 700 private
python3 host/prepare.py "$tv"
python3 host/level.py
dg=$PWD/.local/dg
rev=e257a09527062bfb986b6e5e0780839b6cbd5b71
if [[ ! -d "$dg" ]]; then
    git clone https://github.com/ozkl/doomgeneric "$dg"
    git -C "$dg" checkout --detach "$rev"
fi
test "$(git -C "$dg" rev-parse HEAD)" = "$rev"
src="$dg/doomgeneric"
patch -s -o .local/native/i_sound.c "$src/i_sound.c" "$sdk/i_sound.patch"
patch -s -o .local/native/p_pspr.c "$src/p_pspr.c" "$sdk/p_pspr.patch"
sed '/^void S_ChangeMusic(int musicnum, int looping)/{n;a\    return; /* digital effects only */
}' "$src/s_sound.c" >.local/native/s_sound.c
make -j6 -C .local/native -f ../../host/engine.mk SRC="$src" SDK="$sdk" bridge
