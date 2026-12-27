"""Simulate NOR behavior with synthetic bytes, no USB device required."""
import binascii
import contextlib
import io
import unittest
from unittest.mock import patch

import flash_board as flash
from page_spi import command,SECTOR,PAGE,SIZE,MINIMUM


class NOR:
    def __init__(self,data):
        self.data=bytearray(data)
        self.erases=[]
        self.pages=[]
    def sector(self,i): return flash.sector(self.data,i)
    def block(self,i): return self.data[i*4096:i*4096+4096]
    def ready(self): pass
    def status(self): return 0
    def sample(self,a,n): return self.data[a:a+n]
    def erase_sector(self,i):
        self.data[i*SECTOR:(i+1)*SECTOR]=flash.EMPTY
        self.erases.append(i)
    def page(self,addr,data):
        assert self.sample(addr,PAGE)==flash.EMPTY[:PAGE]
        assert addr%PAGE==0 and len(data)==PAGE
        self.data[addr:addr+PAGE]=data
        self.pages.append(addr)


class TestWrite(unittest.TestCase):
    def setUp(self):
        src=bytearray(b'\xff'*SIZE)
        src[MINIMUM:MINIMUM+SECTOR]=b'\x11'*SECTOR
        self.stock=bytes(src)
        src[flash.HANDOFF:flash.HANDOFF+4]=b'Test'
        for i in flash.PAYLOAD:
            src[i*SECTOR:i*SECTOR+PAGE]=bytes([i])*PAGE
        self.build=bytes(src)
        self.nor=NOR(self.stock)
        cm=contextlib.redirect_stdout(io.StringIO())
        cm.__enter__()
        self.addCleanup(cm.__exit__,None,None,None)

    def test_command(self):
        for addr in [MINIMUM-256,0,MINIMUM+1,SIZE,-256]:
            with self.assertRaises(ValueError):command(addr,bytes(PAGE),dry=False)
        for n in (0,255,257):
            with self.assertRaises(ValueError):command(MINIMUM,bytes(n),dry=False)
        frame=command(SIZE-PAGE,bytes(range(PAGE)),dry=False)
        self.assertEqual(frame[:10],b'SPP 3FFF00')
        self.assertEqual(len(frame),527)
        self.assertEqual(binascii.crc_hqx(b'\2'+bytes.fromhex(frame[4:].decode()),65535),0)

    def test_install_restore(self):
        nor=self.nor
        flash.apply(nor,self.stock,self.stock,self.build,'install')
        self.assertEqual(nor.data,self.build)
        self.assertEqual(nor.erases,[6])
        self.assertEqual(nor.pages[-1],MINIMUM)
        flash.apply(nor,self.build,self.stock,self.build,'restore')
        self.assertEqual(nor.data,self.stock)
        self.assertEqual(nor.erases,[6,6,*flash.PAYLOAD])

    def test_failed_stage_never_changes_boot(self):
        with patch.object(flash,'read_all',return_value=self.stock):
            with self.assertRaises(IOError):
                flash.apply(self.nor,self.stock,self.stock,self.build,'install')
        self.assertEqual(self.nor.erases,[])
        flash.apply(self.nor,bytes(self.nor.data),self.stock,self.build,'resume')
        self.assertEqual(self.nor.data,self.build)

    def test_refuse_unknown_pages(self):
        for i in (0,5,6,25,40,59,63):
            changed=bytearray(self.stock)
            changed[i*SECTOR+128]^=1
            with self.assertRaises(ValueError):
                flash.check_state(changed,self.stock,self.build,True)

    def lan_target(self):
        image=bytearray(self.build)
        image[25*SECTOR:25*SECTOR+2*PAGE]=b'N'*(2*PAGE)
        for i in flash.LAN_PAYLOAD:
            image[i*SECTOR:i*SECTOR+PAGE]=bytes([i])*PAGE
        return bytes(image)

    def test_lan_upgrade_and_reverse(self):
        nor=NOR(self.build)
        image=self.lan_target()
        flash.apply(nor,self.build,self.build,image,'install',lan=True)
        self.assertEqual(nor.data,image)
        self.assertEqual(nor.erases,[25])
        self.assertEqual(nor.pages,[59*SECTOR,60*SECTOR,25*SECTOR+PAGE,25*SECTOR])
        flash.apply(nor,image,self.build,image,'restore',lan=True)
        self.assertEqual(nor.data,self.build)
        self.assertEqual(nor.erases,[25,25,59,60])
        flash.apply(nor,bytes(nor.data),self.stock,self.build,'restore')
        self.assertEqual(nor.data,self.stock)

    def test_lan_aborts_on_unexpected_image(self):
        image=self.lan_target()
        for i in (0,5,6,25,26,58,59,60,61,63):
            changed=bytearray(self.build)
            changed[i*SECTOR+71]^=0x5a
            nor=NOR(changed)
            with self.assertRaises(ValueError):
                flash.apply(nor,bytes(changed),self.build,image,'resume',lan=True)
            self.assertFalse(nor.pages or nor.erases)

    def test_lan_staging_failure_and_resume(self):
        nor=NOR(self.build)
        image=self.lan_target()
        with patch.object(flash,'read_all',return_value=self.build):
            with self.assertRaises(IOError):
                flash.apply(nor,self.build,self.build,image,'install',lan=True)
        self.assertEqual(nor.erases,[])
        self.assertEqual(nor.pages,[59*SECTOR,60*SECTOR])
        flash.apply(nor,bytes(nor.data),self.build,image,'resume',lan=True)
        self.assertEqual(nor.data,image)
        self.assertEqual(nor.erases,[25])

    def test_lan_interruption_in_entry_sector(self):
        nor=NOR(self.build)
        image=self.lan_target()
        def stop_before_entry(pos,data):
            if pos==25*SECTOR:
                raise IOError('test power loss')
            NOR.page(nor,pos,data)
        with patch.object(nor,'page',side_effect=stop_before_entry):
            with self.assertRaises(IOError):
                flash.apply(nor,self.build,self.build,image,'install',lan=True)
        self.assertEqual(nor.data[25*SECTOR:25*SECTOR+PAGE],flash.EMPTY[:PAGE])
        flash.apply(nor,bytes(nor.data),self.build,image,'resume',lan=True)
        self.assertEqual(nor.data,image)
        self.assertEqual(nor.erases,[25])
