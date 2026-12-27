#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.local/model"
s=../sdk/ubicom32toolchain
c=$s/sid/component/cgen-cpu
b=../binbuild
g++ -std=gnu++11 -O2 -fpermissive -include cstring -include cstdint -include cstdlib -I. -I$s/sid/include -I$c -I$c/ubicom32 -I$b/bfd -I$s/include ../../target-ip5k/run.cpp bounded.o ubicom32bf-{decode,sem}.o tracedis.o cgen-fpu.o fp.o compCGEN.o $b/opcodes/.libs/libopcodes.a $b/bfd/.libs/libbfd.a $b/libiberty/libiberty.a -lz -o game-sim
ulimit -c 0
ulimit -f 8192
timeout 240 ./game-sim ../gamev3/game.bin ../../private/e1m1.wad ../../private/emulated-payload.bin
