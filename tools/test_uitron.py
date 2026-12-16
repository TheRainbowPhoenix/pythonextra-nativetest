"""Check 7002 static configuration and boot both SH images on ExQlem."""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import time

NORMAL = """cpuini
[boot] SH4 big endian, BSS cleared, VBR installed
[irq] TMU1 420 PINT2 700 RTC aa0 KEYSC be0
[kernel] 6 static tasks, 9 semaphores, 5 flags, 5 pools
[kernel] TMU0 400, TRAPA 32, first dispatch to task 1
objects ready
1 mailbox 1
5 mailbox 3
RESET startup
MMENU mailbox 5
2 mailbox 2
3 pen wait
4 key wait
6 standby
"""
TEST = """cpuini
[boot] SH4 big endian, BSS cleared, VBR installed
[kernel] 6 static tasks, 9 semaphores, 5 flags, 5 pools
[kernel] TMU0 400, TRAPA 32, first dispatch to task 1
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
ISR semaphore, wake and forced release OK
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


def check_tables(data, symbols, rom):
    base = symbols["__bss_start"]

    def words(addr, count):
        if not base <= addr <= base + len(data) - count * 4:
            raise ValueError(f"table outside BSS: {addr:#x}")
        return struct.unpack_from(f">{count}I", data, addr - base)

    table = words(symbols["sysmt"], 116)
    if table[:9] != (0x400010d0, 0, 0x300001, 0x100020, 0x200010,
                      0x100010, 0x100004, 0x40000, 0) or table[-4:] != (500, 1, 0x100000, 0):
        raise ValueError("7002 SYSMT limits or time base differ")
    tasks = symbols["tasks"]
    for offset, target in [(0x3c, symbols["syscb"]), (0x48, tasks), (0x9c, tasks + 32)]:
        if table[offset // 4] != target:
            raise ValueError(f"invalid SYSMT pointer at {offset:#x}")
    # fw3070 +0x633b74. Keep absent pointers distinct from relocated ones.
    live_offsets = {0x38, 0x3c, 0x40, 0x44, 0x48, 0x64, 0x68, 0x6c, 0x70,
                    0x74, 0x78, 0x7c, 0x94, 0x98, 0x9c, 0xa0, 0xa4, 0xb0, 0xbc, 0x118, 0x150, 0x198, 0x19c, 0x1a0, 0x1a4, 0x1ac, 0x1b0, 0x1b4, 0x80, 0x84, 0x88, 0x8c, 0x90, 0xb4, 0xb8}
    absent = {0x24, 0x28, 0x30, 0x50, 0xac, 0xec, 0x114, 0x160, 0x16c, 0x170,
              0x174, 0x18c, 0x190, 0x1ac, 0x1b0, 0x1b4, 0x1b8, 0x1bc}
    absent.update(range(0x74, 0x9c, 4))
    absent.update(range(0xb0, 0xc4, 4))
    absent.update(range(0x198, 0x1a8, 4))
    live_offsets.update({0x50, 0xac, 0xc0, 0x114, 0x160, 0x1b8, 0x1bc, 0x18c, 0x190})
    live_offsets.update({0x24, 0x28, 0x30, 0xec, 0x16c, 0x170, 0x174})
    absent -= live_offsets
    for offset in live_offsets - {0x38, 0x150, 0xb0}:
        pointer = table[offset // 4]
        if not base <= pointer < base + len(data):
            raise ValueError(f"SYSMT +{offset:#x} outside BSS")
    if table[0x24//4] != table[0x28//4]:
        raise ValueError("INI streams do not alias")
    ini, end, low, high, zero, last = words(table[0x24//4], 6)
    if (ini,end,zero,last) != (0x26494e49,0x26454e49,0,0x26454e49):
        raise ValueError("invalid boot INI stream")
    if high-low != 2048 or words(tasks+64+52,1) != (low,):
        raise ValueError("invalid static stack bounds")
    for offset in (0x30,0x170):
        if words(table[offset//4],2) != (0,0x26454e49):
            raise ValueError("invalid empty INIHDR")
    if words(table[0x16c//4],2) != (0x26454e49,0):
        raise ValueError("invalid prefetch terminator")
    if words(table[0x174//4],1) != (0xcd7e0001,):
        raise ValueError("kernel ready marker")
    if words(table[0xec//4],1) != (0,):
        raise ValueError("stock trace arena must remain disabled")
    irq, traps = words(table[0x118//4], 2)
    if (irq, traps) != (table[0xc0//4], table[0x114//4]):
        raise ValueError("VCTCB points to wrong vector tables")
    for addr in (irq, traps):
        for i in range(128):
            pc, sr = words(addr+8*i, 2)
            if not 0x8cfd0000 <= pc < base or sr not in (0x50001000, 0x400010f0):
                raise ValueError("invalid vector entry")
    if len({words(traps+n*8, 2)[0] for n in (0,32,33)}) != 3:
        raise ValueError("TRAPA 32 not installed")
    if words(table[0x50//4], 49) != (0,)*49:
        raise ValueError("unexpected task flags at normal boot")
    if any(data[table[0x160//4]-base:table[0x160//4]-base+49]):
        raise ValueError("unexpected coprocessor task attributes")
    if words(table[0x1b8//4], 49*3) != (0,)*(49*3) or words(table[0x1bc//4],1) != (0xffffffff,):
        raise ValueError("unexpected overrun handler state")
    for ident in range(1,49):
        handler, pending, state, frame = words(table[0x18c//4]+16*ident, 4)
        if handler != 0xffffffff or pending or frame or state not in (0,0x10000):
            raise ValueError("unexpected task exception state")
    if any(data[table[0x190//4]-base:table[0x190//4]-base+49]):
        raise ValueError("unexpected task exception attributes")
    aux = words(table[0xac//4], 10)
    if any(aux[2*i+1] not in (0,1) for i in range(5)):
        raise ValueError("cyclic auxiliary flags")
    if (table[0x38 // 4], table[0x150 // 4]) != (0x8cfcfff0, 0x8cfbfff0):
        raise ValueError("invalid kernel or interrupt stack")
    if table[0xb0 // 4] != 0x8ce80000 or table[0xf4 // 4] != 0x100000:
        raise ValueError("invalid stack arena")
    mbx, mstate, mattr = (table[o // 4] for o in (0x74, 0x78, 0x7c))
    mpf, pattr = (table[o // 4] for o in (0x94, 0x98))
    for ident in range(1, 17):
        m = words(mbx + ident * 16, 4)
        p = words(mpf + ident * 40, 10)
        ma = data[mattr - base + ident]
        pa = data[pattr - base + ident]
        if (ma != 255) != (ident <= 6):
            raise ValueError("mailbox attributes")
        if ma != 255 and data[mstate - base + ident]:
            q = mbx + ident * 16
            if words(m[0], 2)[1] != q or words(m[1], 2)[0] != q:
                raise ValueError("mailbox wait links")
        if (pa != 255) != (ident <= 6 and ident != 4):
            raise ValueError("pool attributes")
        if pa != 255:
            if p[7] != 96 or p[3] - p[2] not in (192, 1536):
                raise ValueError("pool dimensions")
            seen = set()
            node = p[4]
            while node:
                if node in seen or not p[2] <= node < p[3] or (node-p[2]) % 96:
                    raise ValueError("pool free list")
                seen.add(node)
                node, = words(node, 1)
            if len(seen) != p[6] or (seen and p[5] not in seen):
                raise ValueError("pool free count")
    if table[0x194//4] != 0x00200008 or table[0x1a8//4] != 0x500:
        raise ValueError("DTQ/MTX capacity mismatch")
    for off, attrs, stride, count in [(0x198, 0x1a0, 36, 32),
                                       (0x1ac, 0x1b0, 24, 8)]:
        for ident in range(1, count+1):
            q = table[off//4] + ident*stride
            first, last = words(q, 2)
            if words(first, 2)[1] != q or words(last, 2)[0] != q:
                raise ValueError("DTQ/MTX wait links")
            if data[table[attrs//4]-base+ident] != 255:
                raise ValueError("unexpected boot DTQ/MTX")
    if (table[0xf8//4], table[0xfc//4], table[0x100//4]) != (4096, 8192, 8192):
        raise ValueError("memory arena sizes")
    for off, attrs, stride in [(0x80, 0x88, 40), (0x8c, 0x90, 28)]:
        for ident in range(1, 17):
            q = table[off//4] + ident*stride
            if words(q, 2) != (q, q) or data[table[attrs//4]-base+ident] != 255:
                raise ValueError("uncreated memory object")
    # Numeric profile from fw3070.bin +0x633b74. No ROM bytes needed in CI.
    pointers = live_offsets | absent
    if len(pointers) != 51:
        raise ValueError("SYSMT pointer classification")
    nonzero = {0x0: 0x400010d0, 0x8: 0x300001, 0xc: 0x100020,
               0x10: 0x200010, 0x14: 0x100010, 0x18: 0x100004, 0x1c: 0x40000,
               0xf4: 0x100000, 0xf8: 0x1000, 0xfc: 0x2000, 0x100: 0x2000,
               0x194: 0x200008, 0x1a8: 0x500, 0x1c0: 500, 0x1c4: 1, 0x1c8: 0x100000}
    for off in (0x34, 0x54, 0x58, 0xa8, *range(0xc4, 0xec, 4),
                *range(0x128, 0x14c, 4), 0x154, 0x158, 0x164, 0x168, 0x178, 0x17c, 0x184):
        nonzero[off] = 0xffffffff
    nonzero.pop(0x130)  # physical block count is zero, not a sentinel
    reference = struct.unpack_from(">116I", rom, 0x633b74) if rom else None
    for i, live in enumerate(table):
        off = 4*i
        if off in pointers:
            if reference and reference[i] >> 24 not in (0x80, 0x8c):
                raise ValueError(f"unexpected fw3070 pointer at {off:#x}")
            if off in absent and live:
                raise ValueError(f"unverified live SYSMT pointer at {off:#x}")
        else:
            expected = nonzero.get(off, 0)
            if reference and reference[i] != expected:
                raise ValueError(f"numeric profile mismatch at {off:#x}")
            if expected != live:
                raise ValueError(f"SYSMT +{off:#x}: fw3070={expected:#x}, live={live:#x}")
    if reference and reference[0x9c//4] - reference[0x48//4] != 32:
        raise ValueError("unexpected fw3070 timer offset")
    print(f"SYSMT: {116-len(pointers)}/{116-len(pointers)} non-pointer words match; "
          f"{len(live_offsets)} relocated pointers, {len(absent)} absent")
    current, _, _, following, priority, _, dispatch, switch, depth, _ = words(symbols["syscb"], 10)
    if dispatch == switch or not all(0x8cfd0000 <= pc < base for pc in (dispatch, switch)):
        raise ValueError("invalid dispatch handlers")
    if current != 0xffffffff and not (tasks < current <= tasks + 48 * 64
                                     and (current - tasks) % 64 == 0):
        raise ValueError("invalid current TCB")
    if depth > 1:
        raise ValueError("unexpected interrupt nesting")
    if following == 0xffffffff:
        if priority != 256:
            raise ValueError("invalid idle priority")
    elif not (tasks < following <= tasks + 48*64 and (following-tasks) % 64 == 0
              and words(following, 3)[2] & 0xffff == priority):
        raise ValueError("SYSCB next task and priority disagree")
    timer = tasks + 32
    for head in range(timer, timer + 24, 8):
        first, last = words(head, 2)
        if words(first, 2)[1] != head or words(last, 2)[0] != head:
            raise ValueError(f"TIMCB queue broken at {head:#x}")
    clock, upper = words(timer + 24, 2)
    ticks, = words(symbols["ticks"], 1)
    if (upper >> 16 << 32 | clock) not in (ticks * 500, (ticks - depth) * 500):
        raise ValueError("TIMCB clock differs from TMU0")


def boot(qemu, elf, expected, config, rom=None):
    image = elf.read_bytes()
    offset = image.index(bytes.fromhex("ffe300010000000200000000"))
    if records(image, offset) != config:
        raise ValueError(f"{elf}: 7002 task descriptors differ")
    log = elf.with_suffix(".serial")
    log.write_bytes(b"")
    cmd = [qemu, "-M", "classpad,vram=0x0c000000", "-kernel", str(elf), "-display", "none",
           "-monitor", "stdio", "-serial", "file:" + str(log)]
    proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL)
    actions = iter([
        ("6 standby", "sendkey 1 200"),
        ("8 key up 0031", "mouse_button 1"),
        ("8 pen down", "mouse_button 0"),
    ])
    pending = next(actions)
    try:
        until = time.monotonic() + 15
        while time.monotonic() < until:
            trace = log.read_text(errors="replace")
            if proc.poll() is not None or "FAIL" in trace or "!" in trace or "error" in trace:
                break
            if not (expected.startswith(trace) or trace.startswith(expected)):
                break
            if trace.startswith(expected) and expected != TEST:
                if pending and pending[0] in trace:
                    proc.stdin.write((pending[1] + "\n").encode())
                    proc.stdin.flush()
                    pending = next(actions, None)
                if (pending or "8 pen up" not in trace or "8 key down 0031" not in trace
                        or trace.count("8 cyclic") < 2):
                    time.sleep(0.01)
                    continue
            if trace.startswith(expected):
                if expected != TEST:
                    frame = elf.with_suffix(".ppm")
                    frame.unlink(missing_ok=True)
                    layout = Path(str(elf) + ".map").read_text()
                    symbols = {name: int(addr, 16) for addr, name in re.findall(
                        r"(?m)^\s*(0x[0-9a-f]+)\s+(\w+)", layout)}
                    base = symbols["__bss_start"]
                    size = symbols["__bss_end"] - base
                    dump = elf.with_suffix(".bss")
                    dump.unlink(missing_ok=True)
                    commands = (f'stop\nscreendump "{frame}"\n'
                                f'memsave {base:#x} {size} "{dump}"\nquit\n')
                    proc.communicate(commands.encode(), timeout=5)
                    data = dump.read_bytes()
                    if len(data) != size:
                        raise ValueError(f"{dump}: incomplete BSS")
                    check_tables(data, symbols, rom)
                    header, pixels = frame.read_bytes().split(b"255\n", 1)
                    if header.split() != [b"P6", b"320", b"528"] or len(pixels) != 320 * 528 * 3:
                        raise ValueError(f"{frame}: invalid ClassPad screen")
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
    parser.add_argument("services", type=Path)
    parser.add_argument("--rom", type=Path)
    args = parser.parse_args()
    reference = [(-29, 1, 2, 0, 3 << 16, 0, 0)]
    reference.extend((-3, i, 0, 0, p << 16, 2048, 0)
                     for i, p in enumerate([11, 12, 12, 4, 15], 2))
    rom = args.rom.read_bytes() if args.rom else None
    if rom and records(rom, 0x633910) != reference:
        raise ValueError("unexpected fw3070 configuration")
    boot(args.qemu, args.normal, NORMAL, reference, rom)
    boot(args.qemu, args.test, TEST, reference)
    boot(args.qemu, args.services, NORMAL.replace("6 standby", "5 commands passed\n6 standby"), reference, rom)
