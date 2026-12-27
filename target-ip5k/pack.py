"""Private simulator payload only. No reset vector, loader or programmer."""
from pathlib import Path
import ctypes as c
import os, struct, hashlib

os.umask(0o077)
d=Path('private/e1m1.wad').read_bytes()
if hashlib.sha256(d).hexdigest()!='420af16f155d123c318f4a352d341b3fdce6acd8a65219bc7974b8b0bc5fe94e':
    raise ValueError('unexpected WAD')
lib=c.CDLL('liblz4.so.1')
buf=c.create_string_buffer(131072)
packed=bytearray()
for i in range(0,len(d),65536):
    page=d[i:i+65536]
    n=lib.LZ4_compress_HC(page,buf,len(page),len(buf),12)
    restored=c.create_string_buffer(65536)
    if n<=0 or lib.LZ4_decompress_safe(buf,restored,n,65536)!=len(page) or restored.raw[:len(page)]!=page:
        raise ValueError('compression error')
    packed+=struct.pack('>I',n)+buf.raw[:n]
app=Path('.local/gamev3/game.bin').read_bytes()
ui=Path('host/play.html').read_bytes()
if len(app)>0x70000 or len(packed)>0x1e0000 or len(ui)>0x10000:
    raise ValueError('layout overflow')
# Offsets relative to the simulated flash window at 0x60190000.
blob=bytearray(b'\xff'*0x260000)
blob[:len(app)]=app
blob[0x70000:0x70000+len(packed)]=packed
blob[0x250000:0x250000+len(ui)]=ui
path=Path('private/emulated-payload.bin')
path.write_bytes(blob)
print('app',len(app),'LZ4',len(packed),'ui',len(ui),'total used',len(app)+len(packed)+len(ui))
print('sim payload',hashlib.sha256(blob).hexdigest())
