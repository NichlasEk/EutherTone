"""A private point-to-point protocol fixture for lan-sim. Uses only child
process pipes and RFC 5737 documentation addresses. Never opens a socket."""
from contextlib import contextmanager
from ipaddress import IPv4Address
from unittest.mock import patch
import struct
import subprocess
import sys

HOST=bytes((192,0,2,1))
LEASE=bytes((192,0,2,43))
MAC=b'\x02ETQ\x00\x0c'
PEER=b'\x02TEST\x01'
ALL=b'\xff'*4
GROUP=bytes((224,0,0,251))
NAME=b'\x0aeuthertone\x05local\0'

def w(x):
    return struct.pack('!I',x)
def half(x):
    return struct.pack('!H',x)
def u16(b):
    return int.from_bytes(b[:2],'big')
def u32(b):
    return int.from_bytes(b[:4],'big')
def checksum(b):
    if len(b)%2: b+=b'\0'
    s=sum(x[0] for x in struct.iter_unpack('!H',b))
    while s>>16: s=(s&65535)+(s>>16)
    return 65535-s

def ipv4(body,proto,dst=None):
    if dst is None: dst=LEASE
    h=struct.pack('!BBHHHBBH4s4s',0x45,0,20+len(body),3,0,255,proto,0,HOST,dst)
    target=MAC if dst==LEASE else (b'\xff'*6 if dst==ALL else b'\x01\x00\x5e\0\0\xfb')
    return target+PEER+b'\x08\x00'+h[:10]+half(checksum(h))+h[12:]+body
def udp(data,src,dst,ip):
    b=struct.pack('!HHHH',src,dst,8+len(data),0)+data
    ck=checksum(HOST+ip+half(17)+half(len(b))+b)
    return ipv4(b[:6]+half(ck or 65535)+data,17,ip)
def arp(op,dst,who):
    return dst+PEER+bytes.fromhex('0806000108000604')+half(op)+PEER+HOST+who+LEASE
def parse(b):
    assert b[6:12]==MAC and len(b)>=60
    if b[12:14]==b'\x08\x06': return 'arp',b[14:42]
    assert b[12:14]==b'\x08\x00'
    ip=b[14:]
    h=(ip[0]&15)*4
    assert checksum(ip[:h])==0 and u16(ip[2:])<=len(ip)
    data=ip[h:u16(ip[2:])]
    proto=ip[9]
    if proto==2: return 'igmp',data
    if proto==1: return 'icmp',data
    assert proto in (6,17)
    assert checksum(ip[12:20]+half(proto)+half(len(data))+data)==0
    if proto==6:
        assert ip[12:20]==LEASE+HOST
        return 'tcp',data
    assert (u16(data),u16(data[2:])) in ((68,67),(5353,5353))
    if u16(data)==5353:
        assert ip[12:16]==LEASE and ip[8]==255
        return 'mdns',data[8:]
    return 'dhcp',data[8:]

def options(d):
    assert d[0:3]==b'\x01\x01\x06' and d[28:34]==MAC and d[236:240]==bytes.fromhex('63825363')
    p,o=240,{}
    while d[p]!=255:
        if not d[p]:
            p+=1
            continue
        n=d[p+1]
        o[d[p]]=d[p+2:p+2+n]
        p+=2+n
    if o[53] in (b'\1',b'\3'): assert o[12]==b'euthertone'
    return o

def lease_reply(req,typ,unicast=False,duration=3600):
    data=bytearray(240)
    data[:3]=b'\x02\x01\x06'
    data[4:8]=req[4:8]
    data[16:24]=LEASE+HOST
    data[28:34]=MAC
    data[236:]=req[236:240]
    for id,val in [(53,bytes([typ])),(54,HOST),(51,w(duration)),(1,bytes([255,255,255,0])),(3,HOST),(28,HOST[:3]+b'\xff')]:
        data+=bytes([id,len(val)])+val
    return udp((bytes(data)+b'\xff').ljust(300,b'\0'),67,68,LEASE if unicast else ALL)

class Box:
    def __init__(self,plugged=True,reset=False):
        args=['.local/model/lan-sim','--pipe']
        if not plugged: args.append('--unplugged')
        if reset:
            assert plugged
            args.append('--reset')
        self.p=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        assert self.p.stdout.readline().strip()==b'Registering 97 regs'
        self.speed=100 if plugged else 0
        self.first=self.result()
    def result(self):
        def read(n):
            data=self.p.stdout.read(n)
            if len(data)!=n: raise RuntimeError('SID stopped')
            return data
        n=u32(read(4))
        assert n<=1
        data=parse(read(u32(read(4)))) if n else (None,None)
        self.mode,self.active,self.drops,self.short,self.rx,self.tx,self.steps=struct.unpack('!7I',read(28))
        assert self.short==0 and self.drops==0,(self.drops,self.short,self.rx,self.tx)
        return data
    def run(self,frame=b'',ms=0,steps=80000):
        self.p.stdin.write(w(len(frame))+frame+w(self.speed)+w(ms)+w(steps))
        self.p.stdin.flush()
        return self.result()
    def stop(self):
        if self.p.poll() is None:
            self.p.stdin.write(w(0xffffffff))
            self.p.stdin.flush()
            self.p.wait(timeout=10)
        assert self.p.returncode==0
    def await_kind(self,kind,request=b'',rounds=30,budget=80000,ms=0):
        for i in range(rounds):
            k,d=self.run(request if not i else b'',ms=ms if i else 0,steps=budget)
            if k==kind: return d
            if k=='arp' and u16(d[6:])==1 and d[24:]==HOST:
                k,d=self.run(arp(2,MAC,MAC),steps=budget)
                if k==kind: return d
        raise AssertionError((kind,self.active,self.rx,self.tx,self.steps))
    def dhcp(self,first=None,unicast=False,duration=3600):
        k,d=first or self.first
        assert k=='dhcp' and options(d)[53]==b'\1'
        print('DHCP DISCOVER, host euthertone',flush=True)
        req=self.await_kind('dhcp',lease_reply(d,2,unicast,duration))
        opts=options(req)
        assert opts[53]==b'\x03' and opts[50]==LEASE and opts[54]==HOST
        print('DHCP OFFER → REQUEST OK',flush=True)
        k,d=self.run(lease_reply(req,5,unicast,duration),steps=150000)
        probes=announces=0
        for i in range(140):
            if k=='arp':
                assert d[8:14]==MAC
                if d[14:18]==bytes(4) and d[24:]==LEASE: probes+=1
                if d[14:18]==LEASE and d[24:]==LEASE:
                    announces+=1
                    if announces==2: break
            k,d=self.run(ms=105,steps=10000)
        assert probes==3 and announces==2 and k=='arp' and d[14:18]==LEASE,(probes,k,self.rx,self.tx)
        print(f'DHCP ACK → {probes} address probes → announcement for {IPv4Address(LEASE)}',flush=True)
        answer=self.await_kind('arp',arp(1,b'\xff'*6,bytes(6)))
        if u16(answer[6:])==1:
            answer=self.await_kind('arp')
        assert u16(answer[6:])==2 and answer[8:]==MAC+LEASE+PEER+HOST
        print('ARP OK',flush=True)
    def mdns(self):
        announcements=0
        for i in range(84):
            k,d=self.run(ms=125,steps=35000)
            if k=='mdns' and (d[2]&128) and NAME in d and LEASE in d:
                announcements+=1
        query=struct.pack('!6H',0,0,1,0,0,0)+NAME+half(1)+half(1)
        a=self.await_kind('mdns',udp(query,5353,5353,GROUP),ms=100)
        assert announcements and (a[2]&128) and NAME in a and LEASE in a,(announcements,a)
        print(f'mDNS euthertone.local OK, {announcements} announcements and query response',flush=True)

@contextmanager
def board(plugged=True,reset=False):
    b=Box(plugged,reset)
    try: yield b
    finally: b.stop()

class Client:
    """One HTTP client over the in-process cable. Only one request at a time."""
    def __init__(self,b,port=44551):
        self.b=b
        self.port=port
        self.seq=30100
        self.ack=0
        self.packets=0
        self.synack=self.incoming(self.packet(2))
        assert self.synack[13]==18 and u32(self.synack[8:])==self.seq
        self.ack=u32(self.synack[4:])+1
    def packet(self,flags,data=b''):
        opts=bytes.fromhex('020405b4') if flags&2 else b''
        h=struct.pack('!HHIIBBHHH',self.port,80,self.seq,self.ack,80+4*len(opts),flags,45000,0,0)
        ck=checksum(HOST+LEASE+half(6)+half(len(h+opts+data))+h+opts+data)
        self.seq+=len(data)+bool(flags&3)
        return ipv4(h[:16]+half(ck)+b'\0\0'+opts+data,6)
    def incoming(self,frame):
        data=self.b.await_kind('tcp',frame,rounds=85,budget=2_000_000)
        assert u16(data)==80 and u16(data[2:])==self.port and not data[13]&4
        self.packets+=1
        return data
    def request(self,path,method='GET',split=False):
        request=f'{method} {path} HTTP/1.1\r\nHost: euthertone.local\r\nConnection: keep-alive\r\n\r\n'.encode()
        if split:
            k,d=self.b.run(self.packet(24,request[:14]))
            assert k in (None,'tcp')
            request=request[14:]
        frame=self.packet(24,request)
        data=bytearray()
        for _ in range(128):
            tcp=self.incoming(frame)
            chunk=tcp[(tcp[12]>>4)*4:]
            assert u32(tcp[4:])==self.ack,(len(data),self.ack,u32(tcp[4:]))
            if not chunk:
                frame=b''
                continue
            self.ack+=len(chunk)
            frame=self.packet(16)
            data+=chunk
            if b'\r\n\r\n' not in data: continue
            head,body=bytes(data).split(b'\r\n\r\n',1)
            lines=head.decode().split('\r\n')
            headers=dict(x.split(': ',1) for x in lines[1:])
            size=0 if method=='HEAD' else int(headers['Content-Length'])
            if len(body)<size: continue
            assert len(body)==size
            kind,other=self.b.run(frame,steps=40000)
            assert kind!='tcp' or not other[20:]
            return int(lines[0].split()[1]),headers,body
        raise AssertionError('missing response')
    def smoke(self):
        code,h,body=self.request('/tone.txt',split=True)
        assert code==200 and b'IP5100U' in body and b'Apothic TECH and Astra' in body
        code,h,body=self.request('/tone.txt','HEAD')
        assert code==200 and not body
        code,h,body=self.request('/Basic/Network.shtml')
        assert code==404
        code,h,body=self.request('/')
        assert code==200 and b'data-target="board"' in body and 'Växeltoast'.encode() in body
        assert h['Content-Type']=='text/html; charset=utf-8'
        print(f'HTTP on port 80 OK, root {len(body)} bytes, split request, HEAD, signature, 404',flush=True)
    def frame(self):
        path='/et000000018000001d.gif'
        code,h,body=self.request(path)
        fields=struct.unpack('!10I',body[:40])
        assert code==200 and fields[:3]==(0x45543031,1,65537) and fields[8:]==(0x800000,0)
        assert len(body)>=65064 and len(set(body[1064:65064]))>32
        assert self.request(path)[2]==body
        print(f'HTTP E1M1 frame {len(body)} bytes, {self.packets} TCP segments, duplicate identical',flush=True)

def reconnect():
    with board(plugged=False) as b:
        assert b.first==(None,None)
        for i in range(4):
            assert b.run(ms=530)==(None,None) and not b.active
        for speed in [100,10,100]:
            b.speed=speed
            first=('dhcp',b.await_kind('dhcp',ms=530,budget=150000))
            b.dhcp(first,unicast=True)
            b.mdns()
            assert b.active==(3 if speed==100 else 5)
            c=Client(b,44500+speed)
            c.smoke()
            b.speed=0
            for i in range(4):
                b.run(ms=550)
                if not b.active: break
            assert not b.active
            print(f'Unplug after {speed} Mbit/s OK',flush=True)

def renewal():
    with board() as b:
        assert b.first[0]=='dhcp' and options(b.first[1])[53]==b'\x01'
        # Simulate the home router missing the first DHCPDISCOVER.
        again=b.await_kind('dhcp',ms=510)
        assert options(again)[53]==b'\x01'
        print('Router late, second DHCP DISCOVER OK',flush=True)
        b.dhcp(('dhcp',again),duration=120)
        b.mdns()
        renew=b.await_kind('dhcp',rounds=120,budget=40000,ms=1000)
        assert options(renew)[53]==b'\x03' and renew[12:16]==LEASE
        b.run(lease_reply(renew,5,True),steps=120000)
        print('Unicast lease renewal OK',flush=True)
        Client(b).smoke()

def move_network():
    # Keep one CPU instance running. First offer an occupied IP and let
    # the waiting client try again. Then move the cable to a different
    # virtual router, including a different peer MAC and IPv4 subnet.
    with board() as b:
        k,discover=b.first
        assert k=='dhcp' and options(discover)[53]==b'\1'
        busy=bytes((192,0,2,42))
        with patch.object(sys.modules[__name__],'LEASE',busy):
            req=b.await_kind('dhcp',lease_reply(discover,2))
            assert options(req)[50]==busy and options(req)[53]==b'\3'
            probe=b.await_kind('arp',lease_reply(req,5),ms=105)
            assert probe[14:18]==bytes(4) and probe[24:]==busy
            # A second machine answers the client's first ARP probe.
            with patch.multiple(sys.modules[__name__],HOST=busy,PEER=b'\x02BUSY\x01',LEASE=bytes(4)):
                reply=arp(2,MAC,MAC)
            decline=options(b.await_kind('dhcp',reply))
            assert decline[53]==b'\4' and decline[50]==busy
            print('Address in use → DHCP DECLINE OK',flush=True)
        retry=b.await_kind('dhcp',ms=510,rounds=60)
        b.dhcp(('dhcp',retry))
        b.mdns()
        Client(b).smoke()
        b.speed=0
        for i in range(8):
            b.run(ms=530)
            if not b.active: break
        assert not b.active
        with patch.multiple(sys.modules[__name__],HOST=bytes((198,51,100,1)),
                             LEASE=bytes((198,51,100,101)),PEER=b'\x02TEST\x02'):
            b.speed=100
            fresh=b.await_kind('dhcp',ms=530,budget=150000)
            assert fresh[12:16]==bytes(4) and 50 not in options(fresh)
            b.dhcp(('dhcp',fresh),unicast=True)
            b.mdns()
            Client(b).smoke()
            print('New subnet, same CPU boot OK',flush=True)

if __name__=='__main__':
    if '--move' in sys.argv:
        move_network()
        sys.exit()
    if '--renew' in sys.argv:
        renewal()
        sys.exit()
    if '--cable' in sys.argv:
        reconnect()
        sys.exit()
    with board(reset='--reset' in sys.argv) as b:
        b.dhcp()
        b.mdns()
        c=Client(b)
        c.smoke()
        if '--frame' in sys.argv: c.frame()
