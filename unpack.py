"""Extract the two single-member ARJ archives to fixed private names."""
from pathlib import Path
import hashlib
import struct
import subprocess
import zlib
import os

def header(blob,start):
    if start<0 or start+4>len(blob):
        raise ValueError('truncated ARJ header')
    magic,size=struct.unpack_from('<HH',blob,start)
    if magic!=0xea60 or not 30<=size<=1024 or start+size+10>len(blob):
        raise ValueError('ARJ header')
    data=blob[start+4:start+4+size]
    crc,ext=struct.unpack_from('<IH',blob,start+4+size)
    if ext or zlib.crc32(data)!=crc:
        raise ValueError('ARJ header CRC or extension')
    return data,start+size+10


def arj_layout(blob,start):
    """Validate both headers and the extent. Payload CRC is checked on extraction."""
    main,pos=header(blob,start)
    member,data=header(blob,pos)
    size,expanded,crc=struct.unpack_from('<III',member,12)
    end=data+size+4
    if (main[6]!=2 or member[5:7]!=b'\1\0' or member[4]&1 or
            not size or not 0<expanded<=8*1024*1024 or blob[end-4:end]!=b'\x60\xea\0\0'):
        raise ValueError('unexpected member')
    return data,end,size,expanded,crc


def unpack(blob,start,name,root):
    data,end,size,expanded,crc=arj_layout(blob,start)
    archive=root/(name+'.arj')
    with archive.open('xb') as f:
        f.write(blob[start:end])
    result=subprocess.run(['7z','x','-so','-tArj',str(archive)],stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE,timeout=20,check=True)
    raw=result.stdout
    if len(raw)!=expanded or zlib.crc32(raw)!=crc:
        raise ValueError('member verification')
    with (root/(name+'.bin')).open('xb') as f:
        f.write(raw)
    print(f'{name} ARJ1 {start:#x}..{end:#x} data={data:#x} packed={size} raw={expanded} CRC32={crc:08x}',hashlib.sha256(raw).hexdigest())


if __name__=='__main__':
    os.umask(0o077)
    root=Path('private')
    blob=(root/'work.bin').read_bytes()
    if hashlib.sha256(blob).hexdigest()!='ec41cb3b5dbc9ea3207175c6ac1db67e319b3198860119e01d4cf3ffb838ca91':
        raise ValueError('expected verified NPA201E image')
    for start,name in [(0x526c,'fallback'),(0x63880,'main')]:
        unpack(blob,start,name,root)
