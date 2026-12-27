#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
export PATH="$PWD/.local/cross/bin:$PATH"
mkdir -p .local/lan
if ! test -d .local/lwip; then
 git clone --depth 1 --branch STABLE-2_2_1_RELEASE https://github.com/lwip-tcpip/lwip.git .local/lwip
fi
test "$(git -C .local/lwip rev-parse HEAD)" = 77dcd25a72509eb83f72b033d219b1d40cd8eb95
git -C .local/lwip diff --exit-code HEAD -- src
make -s -j8 -C .local/lan -f ../../lan/Makefile network.elf
