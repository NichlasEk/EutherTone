import binascii
import unittest
from read_flash import Reader, decode, PROMPT, HOLD, CS, WP, SI, CLK, SO, SIZE


class Simulation(Reader):
    def __init__(self):
        super().__init__(None)
        self.bits=[]
        self.prev=HOLD|CS
        self.response=iter(f'{0x202016:024b}')

    def drive(self, value):
        assert not value & WP and value & HOLD
        if not value & CS and value & CLK and not self.prev & CLK:
            self.bits.append(int(bool(value & SI)))
        self.prev=value

    def cmd(self, op):
        assert op=='Z'
        return f'{int(next(self.response))*SO:010X}'


class TestFlash(unittest.TestCase):
    def test_requests(self):
        for addr, request in [(None,b'\x9f'),(0,b'\x03\0\0\0'),(SIZE-3,b'\x03\x3f\xff\xfd')]:
            sim=Simulation()
            self.assertEqual(sim.sample(addr),bytes.fromhex('202016'))
            self.assertEqual(''.join(map(str,sim.bits)),''.join(f'{v:08b}' for v in request)+'0'*24)
            self.assertEqual(sim.prev,HOLD|CS)

    def test_limits(self):
        for addr in (-1,SIZE-2,SIZE):
            with self.assertRaises(ValueError):
                Simulation().sample(addr)
        for page in (-1,1024):
            with self.assertRaises(ValueError):
                Simulation().block(page)

    def test_binary(self):
        data=(PROMPT+b'\x00\xff\n')*512
        raw=b'SBIN F3FF\n\r\n'+data+bytes.fromhex('3ff000')+binascii.crc_hqx(data,65535).to_bytes(2,'big')+PROMPT
        self.assertEqual(decode(raw,1023,'F'),data)
        for i in [0,12,100,-10,-6,-1]:
            bad=bytearray(raw)
            bad[i]^=1
            with self.assertRaises(IOError):
                decode(bad,1023,'F')
        with self.assertRaises(IOError):
            decode(raw[:-1],1023,'F')

    def test_cleanup(self):
        seen=[]
        def cmd(c):
            seen.append(c)
            return {'s':'Result nVPP_EN:1 nVDD_EN:1','T':'FFFFFFFFFF',
                    'NCAP':'NBIN TSOP40A OD4','SCAP':'SBIN M25P32 V1'}.get(c,'')
        reader=Reader(None)
        reader.cmd=cmd
        with self.assertRaises(IOError):
            with reader.powered():
                self.fail('unexpected setup')
        self.assertEqual(seen[-7:],['t FFFFFFFFFF','e 0','E 0','d 0000000000','g 0000000000','s','T'])
        self.assertNotIn('E 1',seen)
