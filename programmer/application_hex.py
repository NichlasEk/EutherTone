"""Keep only application records, excluding PIC configuration and bootloader."""
import sys
from pathlib import Path

src, dst = map(Path, sys.argv[1:])
base = 0
output = []
image = {}
for line in src.read_text().splitlines():
    b = bytes.fromhex(line[1:])
    if not line.startswith(':') or len(b) != b[0]+5 or sum(b) & 255:
        raise ValueError('Invalid HEX checksum or length')
    kind, data = b[3], b[4:-1]
    if kind == 4:
        base = int.from_bytes(data, 'big') << 16
    elif kind == 0:
        addr = base + int.from_bytes(b[1:3], 'big')
        if addr == 0x1fff8 and len(data) == 6:
            continue
        for offset, value in enumerate(data, addr):
            if not 0x1800 <= offset < 0x1fc00 or offset in image:
                raise ValueError(f'Invalid application address {offset:x}')
            image[offset] = value
    elif kind != 1:
        raise ValueError('Unexpected HEX type')
    output.append(line)
if min(image) != 0x1800 or bytes(image[x] for x in range(0x1fbfc, 0x1fc00)) != bytes.fromhex('55aaa55a'):
    raise ValueError('Bad application entry or signature')
if output[-1] != ':00000001FF':
    raise ValueError('Missing EOF')
dst.write_text('\n'.join(output)+'\n')
