"""Private, one-map working set from the exact EutherTV shareware image."""
import ctypes as c
from pathlib import Path
import zlib,struct,hashlib,os
os.umask(0o077)
d=Path('private/doom1.wad').read_bytes()
if hashlib.sha256(d).hexdigest()!='1d7d43be501e67d927e415e0b8f3e29c3bf33075e859721816f652a526cac771':
    raise ValueError('unsupported source')
_,n,o=struct.unpack_from('<4sII',d)
out=bytearray(12)
directory=bytearray()
for i in range(n):
    a,size,name=struct.unpack_from('<II8s',d,o+i*16)
    if 17<=i<105 or name.startswith((b'D_',b'DEMO')):
        continue
    directory+=struct.pack('<II8s',len(out),size,name)
    out+=d[a:a+size]
struct.pack_into('<4sII',out,0,b'IWAD',len(directory)//16,len(out))
out+=directory
path=Path('private/e1m1.wad')
if not path.exists():
    with path.open('xb') as f:
        f.write(out)
    path.chmod(0o400)
if path.read_bytes()!=out:
    raise ValueError('conflicting file')
print('E1M1 + common assets and SFX',len(out),hashlib.sha256(out).hexdigest())
lib=c.CDLL('liblz4.so.1')
for step in [4096,16384,65536]:
    total=z=0
    for i in range(0,len(out),step):
        page=bytes(out[i:i+step])
        buf=c.create_string_buffer(step*2)
        m=lib.LZ4_compress_HC(page,buf,len(page),len(buf),12)
        restored=c.create_string_buffer(step)
        if not m or lib.LZ4_decompress_safe(buf,restored,m,step)!=len(page) or restored.raw[:len(page)]!=page:
            raise ValueError('LZ4')
        total+=min(m,len(page))+4
        z+=min(len(zlib.compress(page,9)),len(page))+4
    print('page',step,'LZ4 HC + index',total,'zlib + index',z)
