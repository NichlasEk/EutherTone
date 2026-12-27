"""Install only the pinned programmer application with an EMPTY ZIF."""
from pathlib import Path
import hashlib
import sys
from intelhex import IntelHex
from otl866.bootloader import driver, firmware

def validate(name, digest, markers):
    p = Path('private', name+'.hex')
    if hashlib.sha256(p.read_bytes()).hexdigest() != digest:
        raise ValueError(name)
    h = IntelHex(str(p))
    if (h.minaddr(), h.maxaddr(), h.padding) != (0x1800, 0x1fbff, 255):
        raise ValueError('application range')
    raw = h.tobinstr(start=0x1800, end=0x1fbff)
    app = firmware.Firmware(raw)
    if not app.valid or not all(m in raw for m in markers):
        raise ValueError('application identity')
    data = app.encrypt(firmware.KEY_A)
    if len(data) != 1936*80 or firmware.decrypt_image(data,firmware.KEY_A) != raw:
        raise ValueError('packet check')
    print(name, 'validated', flush=True)
    return data

od4 = b'NBIN TSOP40A OD4'
images = {
    'od4': validate('od4','c5a80ea1f6b4746b67ed733b8fbc928e1c2ccdbbacfc83864476f2a8ee50331b',[od4]),
    'combo': validate('combo','57801a67a0949ac5ff9d3a6c1af01f7ade51a3cf95b28d60542bc6ab4d39e7ca',[od4,b'SBIN M25P32 V1'])
}
if Path('private/page.hex').is_file():
    images['page']=validate('page','ba17ff3b46e2ac893a0b00d8101b7e8c22589e85e721d78164db8b100bb95dc8',
                            [od4,b'SBIN M25P32 V1',b'M25P32 PP256 V1',b'SCHK',b'SPP'])
if len(sys.argv) == 1:
    sys.exit()
if len(sys.argv) != 3 or sys.argv[1] != '--empty-zif':
    sys.exit('Expected --empty-zif page|combo|od4')
data = images[sys.argv[2]]
dev, = driver.list_devices()
if (dev.device.idVendor, dev.device.idProduct) != (0x04d8,0xe11c):
    raise RuntimeError('Expected TL866 bootloader')
d = driver.BootloaderDriver(dev)
try:
    r = d.report()
    if (r.model,r.status) != (d.MODEL_TL866A,d.STATUS_BOOTLOADER):
        raise RuntimeError('Expected TL866A bootloader')
    print('TL866A application only',flush=True)
    d.erase(firmware.ERASE_A)
    for i in range(1936):
        d.write(0x1800+64*i,80,data[80*i:80*(i+1)])
        if (i+1)%256 == 0 or i == 1935:
            print(i+1, '/ 1936',flush=True)
    if d.report().status != d.STATUS_NORMAL:
        d.reset()
finally:
    d.device.close()
