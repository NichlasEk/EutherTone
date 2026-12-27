"""Build one offline candidate for this exact private firmware and owner data."""
import hashlib
import os
from pathlib import Path
import struct
import subprocess as sp
import sys

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'.local/board'
PRIVATE=ROOT/'private'
TOOLS=ROOT/'.local/cross/bin'
FLASH='ec41cb3b5dbc9ea3207175c6ac1db67e319b3198860119e01d4cf3ffb838ca91'
MAIN='b192306bdd18023416aa9bccd27e01a426cf197e679f80bfe1df18b830118b04'
WAD='420af16f155d123c318f4a352d341b3fdce6acd8a65219bc7974b8b0bc5fe94e'
HANDOFF=0x60ea8+0x9c
APP_START=0x191000
WAD_START=0x200000
SITES={
    'heap':(0x4005629c,'e4820000'),
    'text_lo':(0x400772ec,'e4600000'),
    'text_hi':(0x400772f4,'e46000020125ff7c'),
    'direct':(0x40086888,'dfbfff86'),
    'open':(0x400868b8,'dfbfff7a')
}

def checked(name,expected):
    data=(PRIVATE/name).read_bytes()
    if hashlib.sha256(data).hexdigest()!=expected:
        raise ValueError(f'{name} mismatch')
    return data

def tool(name,*args):
    return sp.check_output([str(TOOLS/('ubicom32-elf-'+name)),*args],cwd=OUT)

def copycheck(data):
    h=0
    for v, in struct.iter_unpack('>I',data):
        h=(((h<<5)|(h>>27))^v)&0xffffffff
    return h

def symbols():
    return {f[2]:int(f[0],16) for line in tool('nm','board.elf').decode().splitlines()
            if len(f:=line.split())==3}

def compressed(data):
    # Reuse the independently tested LZ4 blocks only after full decompression.
    import ctypes as c
    src=(PRIVATE/'emulated-payload.bin').read_bytes()
    if len(src)!=0x260000: raise ValueError('bad simulator container')
    lib=c.CDLL('liblz4.so.1')
    start=at=0x70000
    for i in range(0,len(data),65536):
        n=struct.unpack_from('>I',src,at)[0]
        if n>66000 or not n or at+4+n>0x250000: raise ValueError('bad LZ4 extent')
        at+=4
        dst=c.create_string_buffer(65536)
        page=data[i:i+65536]
        if lib.LZ4_decompress_safe(src[at:at+n],dst,n,len(dst))!=len(page) or dst.raw[:len(page)]!=page:
            raise ValueError('bad LZ4 page')
        at+=n
    return src[start:at]+b'\xff'*(-at%4)

def build():
    os.umask(0o077)
    stock=checked('original.bin',FLASH)
    main=checked('main.bin',MAIN)
    packed=compressed(checked('e1m1.wad',WAD))
    app=(OUT/'board.bin').read_bytes()
    syms=symbols()
    if (len(stock)!=0x400000 or stock[HANDOFF:HANDOFF+8]!=bytes.fromhex('0124fcc0f0a00080')
            or stock[0x190000:]!=b'\xff'*0x270000 or not 0<len(app)<=0x6f000
            or len(app)+0x40980000!=syms['__image_end'] or len(packed)>0x1e0000
            or syms['_end']>0x40a60000 or syms['et_lookup']!=0x40980000):
        raise ValueError('image layout')
    flags=['-march=ubicom32v3','-ffreestanding','-fno-builtin','-Os','-I.','-c']
    tool('gcc',*flags,'../../board/definition.S','-o','definition.o')
    tool('ld','-T','../../board/definition.ld','--defsym=last_block='+hex(syms['__text_limit']-128),
         'definition.o','-o','definition.elf')
    def part(name):
        tool('objcopy','-O','binary','-j','.'+name,'definition.elf',name+'.part')
        return (OUT/(name+'.part')).read_bytes()
    edits=[]
    for name,(addr,before) in SITES.items():
        offset=addr-0x40000000
        expected=bytes.fromhex(before)
        after=part(name)
        if main[offset:offset+len(expected)]!=expected or len(after)!=len(expected):
            raise ValueError('site '+name)
        for i in range(0,len(expected),4):
            edits.append('{0x%08xu,0x%su,0x%su},'%(addr+i,expected[i:i+4].hex(),after[i:i+4].hex()))
    layout='static const struct edit changes[]={\n'+'\n'.join(edits)+'\n};\n'
    for name,blob in [('APP',app),('WAD',packed)]:
        layout+=f'#define {name}_SIZE {len(blob)}u\n#define {name}_HASH 0x{copycheck(blob):08x}u\n'
    (OUT/'layout.h').write_text(layout)
    tool('gcc',*flags,'../../board/bootstrap.c','-o','prepare.o')
    tool('gcc',*flags,'../../board/bootstrap.S','-o','bootstrap.o')
    tool('ld','-T','../../board/bootstrap.ld','bootstrap.o','prepare.o','-o','bootstrap.elf')
    tool('objcopy','-O','binary','bootstrap.elf','bootstrap.bin')
    boot=(OUT/'bootstrap.bin').read_bytes()
    handoff=part('handoff')
    if not 0<len(boot)<=4096 or len(handoff)!=4:
        raise ValueError('entry size')
    image=bytearray(stock)
    for offset,data in [(HANDOFF,handoff),(0x190000,boot),(APP_START,app),(WAD_START,packed)]:
        image[offset:offset+len(data)]=data
    if (image[:HANDOFF]!=stock[:HANDOFF] or image[HANDOFF+4:0x190000]!=stock[HANDOFF+4:0x190000]
            or len(image)!=len(stock) or image[0x3e0000:]!=stock[0x3e0000:]):
        raise ValueError('unexpected changes')
    target=PRIVATE/'board-candidate.bin'
    tmp=target.with_suffix('.partial')
    with tmp.open('xb') as f:
        f.write(image)
        f.flush()
        os.fsync(f.fileno())
    tmp.replace(target)
    print('bootstrap',len(boot),'engine+UI',len(app),'LZ4 padded',len(packed),'last',hex(WAD_START+len(packed)))
    print('candidate',hashlib.sha256(image).hexdigest())
    return bytes(image)

if __name__=='__main__': build()
