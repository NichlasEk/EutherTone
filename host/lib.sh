#!/bin/bash
set -e
cd "$(dirname "$0")/../.local"
export PATH="$PWD/cross/bin:$PATH"
mkdir -p newv3
prefix=$PWD/cross
export CFLAGS_FOR_TARGET='-march=ubicom32v3 -Os -ffunction-sections -fdata-sections'
export CC_FOR_TARGET="ubicom32-elf-gcc -march=ubicom32v3 -Os -ffunction-sections -fdata-sections" CC="ubicom32-elf-gcc -march=ubicom32v3 -ffunction-sections -fdata-sections" CCAS="ubicom32-elf-gcc -march=ubicom32v3" AR=ubicom32-elf-ar RANLIB=ubicom32-elf-ranlib
cd newv3
if [ ! -f Makefile ]; then
 CFLAGS="$CFLAGS_FOR_TARGET -std=gnu99" ../sdk/ubicom32toolchain/newlib/configure --host=ubicom32-elf --target=ubicom32-elf --prefix="$prefix" --disable-multilib --disable-newlib-supplied-syscalls --disable-newlib-io-float
fi
make -j6 MAKEINFO=true CC_FOR_BUILD="gcc -std=gnu89 -include string.h"
make MAKEINFO=true CC_FOR_BUILD="gcc -std=gnu89 -include string.h" install
unset CC_FOR_TARGET CC CCAS AR RANLIB
cd ../gccbuild
sed -i "s/ -Wno-error=[a-z-]*//g" gcc/libgcc.mvars
make -j6 MAKEINFO=true LIBCFLAGS_FOR_TARGET="$CFLAGS_FOR_TARGET" CFLAGS_FOR_TARGET="$CFLAGS_FOR_TARGET" all-target-libgcc
make MAKEINFO=true LIBCFLAGS_FOR_TARGET="$CFLAGS_FOR_TARGET" CFLAGS_FOR_TARGET="$CFLAGS_FOR_TARGET" install-target-libgcc
