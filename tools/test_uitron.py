"""Check 7002 static configuration and boot both SH images on ExQlem."""
import argparse
from pathlib import Path
import struct
import subprocess
import time

NORMAL = """cpuini
objects ready
1 PVOS services
5 service
2 input sample
2 input sample
"""
TEST = """cpuini
objects ready
1 init
2-6 active, cyclic started
5 semaphore
2 mailbox
3 rotate
4 flag
3 send
1 resumed
5 resumed
6 timer
PASS 7002
"""


def records(data, offset):
    result = []
    for i in range(6):
        tag, ident, attr, exinf, entry, pri, size, stack = struct.unpack_from(
            ">hH6I", data, offset + 28 * i)
        if not entry or entry % 2:
            raise ValueError(f"invalid task entry {entry:#x}")
        result.append((tag, ident, attr, exinf, pri, size, stack))
    return result


def boot(qemu, elf, expected, config):
    image = elf.read_bytes()
    offset = image.index(bytes.fromhex("ffe300010000000200000000"))
    if records(image, offset) != config:
        raise ValueError(f"{elf}: 7002 task descriptors differ")
    log = elf.with_suffix(".serial")
    log.write_bytes(b"")
    cmd = [qemu, "-M", "classpad", "-kernel", str(elf), "-display", "none",
           "-monitor", "none", "-serial", "file:" + str(log)]
    proc = subprocess.Popen(cmd)
    try:
        until = time.monotonic() + 15
        while time.monotonic() < until:
            trace = log.read_text(errors="replace")
            if proc.poll() is not None or not (expected.startswith(trace) or trace.startswith(expected)):
                break
            if trace.startswith(expected):
                print(elf, trace, sep="\n")
                return
            time.sleep(0.02)
        raise RuntimeError(f"{elf}: unexpected boot or timeout: {log.read_bytes()!r}")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("qemu")
    parser.add_argument("normal", type=Path)
    parser.add_argument("test", type=Path)
    parser.add_argument("--rom", type=Path)
    args = parser.parse_args()
    reference = [(-29, 1, 2, 0, 3 << 16, 0, 0)]
    reference.extend((-3, i, 0, 0, p << 16, 2048, 0)
                     for i, p in enumerate([11, 12, 12, 4, 15], 2))
    if args.rom and records(args.rom.read_bytes(), 0x633910) != reference:
        raise ValueError("unexpected fw3070 configuration")
    boot(args.qemu, args.normal, NORMAL, reference)
    boot(args.qemu, args.test, TEST, reference)
