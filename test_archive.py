import os
import random
import tempfile
import struct
import unittest
import zlib
import gzip
import lzma
from pathlib import Path
from preserve import preserve
from inspect_flash import streams, archives


class TestArchive(unittest.TestCase):
    def test_arj_extent(self):
        def header(h):
            return b'\x60\xea'+struct.pack('<H',len(h))+h+struct.pack('<IH',zlib.crc32(h),0)
        main=bytearray(30)
        main[6]=2
        member=bytearray(30)
        member[5]=1
        struct.pack_into('<III',member,12,5,37,0x76543210)
        marker=b'\x60\xea\0\0'
        block=header(main)+header(member)+b'abcde'+marker
        self.assertEqual(list(archives(b'prefix'+block+b'end')),[(6,86,95,5,37,0x76543210)])
        for i in range(len(block)):
            self.assertEqual(list(archives(block[:i])),[])
        for i in (0,10,39,45,79,85):
            bad=bytearray(block)
            bad[i]^=1
            self.assertEqual(list(archives(bad)),[])

    def test_backup(self):
        image=random.Random(33).randbytes(4194304)
        mask=os.umask(0o077)
        self.addCleanup(os.umask,mask)
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            first,second=root/'read1.bin',root/'read2.bin'
            first.write_bytes(image)
            os.link(first,second)
            with self.assertRaises(ValueError):
                preserve(root)
            second.unlink()
            for bad in (image[:-1],bytes([image[0]^1])+image[1:]):
                second.write_bytes(bad)
                with self.assertRaises(ValueError):
                    preserve(root)
                self.assertFalse((root/'original.bin').exists())
            second.write_bytes(image)
            preserve(root)
            self.assertEqual((root/'original.bin').read_bytes(),image)
            self.assertEqual((root/'original.bin').stat().st_mode & 0o777,0o400)
            self.assertEqual((root/'work.bin').stat().st_mode & 0o777,0o600)
            with self.assertRaises(FileExistsError):
                preserve(root)

    def test_streams(self):
        data=b'test123'*400
        for encoded in [zlib.compress(data),gzip.compress(data),lzma.compress(data,format=lzma.FORMAT_ALONE)]:
            s=list(streams(b'header'+encoded+b'end'))
            self.assertEqual((s[0][0],s[0][1],s[0][-1]),(6,len(encoded),data))
