#!/bin/bash
set -e
cd "$(dirname "$0")/.."
mkdir -p .local/model
cd .local/model
s=../sdk/ubicom32toolchain
c=$s/sid/component/cgen-cpu
b=../binbuild
if [ ! -f sidconfutil.h ]; then
 CXXFLAGS='-std=gnu++11' bash "$s/sid/include/configure" --target=ubicom32-elf
fi
touch config.h tconfig.h
flags="-std=gnu++11 -O1 -fpermissive -include cstring -include cstdint -include cstdlib -I. -I$s/sid/include -I$c -I$c/ubicom32 -I$b/bfd -I$s/include"
# SID reset iterates over contexts but has only eight address increments.
sed 's/^      h_ar_inc_set (i, 0);/      if (i < 8) h_ar_inc_set (i, 0);/' "$c/ubicom32/ubicom32bf.cxx" > bounded.cxx
grep -q 'if (i < 8) h_ar_inc_set' bounded.cxx
# Immutable test code. Keep reset and explicit instruction writes coherent.
sed -i '/need to do this in case any routine is modifying instruction memory/{n;d;}' bounded.cxx
if ! cmp -s bounded.cxx last.cxx; then rm -f bounded.o; cp bounded.cxx last.cxx; fi
for f in bounded.cxx $c/ubicom32/ubicom32bf{-decode,-sem}.cxx $c/{tracedis,cgen-fpu,fp,compCGEN}.cxx; do
 test -f "$(basename "$f" .cxx).o" || g++ $flags -c "$f"
done
g++ $flags ../../net/sim.cpp bounded.o ubicom32bf-{decode,sem}.o tracedis.o cgen-fpu.o fp.o compCGEN.o $b/opcodes/.libs/libopcodes.a $b/bfd/.libs/libbfd.a $b/libiberty/libiberty.a -lz -o sim.new
mv sim.new sim

../cross/bin/ubicom32-elf-objcopy -O binary ../tone.elf ../tone.bin
input=$(../cross/bin/ubicom32-elf-nm ../tone.elf | awk '$3=="tone_input" {print $1}')
sw=$(../cross/bin/ubicom32-elf-nm ../tone.elf | awk '$3=="tone_switch" {print $1}')
test -n "$sw"
test -n "$input"
hit=$(../cross/bin/ubicom32-elf-nm ../tone.elf | awk '$3=="tone_hit" {print $1}')
test -n "$hit"
echo "$input $sw $hit" > addresses
ulimit -c 0
timeout 120 ./sim ../tone.bin "$input" "$sw" "$hit"
