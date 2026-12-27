"""Report structural metadata only. Never run or display firmware payloads."""
import collections
import hashlib
import lzma
import math
import re
import sys
import zlib
from pathlib import Path
from unpack import arj_layout

MAGICS = {
    'ELF':b'\x7fELF', 'uImage':bytes.fromhex('27051956'), 'FDT':bytes.fromhex('d00dfeed'),
    'SquashFS':b'hsqs','SquashFS-BE':b'sqsh','cramfs':bytes.fromhex('453dcd28'),
    'cramfs-BE':bytes.fromhex('28cd3d45'),'romfs':b'-rom1fs-','UBI':b'UBI#',
    'ZIP':b'PK\x03\x04','XZ':b'\xfd7zXZ\x00','bzip2':b'BZh','LZ4':b'\x04\x22\x4d\x18',
    'PNG':b'\x89PNG','GIF':b'GIF8','JFFS2':b'\x85\x19\x03\x20','JFFS2-BE':b'\x19\x85\x20\x03',
}
WORDS = 'Ubicom IP51 IP50 IP5K IP3K IP5160 IP5170 Ultra ipOS Ubicom32 U-Boot RedBoot CFE bootloader bootcode loader booting firmware upgrade Linux uClinux kernel VxWorks ThreadX FreeRTOS eCos RTOS uCOS LZMA inflate gzip deflate zlib squashfs romfs filesystem file_system jffs cramfs FAT16 NPA201 Ping SIP DHCP RTP ethernet SDRAM DDR UART console flash malloc watchdog serial'.split()


def entropy(data):
    return -sum((n/len(data))*math.log2(n/len(data)) for n in collections.Counter(data).values())


def streams(data):
    pat = rb'\x1f\x8b\x08|\x78[\x01\x5e\x9c\xda]|[\x5d\x6d\x5e]\x00\x00[\x01\x02\x04\x08\x10\x20\x40\x80]\x00'
    for m in re.finditer(pat,data):
        off=m.start()
        if len(m[0])==5:
            formats=['alone','raw5','raw13']
        else:
            formats=['gzip' if len(m[0])==3 else 'zlib']
        for kind in formats:
            skip=0
            try:
                if kind in ('gzip','zlib'):
                    d=zlib.decompressobj(31 if kind=='gzip' else 15)
                elif kind=='alone':
                    d=lzma.LZMADecompressor(lzma.FORMAT_ALONE,memlimit=32<<20)
                else:
                    skip=int(kind[3:])
                    p=m[0][0]
                    d=lzma.LZMADecompressor(lzma.FORMAT_RAW,filters=[dict(
                        id=lzma.FILTER_LZMA1,dict_size=1<<23,lc=p%9,lp=p//9%5,pb=p//45)])
                out=d.decompress(data[off+skip:],16<<20)
                if d.eof and len(out)>=32:
                    yield off,len(data)-off-len(d.unused_data),kind,out
                    break
            except (lzma.LZMAError,zlib.error,EOFError):
                pass


def archives(data):
    """Find single-file method 1 archives without displaying member names."""
    for m in re.finditer(b'\x60\xea',data):
        try:
            yield (m.start(),*arj_layout(data,m.start()))
        except ValueError:
            continue


def report(data):
    print('bytes',len(data),'sha256',hashlib.sha256(data).hexdigest())
    for pos in range(0,min(0x200000,len(data)),4096):
        if data[pos:pos+4]==bytes.fromhex('c90055aa'):
            print(f'Ubicom boot marker {pos:06x}')
    for start,payload,end,size,expanded,crc in archives(data):
        print(f'ARJ1 {start:06x}..{end:06x} payload={payload:06x} packed={size} '
              f'expanded={expanded} declared_crc32={crc:08x}')
    for name,sig in list(MAGICS.items())+[(w,w.encode()) for w in WORDS]:
        hits=[m.start() for m in re.finditer(re.escape(sig),data,0 if name in MAGICS else re.I)]
        if hits:
            print(name,len(hits),*(f'{i:06x}' for i in hits[:6]))
    for val in (0,255):
        for m in re.finditer(bytes([val])+b'{1024,}',data):
            print(f'fill {val:02x} {m.start():06x}..{m.end():06x} exclusive')
    for base in range(0,len(data),0x80000):
        print(f'{base:06x}',*(f'{entropy(data[i:i+65536]):.2f}' for i in range(base,min(len(data),base+0x80000),65536)))
    for off,size,kind,out in streams(data):
        print(f'{kind} {off:06x} compressed={size} expanded={len(out)} sha256={hashlib.sha256(out).hexdigest()}')


if __name__=='__main__':
    report(Path(sys.argv[1]).read_bytes())
