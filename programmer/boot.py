"""Enter the programmer bootloader after operator confirms empty socket."""
import sys
import serial
from serial.tools.list_ports import comports
if sys.argv[1:] != ['--empty-zif']:
    sys.exit('Requires empty ZIF')
port, = [p.device for p in comports() if (p.vid,p.pid)==(0x1209,0x8661)]
with serial.Serial(port,115200,timeout=.5,write_timeout=1,exclusive=True) as f:
    for c, expected in [(b's',b'nVPP_EN:1 nVDD_EN:1'),(b'T',b'FFFFFFFFFF'),(b'NCAP',b'NBIN TSOP40A OD4')]:
        f.write(c+b'\n')
        if expected not in f.read_until(b'CMD> ',512):
            raise IOError('Expected idle OD4')
    f.write(b'b\n')
    f.flush()
