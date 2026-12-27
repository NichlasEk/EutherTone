#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.local/model"
s=../sdk/ubicom32toolchain
c=$s/sid/component/cgen-cpu
b=../binbuild
fn=$(../cross/bin/ubicom32-elf-nm ../lan/network.elf | awk '$3=="et_assert"{print $1}')
test -n "$fn"
slirp=()
if pkg-config --atleast-version=4.9 slirp; then
 read -ra slirp <<< "-DUSE_SLIRP $(pkg-config --cflags --libs slirp)"
fi
g++ -std=gnu++11 -O2 -fpermissive -DET_ASSERT=0x"$fn" -include cstring -include cstdint -include cstdlib -I. -I../lan -I$s/sid/include -I$c -I$c/ubicom32 -I$b/bfd -I$s/include ../../lan/sim.cpp bounded.o ubicom32bf-{decode,sem}.o tracedis.o cgen-fpu.o fp.o compCGEN.o $b/opcodes/.libs/libopcodes.a $b/bfd/.libs/libbfd.a $b/libiberty/libiberty.a -lz "${slirp[@]}" -o lan-sim.new
mv lan-sim.new lan-sim
cd ../..
ulimit -c 0
timeout 120 .local/model/lan-sim
