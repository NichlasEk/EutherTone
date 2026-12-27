#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PWD/.local/cross/bin:$PATH"
mkdir -p .local
cc -std=c99 -Wall -Wextra -Werror -fPIC -shared -O2 net/tone.c -o .local/tone.so
python3 net/test.py
ubicom32-elf-gcc -march=ubicom32v3 -Os -ffreestanding -Wall -Werror -c net/tone.c -o .local/tone.o
ubicom32-elf-ld -Ttext 0x40000000 -e tone_strip -o .local/tone.elf .local/tone.o
ubicom32-elf-size .local/tone.elf
ubicom32-elf-objdump -d .local/tone.elf > .local/tone.dis
