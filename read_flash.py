"""Read-only M25P32 on straight SO16, ZIF 1..8 and 33..40."""
import argparse
import binascii
import hashlib
import os
import time
from contextlib import contextmanager
from pathlib import Path
import serial
from serial.tools.list_ports import comports

ALL = (1 << 40) - 1
HOLD, VCC, CS, SO, WP, GND, SI, CLK = (1 << (n-1) for n in (1,2,7,8,33,34,39,40))
IDLE = HOLD | CS
OUT = IDLE | WP | SI | CLK
SIZE = 4194304
PROMPT = b'CMD> '


def decode(raw, index, mode):
    prefix = f'SBIN {mode}{index:03X}\n\r\n'.encode()
    if (len(raw) != len(prefix)+4106 or not raw.startswith(prefix)
            or not raw.endswith(PROMPT)):
        raise IOError(f'framing at {index:03X}')
    data = raw[len(prefix):-10]
    if raw[-10:-7] != (index << 12).to_bytes(3,'big'):
        raise IOError(f'address at {index:03X}')
    if binascii.crc_hqx(data,65535) != int.from_bytes(raw[-7:-5],'big'):
        raise IOError(f'CRC at {index:03X}')
    return data


class Reader:
    def __init__(self, port, passive=False):
        self.port = port
        self.mode = 'R' if passive else 'F'

    def cmd(self, line):
        req = line.encode()+b'\n'
        self.port.write(req)
        raw = self.port.read_until(PROMPT, 512)
        if not raw.startswith(req+b'\r\n') or not raw.endswith(PROMPT) or b'ERROR' in raw:
            raise IOError('bad reply to '+line)
        return raw[len(req)+2:-5].strip().decode()

    def check(self, line, expected):
        if not self.cmd(line).startswith(expected):
            raise IOError('failed '+line)

    def off(self):
        self.check('s','Result nVPP_EN:1 nVDD_EN:1')
        self.check('T','FFFFFFFFFF')

    def drive(self, value):
        if self.mode == 'R':
            self.cmd(f't {ALL ^ (OUT & ~value):010X}')
        else:
            self.cmd(f'z {value:010X}')

    @contextmanager
    def powered(self):
        self.off()
        self.check('NCAP','NBIN TSOP40A OD4')
        self.check('SCAP','SBIN M25P32 V1')
        try:
            for c in ('E 0','p 0000000000','m 1 0','v 0',f'g {GND:010X}',
                      f'd {VCC:010X}',f'z {IDLE if self.mode=="F" else 0:010X}','e 1'):
                self.cmd(c)
            direction = ALL ^ OUT
            if self.mode == 'R':
                direction |= IDLE
            self.cmd(f't {direction:010X}')
            self.check('T',f'{direction:010X}')
            self.check('s','Result nVPP_EN:1 nVDD_EN:0')
            time.sleep(.02)
            yield
        finally:
            failed = []
            for c in ('t FFFFFFFFFF','e 0','E 0','d 0000000000','g 0000000000'):
                try:
                    self.cmd(c)
                except Exception:
                    failed.append(c)
            self.off()
            print('VDD/VPP off, ZIF high impedance',flush=True)
            if failed:
                raise IOError('shutdown command failed '+str(failed))

    def block(self, index):
        if not 0 <= index < 1024:
            raise ValueError(index)
        req = f'SBIN {self.mode}{index:03X}\n'.encode()
        self.port.write(req)
        return decode(self.port.read(len(req)+4108), index, self.mode)

    def sample(self, address=None, length=3):
        if address is None:
            req = b'\x9f'
        elif 0 <= address <= SIZE-length:
            req = b'\x03'+address.to_bytes(3,'big')
        else:
            raise ValueError(address)
        self.drive(HOLD)
        try:
            for b in req:
                for n in range(7,-1,-1):
                    v = HOLD | (SI if b & (1<<n) else 0)
                    self.drive(v)
                    self.drive(v | CLK)
            result = bytearray()
            for _ in range(length):
                b = 0
                for _ in range(8):
                    self.drive(HOLD)
                    self.drive(HOLD | CLK)
                    b = (b << 1) | bool(int(self.cmd('Z'),16) & SO)
                result.append(b)
            return bytes(result)
        finally:
            self.drive(HOLD)
            self.drive(IDLE)

    def identify(self):
        for _ in range(2):
            ident = self.sample()
            print('JEDEC',ident.hex(' '),flush=True)
            if ident != bytes.fromhex('202016'):
                raise IOError('Unexpected JEDEC ID')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=['empty','id','read'])
    parser.add_argument('--passive',action='store_true')
    parser.add_argument('--output',type=Path)
    parser.add_argument('--confirmed',required=True,choices=['empty','straight-top'])
    args = parser.parse_args()
    if (args.action=='empty') != (args.confirmed=='empty'):
        parser.error('confirm physical setup')
    if args.action=='read':
        if not args.output or args.output.exists():
            parser.error('unique output required')
        partial = args.output.with_name(args.output.name+'.partial')
        if partial.exists():
            parser.error('partial exists')
    os.umask(0o077)
    dev, = [p.device for p in comports() if (p.vid,p.pid)==(0x1209,0x8661)]
    with serial.Serial(dev,115200,timeout=1.5,write_timeout=1,exclusive=True) as f:
        reader = Reader(f,args.passive)
        with reader.powered():
            if args.action=='empty':
                start=time.monotonic()
                for index in [0,1,15,16,291,511,512,1023]*4:
                    reader.block(index)
                print('32/32 CRC + address checks',round(time.monotonic()-start,3),'s')
                return
            reader.identify()
            if args.action=='id':
                return
            with partial.open('xb') as out:
                start=time.monotonic()
                for i in range(1024):
                    data=reader.block(i)
                    if i in (0,0x123,0x3ff):
                        offset = 4080 if i==1023 else 0
                        if reader.sample(i*4096+offset,16) != data[offset:offset+16]:
                            raise IOError(f'independent read at {i:03X}')
                    out.write(data)
                    if (i+1)%128==0:
                        print(i+1,'/ 1024',round(time.monotonic()-start,2),'s',flush=True)
                out.flush()
                os.fsync(out.fileno())
    data=partial.read_bytes()
    if len(data)!=SIZE or len(set(data))<4 or data[:SIZE//2]==data[SIZE//2:]:
        raise IOError('suspicious image')
    partial.chmod(0o400)
    os.link(partial,args.output)
    partial.unlink()
    print(hashlib.sha256(data).hexdigest(),args.output)


if __name__=='__main__':
    main()
