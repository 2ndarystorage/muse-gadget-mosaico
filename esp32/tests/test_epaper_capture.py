"""Capture transport completeness, checksum, image orientation and PNG encoding."""
import importlib.util
from pathlib import Path
import struct
import unittest
import zlib
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('capture_epaper',ROOT/'tools/xiao_capture_epaper.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)

class EpaperCapture(unittest.TestCase):
    def transfer(self, data, omit=None):
        capture=m.Capture();capture.feed('@epaper_capture begin 200 200 5000')
        for offset in range(0,len(data),64):
            capture.feed('I (1234) unrelated log')
            if offset != omit:
                capture.feed(f'@epaper_capture data {offset:04x} {data[offset:offset+64].hex()}')
        return capture

    def test_complete_image_and_interleaved_logs(self):
        data=bytes(range(250))*20
        capture=self.transfer(data)
        self.assertEqual(capture.feed(f'@epaper_capture end {m.checksum(data):08x}'),data)

    def test_reject_incomplete_corrupt_and_out_of_bounds(self):
        data=b'\xff'*5000
        with self.assertRaises(ValueError):self.transfer(data,64).feed(f'@epaper_capture end {m.checksum(data):08x}')
        with self.assertRaises(ValueError):self.transfer(data).feed('@epaper_capture end 00000000')
        capture=m.Capture();capture.feed('@epaper_capture begin 200 200 5000')
        for offset,block in [('1388','ff'),('0000','ff'*65)]:
            with self.assertRaises(ValueError):capture.feed(f'@epaper_capture data {offset} {block}')

    def test_png_pixel_polarity_orientation_and_enlargement(self):
        data=bytearray(b'\xff'*5000);data[0]=0x7f;data[-1]=0xfe
        png=m.png(data,2);self.assertEqual(png[:8],b'\x89PNG\r\n\x1a\n')
        pos=8;compressed=b''
        while pos<len(png):
            length=struct.unpack('>I',png[pos:pos+4])[0];kind=png[pos+4:pos+8];payload=png[pos+8:pos+8+length]
            crc=struct.unpack('>I',png[pos+8+length:pos+12+length])[0]
            self.assertEqual(crc,zlib.crc32(kind+payload)&0xffffffff)
            if kind==b'IHDR':self.assertEqual(struct.unpack('>II',payload[:8]),(400,400))
            if kind==b'IDAT':compressed+=payload
            pos+=12+length
        raw=zlib.decompress(compressed);self.assertEqual(len(raw),401*400)
        self.assertEqual(raw[:5],b'\0\0\0\xff\xff')
        self.assertEqual(raw[401:406],raw[:5])
        self.assertEqual(raw[-4:],b'\xff\xff\0\0')
