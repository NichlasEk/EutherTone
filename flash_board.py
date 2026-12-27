"""Install/restore a verified lab image. No device I/O without --confirmed."""
import argparse
import hashlib
import os
import time
from pathlib import Path
from page_spi import Programmer, open_port, PAGE, SECTOR, SIZE
from board.image import FLASH, HANDOFF

PRIVATE=Path('private')
CANDIDATE='4e848c029e08e45bc7b3b7fd5dd226aaa7515124738275a902c021fe8ef16cf3'
LAN_CANDIDATE='7a60b754a2b24ba7829a05c22f753dba499babc84b2a729380b89933e93380f9'
SECOND=Path('/run/media/nichlas/Kingston1TB/EutherTone-backup-20261227/NPA201E-0C-M25P32.bin')
EMPTY=b'\xff'*SECTOR
PAGES=range(0,SECTOR,PAGE)
GATE=6
PAYLOAD=tuple(range(25,59))
LAN_GATE=25
LAN_PAYLOAD=(59,60)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sector(data,i):
    return data[i*SECTOR:(i+1)*SECTOR]


def archive(target):
    record=PRIVATE/f'candidate-{digest(target)}.bin'
    if not record.exists():
        save(record,target)
    if record.read_bytes()!=target:
        raise ValueError('conflicting archived image')


def save(path,data):
    if len(data)!=SIZE:
        raise ValueError('image length')
    with path.open('xb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
        os.fchmod(f.fileno(),0o400)
    if path.read_bytes()!=data:
        raise IOError('backup readback error')


def images():
    stock=(PRIVATE/'original.bin').read_bytes()
    if len(stock)!=SIZE or digest(stock)!=FLASH:
        raise ValueError('backup mismatch')
    for name in ('read1.bin','read2.bin'):
        if (PRIVATE/name).read_bytes()!=stock:
            raise ValueError('independent reads differ')
    if SECOND.exists() and SECOND.read_bytes()!=stock:
        raise ValueError('independent backup differs')
    path=PRIVATE/f'candidate-{CANDIDATE}.bin'
    image=(path if path.exists() else PRIVATE/'board-candidate.bin').read_bytes()
    if (len(image)!=SIZE or digest(image)!=CANDIDATE or image[:HANDOFF]!=stock[:HANDOFF]
            or image[HANDOFF+4:25*SECTOR]!=stock[HANDOFF+4:25*SECTOR]
            or image[59*SECTOR:]!=stock[59*SECTOR:]
            or any(sector(stock,i)!=EMPTY for i in PAYLOAD)):
        raise ValueError('unrecognized build or layout')
    return stock,image


def lan_images():
    _,legacy=images()
    path=PRIVATE/f'candidate-{LAN_CANDIDATE}.bin'
    image=(path if path.exists() else PRIVATE/'lan-candidate.bin').read_bytes()
    if (len(image)!=SIZE or digest(image)!=LAN_CANDIDATE
            or image[:0x190000]!=legacy[:0x190000]
            or image[0x191000:0x3b0000]!=legacy[0x191000:0x3b0000]
            or image[0x3d0000:]!=legacy[0x3d0000:]
            or any(sector(legacy,i)!=EMPTY for i in LAN_PAYLOAD)):
        raise ValueError('unknown standalone image or layout')
    return legacy,image


def check_state(now,stock,image,allow_partial,*,gate=GATE,payload=PAYLOAD):
    if len(now)!=SIZE:
        raise ValueError('incomplete read')
    for i in range(64):
        old=sector(now,i)
        if old in (sector(stock,i),sector(image,i)):
            continue
        if not allow_partial or i not in (gate,*payload):
            raise ValueError(f'unexpected content in sector {i}')
        # Only permit pages matching the known originals, candidates, or FF.
        for j in PAGES:
            pos=i*SECTOR+j
            page=now[pos:pos+PAGE]
            if page not in (stock[pos:pos+PAGE],image[pos:pos+PAGE],EMPTY[:PAGE]):
                raise ValueError(f'unknown page at {pos:#x}')


def read_all(r):
    r.ready()
    data=bytearray()
    for i in range(64):
        data+=r.sector(i)
        if (i+1)%16==0:
            print('read',i+1,'/ 64',flush=True)
    for pos in (0,HANDOFF,0x191000,0x200000,SIZE-16):
        if r.sample(pos,16)!=data[pos:pos+16]:
            raise IOError(f'independent read differs at {pos:#x}')
    print('full read',digest(data),flush=True)
    return bytes(data)


def program(r,i,old,new,*,gate=GATE,payload=PAYLOAD):
    if ((gate,payload) not in ((GATE,PAYLOAD),(LAN_GATE,LAN_PAYLOAD))
            or i not in (gate,*payload) or len(old)!=SECTOR or len(new)!=SECTOR):
        raise ValueError('invalid sector')
    if old==new:
        return
    r.ready()
    if r.sector(i)!=old:
        raise IOError('changed since initial read')
    if any(v!=255 and old[j:j+PAGE]!=new[j:j+PAGE]
           for j in PAGES for v in old[j:j+PAGE]):
        print(f'erase sector {i:02d}',flush=True)
        r.erase_sector(i)
        old=EMPTY
    # Program the entry page only after every other page has been verified.
    order=([*PAGES][1:]+[0]) if i==gate else list(PAGES)
    total=0
    for j in order:
        page=new[j:j+PAGE]
        if old[j:j+PAGE]==page:
            continue
        if old[j:j+PAGE]!=EMPTY[:PAGE]:
            raise ValueError('expected empty page')
        pos=i*SECTOR+j
        if j==0 and i==gate:
            if r.sector(i)[PAGE:]!=new[PAGE:]:
                raise IOError('handoff sector not ready')
        try:
            r.page(pos,page)
        except Exception as e:
            raise IOError(f'page failed at {pos:#x}') from e
        total+=1
        if total==1:
            block=r.block(pos>>12)
            if block[(pos&4095):(pos&4095)+PAGE]!=page:
                raise IOError(f'first page readback differs at {pos:#x}')
    if r.status()!=0 or r.sector(i)!=new:
        raise IOError(f'sector {i} readback failed')
    print(f'sector {i:02d} verified, {total} pages',flush=True)


def apply(r,now,stock,image,action,*,lan=False):
    gate,payload=(LAN_GATE,LAN_PAYLOAD) if lan else (GATE,PAYLOAD)
    layout=dict(gate=gate,payload=payload)
    if action not in ('install','resume','restore'):
        raise ValueError('unknown action')
    check_state(now,stock,image,action in ('resume','restore'),**layout)
    if action=='install' and now!=stock:
        raise ValueError('unexpected starting image, use resume only for a known interrupted run')
    target=stock if action=='restore' else image
    if action=='restore':
        program(r,gate,sector(now,gate),sector(stock,gate),**layout)
    for i in payload:
        program(r,i,sector(now,i),sector(target,i),**layout)
    if action!='restore':
        print('verifying complete payload before activating',flush=True)
        expected=target[:gate*SECTOR]+sector(now,gate)+target[(gate+1)*SECTOR:]
        if read_all(r)!=expected:
            raise IOError('pre-activation readback mismatch')
        program(r,gate,sector(now,gate),sector(target,gate),**layout)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=['plan','install','resume','restore','verify'])
    parser.add_argument('--confirmed',choices=['straight-top'])
    parser.add_argument('--lan',action='store_true',
                        help='transition between v1 and standalone DHCP. restore returns to v1')
    parser.add_argument('--sha256')
    args=parser.parse_args()
    stock,image=lan_images() if args.lan else images()
    target=stock if args.action=='restore' else image
    print('source',digest(image if args.action=='restore' else stock),
          'target',digest(target),'activation sector', LAN_GATE if args.lan else GATE,
          'payload sectors',LAN_PAYLOAD if args.lan else PAYLOAD,flush=True)
    if args.action=='plan':
        return
    if args.confirmed!='straight-top' or args.sha256!=digest(target):
        parser.error('confirm placement and full target SHA-256')
    os.umask(0o077)
    archive(image)
    start=time.monotonic()
    with open_port() as port:
        r=Programmer(port)
        if args.action!='verify':
            with r.powered():
                now=read_all(r)
                apply(r,now,stock,image,args.action,lan=args.lan)
        # Re-enable power for a full independent check of the final chip.
        time.sleep(.25)
        with r.powered():
            verify=read_all(r)
    p=PRIVATE/f'readback-{time.time_ns()}.bin'
    save(p,verify)
    if verify!=target:
        raise IOError(f'COMPARISON FAILED, retained {p}')
    print(f'PASS {p} {digest(verify)} in {time.monotonic()-start:.1f} s',flush=True)


if __name__=='__main__':
    main()
