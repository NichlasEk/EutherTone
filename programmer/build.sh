#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
case ${1:-combo} in baseline|combo|page) ;; *) echo "Use baseline, combo or page" >&2; exit 2 ;; esac
dest="$PWD/.local"
mkdir -p "$dest"
src="$dest/open"
if [[ ! -d "$src" ]]; then
    git clone https://github.com/JohnDMcMaster/open-tl866.git "$src"
    git -C "$src" checkout --detach 58f889638992d6a06a94e842fa8efa0a52c407a4
fi
test "$(git -C "$src" rev-parse HEAD)" = 58f889638992d6a06a94e842fa8efa0a52c407a4
git -C "$src" diff --quiet HEAD
git -C "$src" submodule update --init --recursive
work=$(mktemp -d "$dest/build.XXXXXX")
echo "$work"
cp -r "$src/firmware" "$work/"
(cd "$work"; patch -s -p1 < ../../programmer/open-tl866-nand.patch)
mode="$work/firmware/modes/bitbang"
cp programmer/*.h "$mode/"
sed -i 's/NPAGE TSOP40A OD3/NBIN TSOP40A OD4/;s/"NPAGE"/"NBIN"/; /#include "nand_page.h"/i #define NAND_OD4 1' "$mode/main.c"
if [[ ${1:-} != baseline ]]; then
    sed -i '/#include "nand_page.h"/a #include "spi.h"
    /case .N.:/i\    case \x27S\x27:\n        if (!strcmp(cmd_t, "SCAP")) com_println("SBIN M25P32 V1");\n        else if (!strcmp(cmd_t, "SBIN")) spi_block(strtok(NULL, " "));\n        break;' "$mode/main.c"
fi
if [[ ${1:-} == page ]]; then
    python3 programmer/extend_console.py "$work/firmware"
    sed -i '/#include "spi.h"/a #include "page.h"
    /if (!strcmp(cmd_t, "SCAP"))/a\        else if (!strcmp(cmd_t, "SPCAP")) com_println("M25P32 PP256 V1");\n        else if (!strcmp(cmd_t, "SCHK")) spi_program(0);\n        else if (!strcmp(cmd_t, "SPP")) spi_program(1);' "$mode/main.c"
fi
export PATH="/opt/microchip/xc8/bin:$PATH"
export CMAKE_POLICY_VERSION_MINIMUM=3.5
cmake -S "$work/firmware" -B "$work/out" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_TRY_COMPILE_PLATFORM_VARIABLES=CMAKE_POLICY_VERSION_MINIMUM
cmake --build "$work/out" --target tl866-bitbang -j4
python3 programmer/application_hex.py "$work/out/dist/tl866-bitbang.hex" "$work/application.hex"
sha256sum "$work/application.hex"
