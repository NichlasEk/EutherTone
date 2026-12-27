"""Build the standalone DHCP variant from the byte-verified first game build."""
import hashlib
import os
from pathlib import Path
import subprocess as sp
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from board.image import copycheck, compressed, checked, WAD, symbols, PRIVATE, TOOLS
from flash_board import images, EMPTY, sector

BUILD=ROOT/'.local/lan'
TARGET=PRIVATE/'lan-candidate.bin'
PORT=0x3b0000

def tool(name,*args):
    return sp.check_output([str(TOOLS/f'ubicom32-elf-{name}'),*args],cwd=BUILD)

def build():
    os.umask(0o077)
    _,old=images()
    if any(sector(old,i)!=EMPTY for i in range(59,64)):
        raise ValueError('reserved sectors are occupied')
    syms={f[2]:int(f[0],16) for line in tool('nm','network.elf').decode().splitlines()
          if len(f:=line.split())==3}
    app=(ROOT/'.local/board/board.bin').read_bytes()
    wad=compressed(checked('e1m1.wad',WAD))
    net=(BUILD/'network.bin').read_bytes()
    port=(BUILD/'port.bin').read_bytes()
    parts={'APP':app,'WAD':wad,'NET':net,'PORT':port}
    if (len(app)!=414660 or old[0x191000:0x191000+len(app)]!=app or
        len(wad)!=1744488 or old[0x200000:0x200000+len(wad)]!=wad or
        syms['et_route']!=symbols()['et_route'] or syms['et_route']!=0x409b0f14 or
        syms['__image_end']!=0x40450000+len(net) or syms['port_main']!=0x3ffc4000 or
        syms['eth']!=0x3ffd0000 or syms['network_main']!=0x40450000 or
        len(net)+len(port)>2*65536 or not len(port) or any(len(x)%4 for x in parts.values())):
        raise ValueError('layout or first build differs')
    h=''.join(f'#define {k}_SIZE {len(v)}u\n#define {k}_HASH {copycheck(v):#010x}u\n'
              for k,v in parts.items())+f'#define BSS_END {syms["__bss_end"]:#010x}u\n'
    (BUILD/'boot.h').write_text(h)
    tool('gcc','-march=ubicom32v3','-Os','-std=gnu99','-ffreestanding','-nostdlib',
         '-nostartfiles','-I.','../../lan/boot.S','../../lan/boot.c',
         '-Wl,-T,../../board/bootstrap.ld','-o','boot.elf')
    tool('objcopy','-O','binary','boot.elf','boot.bin')
    boot=(BUILD/'boot.bin').read_bytes()
    if not 0<len(boot)<=4096:
        raise ValueError('bad boot size')
    image=bytearray(old)
    image[0x190000:0x191000]=boot.ljust(4096,b'\xff')
    image[PORT:PORT+len(net)+len(port)]=net+port
    if len(image)!=len(old) or image[0x191000:PORT]!=old[0x191000:PORT]:
        raise ValueError('game changed')
    tmp=TARGET.with_suffix('.tmp')
    tmp.write_bytes(image)
    tmp.replace(TARGET)
    print(f'{len(boot)} boot bytes, {len(net)} network bytes, {len(port)} OCM bytes')
    print(hashlib.sha256(image).hexdigest(),TARGET)
if __name__=='__main__':
    build()
