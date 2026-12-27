#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p .local
cd .local
rev=378f930f9d77a3c37c8043632bde3ad6d8e4b222
if [[ ! -d sdk ]]; then
    git clone --no-checkout --filter=blob:none https://github.com/jameshilliard/ubicom32.git sdk
    git -C sdk sparse-checkout init --cone
    git -C sdk sparse-checkout set ubicom32toolchain
    git -C sdk checkout --detach "$rev"
fi
test "$(git -C sdk rev-parse HEAD)" = "$rev"
export PATH="$PWD/cross/bin:$PATH"
mkdir -p binbuild gccbuild cross
export CFLAGS='-O2 -std=gnu89 -fcommon -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion'
prefix=$PWD/cross
cd binbuild
if [[ ! -f Makefile ]]; then
    ../sdk/ubicom32toolchain/configure --target=ubicom32-elf --prefix="$prefix" \
      --disable-werror --disable-nls --disable-gdb --disable-sim --disable-gcc \
      --disable-newlib --disable-libssp --disable-libgloss
fi
make -j6 MAKEINFO=true all-binutils all-gas all-ld
make MAKEINFO=true install-binutils install-gas install-ld
cd ../gccbuild
export CFLAGS_FOR_BUILD="$CFLAGS"
if [ ! -f Makefile ]; then
 ../sdk/ubicom32toolchain/gcc/configure --target=ubicom32-elf --prefix="$(realpath ../cross)" --enable-languages=c --disable-bootstrap --disable-werror --disable-nls --disable-libssp --disable-shared --disable-threads --without-headers --with-newlib --disable-multilib
fi
make -j6 MAKEINFO=true all-gcc
make MAKEINFO=true install-gcc
