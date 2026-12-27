"""Validate the NPA201E resource tree. No generic extraction or path writes."""
from collections import Counter
import hashlib
import os
from pathlib import Path
import struct

START=0x16de00
DATA=0x175380
END=0xffffffff
EXPECTED='b192306bdd18023416aa9bccd27e01a426cf197e679f80bfe1df18b830118b04'


def catalog(blob):
    count=struct.unpack_from('>I',blob,START-4)[0]
    if START+count*160!=DATA:
        raise ValueError('table size')
    entries=[]
    cursor=DATA
    for i in range(count):
        at=START+i*160
        kind,parent,prev,child,stamp,offset,size,span=struct.unpack_from('>8I',blob,at)
        name=blob[at+32:at+160].split(b'\0')[0].decode('ascii')
        if kind not in (0,1) or '/' in name or (i and not name):
            raise ValueError(f'bad entry {i}')
        if kind:
            if size or span or offset:
                raise ValueError(f'directory extent {i}')
        else:
            if child!=END or DATA+offset!=cursor or span!=(size+31)&~31:
                raise ValueError(f'file extent {i}')
            cursor+=span
        entries.append((kind,parent,prev,child,name,DATA+offset,size))
    if cursor!=len(blob) or entries[0][:3]!=(1,END,END):
        raise ValueError('root or image length')
    seen={0}
    files={}

    def visit(directory,prefix):
        i=entries[directory][3]
        while i!=END:
            if i>=count or i in seen or entries[i][1]!=directory:
                raise ValueError('inconsistent tree')
            seen.add(i)
            kind,parent,prev,child,name,at,size=entries[i]
            path=prefix+'/'+name
            if kind:
                visit(i,path)
            elif path in files:
                raise ValueError('duplicate file')
            else:
                files[path]=(at,size)
            i=prev

    visit(0,'')
    if len(seen)!=count:
        raise ValueError('unreachable records')
    return files


def preview(blob,html):
    if hashlib.sha256(blob).hexdigest()!=EXPECTED:
        raise ValueError('unknown firmware build')
    files=catalog(blob)
    at,size=files['/test.shtml']
    if (at,size)!=(0x1b08e0,2817):
        raise ValueError('unexpected test page')
    time_tag=b"&lt;!--#exec cgi='/get_uptime.cgi' -->"
    if time_tag not in blob:
        raise ValueError('missing uptime reference')
    marker=b"window.source||'LOKALT PROV'"
    if html.count(marker)!=1:
        raise ValueError('missing display marker')
    page=html.replace(marker,b"""'IPOS  /  '+(/^\\d+$/.test(u)?u+' S':'DRIFTTID OKAND')""")
    page=page.replace(b'<script>',b'<script>\nlet u="'+time_tag+b'"\n')
    if len(page)>size:
        raise ValueError('page too large')
    new=blob[:at]+page.ljust(size,b' ')+blob[at+size:]
    if catalog(new)!=files or len(new)!=len(blob):
        raise ValueError('tree changed')
    changed=[name for name,(pos,n) in files.items() if new[pos:pos+n]!=blob[pos:pos+n]]
    if changed!=['/test.shtml']:
        raise ValueError('unexpected changes')
    print(len(files),'files, 9 directories, 1 changed, page',len(page),'of',size,'bytes')
    print(Counter(Path(k).suffix.lower() for k in files))
    return new


if __name__=='__main__':
    os.umask(0o077)
    data=preview(Path('private/main.bin').read_bytes(),Path('web/index.html').read_bytes())
    p=Path('private/main-web-preview.bin')
    if not p.exists():
        with p.open('xb') as f:
            f.write(data)
    if p.read_bytes()!=data:
        raise ValueError('existing preview differs')
    print('Uncompressed application only',hashlib.sha256(data).hexdigest())
