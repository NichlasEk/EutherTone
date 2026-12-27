"""Page protocol for the separate, explicitly enabled M25P32 programming path."""
import binascii
import os
import time
import sys
import serial
from read_flash import Reader, comports, PROMPT, SIZE, HOLD, IDLE, SI, CLK, SO

SECTOR = 65536
PAGE = 256
MINIMUM = 6 * SECTOR


def command(address, data, *, dry=True):
    if address % PAGE or not MINIMUM <= address < SIZE or len(data) != PAGE:
        raise ValueError('invalid page')
    body = address.to_bytes(3, 'big') + data
    crc = binascii.crc_hqx(bytes([0 if dry else 2]) + body, 65535)
    return (b'SCHK ' if dry else b'SPP ') + body.hex().upper().encode() + f'{crc:04X}\n'.encode()


def exchange(port, request, reply):
    if port.write(request) != len(request):
        raise IOError('short write')
    received = port.read_until(PROMPT, 660)
    expected = request + b'\r\n' + reply + b'\r\n' + PROMPT
    if received != expected:
        # Page data can contain private bytes. Report lengths only.
        at = next((i for i,(l,r) in enumerate(zip(received,expected)) if l!=r),len(received))
        raise IOError(f'page response mismatch at {at}, got {len(received)} of {len(expected)}')


class Programmer(Reader):
    def _transfer(self, request, receive=False):
        self.drive(HOLD)
        try:
            for v in request:
                for n in range(7,-1,-1):
                    bit = HOLD | (SI if v & (1<<n) else 0)
                    self.drive(bit)
                    self.drive(bit | CLK)
            result=0
            if receive:
                for _ in range(8):
                    self.drive(HOLD)
                    self.drive(HOLD | CLK)
                    result = (result<<1) | bool(int(self.cmd('Z'),16) & SO)
            return result
        finally:
            self.drive(HOLD)
            self.drive(IDLE)

    def status(self):
        return self._transfer(bytes([5]),True)

    def ready(self):
        self.check('SPCAP','M25P32 PP256 V1')
        self.identify()
        if self.status()!=0 or self.status()!=0:
            raise IOError('busy, protected or unexpected status')

    def sector(self, i):
        if not 0<=i<SIZE//SECTOR:
            raise ValueError('bad sector')
        return b''.join(self.block(i*16+j) for j in range(16))

    def page(self, addr, data):
        exchange(self.port,command(addr,data,dry=False),b'PAGE OK')

    def erase_sector(self, i):
        if not MINIMUM//SECTOR<=i<SIZE//SECTOR:
            raise ValueError('protected sector')
        self.ready()
        self._transfer(bytes([6]))
        if self.status()!=2:
            self._transfer(bytes([4]))
            raise IOError('missing write enable')
        self._transfer(bytes([0xd8,i,0,0]))
        deadline = time.monotonic()+8
        while self.status()&1:
            if time.monotonic()>deadline:
                raise TimeoutError('sector erase timed out')
        if self.status()!=0 or self.sector(i)!=b'\xff'*SECTOR:
            raise IOError('sector erase verification failed')


def open_port():
    dev, = [p.device for p in comports() if (p.vid,p.pid)==(0x1209,0x8661)]
    return serial.Serial(dev,115200,timeout=2,write_timeout=1,exclusive=True)


def dry_test(reader):
    reader.off()
    reader.check('NCAP','NBIN TSOP40A OD4')
    reader.check('SCAP','SBIN M25P32 V1')
    reader.check('SPCAP','M25P32 PP256 V1')
    start = time.monotonic()
    pattern = bytes(range(PAGE))
    for i in range(64):
        addr = MINIMUM if i==0 else SIZE-PAGE if i==1 else 0x190000 + PAGE*i
        exchange(reader.port,command(addr,pattern if i==0 else os.urandom(PAGE)),b'CHECK OK')
    print(f'64 CRC frames OK in {time.monotonic()-start:.3f}s',flush=True)
    valid = command(MINIMUM,pattern)
    invalid = valid[:-2] + (b'0' if valid[-2:]!=b'0\n' else b'1') + b'\n'
    for req in [invalid,valid[:-10]+b'\n',command(MINIMUM,pattern,dry=False)]:
        exchange(reader.port,req,b'ERROR page')
    reader.off()
    print('Bad CRC, short input and VDD-off page rejected. No power.')


if __name__ == '__main__':
    if sys.argv[1:] != ['--empty-zif']:
        raise SystemExit('Protocol test with empty ZIF only')
    with open_port() as port:
        dry_test(Reader(port))
