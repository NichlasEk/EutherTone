"""Read the user's EutherTV shareware data locally. No network fetches."""
import os
from pathlib import Path
import hashlib
import sys
os.umask(0o077)
tv=Path(sys.argv[1])
src=tv/'firmware-kandidater/27-doom-shareware/IC4020.bin'
with src.open('rb') as f:
    f.seek(0x115000)
    wad=f.read(4196020)
digest=hashlib.sha256(wad).hexdigest()
if digest!='1d7d43be501e67d927e415e0b8f3e29c3bf33075e859721816f652a526cac771':
    raise ValueError('EutherTV shareware hash mismatch')
path=Path('private/doom1.wad')
if not path.exists():
    with path.open('xb') as f:
        f.write(wad)
        os.fchmod(f.fileno(),0o400)
if path.read_bytes()!=wad:
    raise ValueError('conflicting local data')
print('EutherTV shareware verified',len(wad),digest)
