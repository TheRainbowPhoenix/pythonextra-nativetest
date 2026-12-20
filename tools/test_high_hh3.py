#!/usr/bin/env python3
"""Check loader ranges/font and ensure high HH3 data remains disjoint from the heap."""
import tempfile,unittest,struct
from pathlib import Path
import pack
class HighLoad(unittest.TestCase):
    def test_ranges(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/"test.hh3"
            for a in (0x8c052800,pack.HIGH_APP_START):
                pack.write_elf(p,a,0,[(a,b"\x00\x09",2,5)])
                lo,hi=(pack.HIGH_APP_START,pack.HIGH_APP_LIMIT) if a==pack.HIGH_APP_START else (0x8c052800,pack.APP_LIMIT)
                self.assertEqual(pack.parse_elf(p,lo,hi)[0],a)
            pack.write_elf(p,pack.HIGH_APP_START,0,[(pack.HIGH_APP_START,b"\x00\x09",pack.HIGH_APP_LIMIT-pack.HIGH_APP_START+1,5)])
            with self.assertRaises(ValueError):pack.parse_elf(p,pack.HIGH_APP_START,pack.HIGH_APP_LIMIT)
    def test_multi_region_segments(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/"split.hh3"
            segments=[(pack.HIGH_APP_START,b"\\x00\\x09",2,5),
                      (0x8c900000,b"DATA",4096,6)]
            pack.write_elf(p,pack.HIGH_APP_START,0,segments)
            self.assertEqual(len(pack.parse_elf(p,0,pack.HIGH_APP_LIMIT,
                allowed=[(0x8c052800,pack.APP_LIMIT),
                         (pack.HEAP_START,pack.HIGH_APP_LIMIT)])[2]),2)
            with self.assertRaises(ValueError):
                pack.parse_elf(p,pack.HIGH_APP_START,pack.HIGH_APP_LIMIT)
            # A segment inside the loader's 0x8cfd0000 reservation is rejected.
            pack.write_elf(p,pack.HIGH_APP_START,0,segments+
                           [(0x8cfd0000,b"BAD!",4,6)])
            with self.assertRaises(ValueError):
                pack.parse_elf(p,0,pack.HIGH_APP_LIMIT,
                    allowed=[(0x8c052800,pack.APP_LIMIT),
                             (pack.HEAP_START,pack.HIGH_APP_LIMIT)])
    def test_font(self):
        d=pack.debug_font()
        self.assertEqual(len(d),18432)
        self.assertEqual(d[:192],b"\xff"*192)
        self.assertEqual(set(struct.unpack(">9216H",d)),{0,65535})
if __name__=="__main__":unittest.main()
