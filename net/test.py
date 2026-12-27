"""Loopback test only. Test pixels in lieu of game assets."""
import ctypes as c
import socket
import struct
import random

api = c.CDLL('.local/tone.so')
api.tone_strip.argtypes=[c.c_void_p,c.c_char_p,c.c_uint,c.c_uint]
api.tone_input.argtypes=[c.c_char_p,c.c_uint,c.POINTER(c.c_uint)]
pkt = c.create_string_buffer(1290)
pixels = random.Random(51).randbytes(64000)
assert not api.tone_strip(pkt,pixels,1,50)
with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as board, socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as view:
    for s in (board,view):
        s.bind(('127.0.0.1',0))
        s.settimeout(1)
    parts={}
    for i in reversed(range(50)):
        assert api.tone_strip(pkt,pixels,0x10203040,i)==1290
        board.sendto(pkt.raw,view.getsockname())
        buf,src=view.recvfrom(1500)
        sig,frame,row,total=struct.unpack('!4sIBB',buf[:10])
        assert (sig,frame,total)==(b'ETV\1',0x10203040,50)
        parts[row]=buf[10:]
    assert b''.join(parts[i] for i in range(50))==pixels
    last=c.c_uint(0xfffffffe)
    for seq,expected in [(0xffffffff,257),(0,257),(0,-1),(0xffffffff,-1),(1,257)]:
        view.sendto(struct.pack('!4sIH',b'ETI\1',seq,257),src)
        buf=board.recv(1500)
        assert api.tone_input(buf,len(buf),c.byref(last))==expected
    assert api.tone_input(buf,9,c.byref(last))==-1
print('UDP loopback OK: 50/50 strips, 64000 bytes, input round trip + sequence wrap')
