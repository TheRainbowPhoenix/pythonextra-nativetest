#!/usr/bin/env python3
import struct,tempfile,unittest
from pathlib import Path
from mirror_fls0 import SIZE, MAGIC, MAX, parse, export

def snapshot(name=b'spu/out/smoke.container.bin',state=1,busy=0):
    b=bytearray(SIZE);struct.pack_into('>4I',b,0,MAGIC,1,1,8192)
    struct.pack_into('>128s4I',b,16,name,state,4,4096,4096)
    struct.pack_into('>I',b,16+144*MAX,busy);b[4096:4100]=b'abcd'
    return b
class MirrorTests(unittest.TestCase):
    def test_file(self):
        with tempfile.TemporaryDirectory() as d:
            r=export(snapshot(),d);self.assertEqual(r['files'][0]['bytes'],4)
            self.assertEqual((Path(d)/'spu/out/smoke.container.bin').read_bytes(),b'abcd')
    def test_traversal(self):
        for name in (b'../outside',b'/outside',b'spu/../outside',b'a\\b'):
            with self.assertRaises(ValueError):parse(snapshot(name))
    def test_active(self):
        with self.assertRaises(ValueError):parse(snapshot(busy=1))
    def test_bad_extent(self):
        b=snapshot();struct.pack_into('>I',b,16+128+8,SIZE)
        with self.assertRaises(ValueError):parse(b)
    def test_symlink(self):
        with tempfile.TemporaryDirectory() as d,tempfile.TemporaryDirectory() as outside:
            (Path(d)/'spu').symlink_to(outside,target_is_directory=True)
            with self.assertRaises(ValueError):export(snapshot(),d)
            self.assertFalse(list(Path(outside).iterdir()))
if __name__=='__main__':unittest.main()
