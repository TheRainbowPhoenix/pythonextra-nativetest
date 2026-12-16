#!/usr/bin/env python3
"""Synthetic big-endian memory fixtures exercise the real decoder."""
import json
import struct
import unittest
from hios_state import Memory, PROFILE, PTRS, RELOCATED_CONFIG, decode, extract

class TestSnapshot(unittest.TestCase):
    def setUp(self):
        self.base = 0x8cfd0000
        self.buf = bytearray(0x1378)
        self.a = {k: self.base + off for k, off in {
            "tcb": 0, "ready_queue": 0xc40, "ready_priority": 0xcc8,
            "sem": 0xce8, "flag": 0xef8, "semattr": 0x1108,
            "flagattr": 0x1129, "timer": 0x114c, "syscb": 0x1180}.items()}
        self.put(self.base + RELOCATED_CONFIG + 8, "11h", 48, 1, 16, 32, 32, 0, 0, 0, 0, 0, 0)
        for k, off in PTRS.items():
            self.put(self.base + RELOCATED_CONFIG + off, "I", self.a[k])
        for p in range(1, 17):
            h = self.a["ready_queue"] + p * 8
            self.put(h, "II", h, h)
        for k in ("semattr", "flagattr"):
            for i in range(33):
                self.put(self.a[k] + i, "B", 0xff)
        self.put(self.a["timer"], "II", self.a["timer"], self.a["timer"])
        self.put(self.a["syscb"], "I", 0xffffffff)

    def put(self, a, fmt, *values):
        struct.pack_into(">" + fmt, self.buf, a - self.base, *values)

    def snapshot(self):
        mem = Memory(self.buf, self.base)
        return decode(mem, extract(mem, self.base + RELOCATED_CONFIG))

    def test_idle(self):
        self.assertEqual(self.snapshot(), {"tasks": {}, "ready": {}, "sem": {}, "flag": {},
                                          "timeouts": [], "current": 0})

    def test_ready_and_timed_wait(self):
        a = self.a
        t1, t2 = a["tcb"] + 64, a["tcb"] + 128
        q = a["ready_queue"] + 16
        self.put(q, "II", t1, t1)
        self.put(t1, "II", q, q)
        self.put(t1 + 9, "BHI", 2, 2, 0x100)
        self.put(t1 + 50, "B", 2)
        self.put(a["ready_priority"], "I", 0x20000000)
        self.put(a["syscb"], "I", t1)
        h = a["sem"] + 16
        self.put(a["semattr"] + 1, "B", 0)
        self.put(h, "IIII", t2, t2, 1, 2)
        self.put(t2, "II", h, h)
        self.put(t2 + 9, "BHI", 3, 3, 0x08004200)
        self.put(t2 + 50, "B", 3)
        self.put(a["timer"], "II", t2 + 32, t2 + 32)
        self.put(t2 + 32, "III", a["timer"], a["timer"], 7)
        snap = self.snapshot()
        self.assertEqual(snap["current"], 1)
        self.assertEqual(snap["ready"], {"2": [1]})
        self.assertEqual(snap["sem"]["1"], {"attr": 0, "waiters": [2], "count": 0, "maximum": 1})
        self.assertEqual(snap["timeouts"], [{"task": 2, "remaining": 7}])
        self.assertEqual(snap["tasks"]["2"]["status"], 0x08004200)
        self.put(t1 + 4, "I", 0)
        with self.assertRaisesRegex(ValueError, "broken prev"):
            self.snapshot()

    def test_profile(self):
        p = json.loads(PROFILE.read_text())
        self.assertEqual(p["sysmt_file_offset"], 0x633b74)
        self.assertEqual(p["limits"]["priority"], 16)

if __name__ == "__main__":
    unittest.main()
