#!/usr/bin/env python3
"""Build a combined ELF without modifying a single HH3 payload byte."""

import argparse
import hashlib
import json
from pathlib import Path
import struct

E = struct.Struct(">16sHHIIIIIHHHHHH")
P = struct.Struct(">IIIIIIII")
IDENT = b"\x7fELF\x01\x02\x01" + b"\0" * 9
BOOT = 0x8CFC0000
FW = 0x8CFD0000
FS = 0x82000000
FS_LIMIT = 0x83821000
APP_LIMIT = 0x8C200000
HIGH_APP_START = 0x8CC80000
HIGH_APP_LIMIT = 0x8CE80000
DEBUG_FONT = 0x8C252800
ROM_FONT_OFFSET = 0x633F50


def parse_elf(path, lo, hi):
    raw = Path(path).read_bytes()
    if len(raw) < E.size:
        raise ValueError("short ELF")
    ident, typ, mach, ver, entry, phoff, _, flags, ehsize, phsize, phnum, *_ = (
        E.unpack_from(raw)
    )
    if ident[:7] != IDENT[:7] or (typ, mach, ver, ehsize, phsize) != (
        2,
        42,
        1,
        E.size,
        P.size,
    ):
        raise ValueError("expected static big-endian ELF32 SH")
    if not 0 < phnum <= 128 or phoff + phnum * P.size > len(raw):
        raise ValueError("invalid program table")
    segments = []
    for i in range(phnum):
        typ, off, vaddr, paddr, filesz, memsz, perm, align = P.unpack_from(
            raw, phoff + i * P.size
        )
        if typ in (2, 3):
            raise ValueError("dynamic/interpreted ELF unsupported")
        if typ != 1 or not memsz:
            continue
        if (
            not lo <= vaddr < hi
            or memsz > hi - vaddr
            or filesz > memsz
            or off + filesz > len(raw)
            or perm & ~7
        ):
            raise ValueError(f"invalid segment {vaddr:#x}")
        segments.append((vaddr, raw[off : off + filesz], memsz, perm))
    if entry & 1 or not any(a <= entry < a + n and f & 1 for a, b, n, f in segments):
        raise ValueError("entry outside executable segment")
    return entry, flags, segments


def filesystem(root):
    if root is None:
        return struct.pack(">III", 0x50454653, 0, 12)
    root = Path(root)
    if not root.is_dir() or root.is_symlink():
        raise ValueError("expected directory")
    entries = []
    for p in sorted(root.rglob("*")):
        if p.is_symlink():
            raise ValueError(f"no symlinks: {p}")
        name = p.relative_to(root).as_posix().encode("ascii")
        if len(name) > 127 or any(len(part) > 63 for part in name.split(b"/")):
            raise ValueError("name too long")
        if p.is_dir():
            entries.append((name, 1, b""))
        elif p.is_file():
            if p.stat().st_size > FS_LIMIT - FS:
                raise ValueError("oversized file")
            entries.append((name, 0, p.read_bytes()))
        else:
            raise ValueError("not a regular file")
        if sum(140 + len(item[2]) for item in entries) > FS_LIMIT - FS - 12:
            raise ValueError(f"fixture filesystem exceeds {FS_LIMIT - FS:,} bytes")
    data = bytearray(12 + 140 * len(entries))
    for i, (name, dir, raw) in enumerate(entries):
        offset = len(data)
        struct.pack_into(">128sIII", data, 12 + i * 140, name, dir, len(raw), offset)
        data += raw
    struct.pack_into(">III", data, 0, 0x50454653, len(entries), len(data))
    return bytes(data)


def write_elf(path, entry, flags, segments):
    segments = sorted(segments, key=lambda s: s[0])
    for (a, _, n, _), (b, *_) in zip(segments, segments[1:]):
        if a + n > b:
            raise ValueError(f"overlapping segments {a:#x}, {b:#x}")
    header = E.pack(
        IDENT, 2, 42, 1, entry, E.size, 0, flags, E.size, P.size, len(segments), 0, 0, 0
    )
    out = bytearray(header + b"\0" * (len(segments) * P.size))
    for i, (a, raw, n, f) in enumerate(segments):
        out += b"\0" * ((-len(out)) % 4)
        P.pack_into(out, E.size + i * P.size, 1, len(out), a, a, len(raw), n, f, 4)
        out += raw
    Path(path).write_bytes(out)


def debug_font(rom=None):
    """The HH3 newlib expects 96 ASCII glyphs, 8x12 RGB565, black=0."""
    n = 96 * 8 * 12 * 2
    if rom is not None:
        raw = rom.read_bytes()
        if raw[0x14FFFE0:0x14FFFEE] != b"2023.0209.1500":
            raise ValueError("expected OS 02.01.7002 ROM guard")
        data = raw[ROM_FONT_OFFSET : ROM_FONT_OFFSET + n]
        if len(data) != n or any(
            v not in (0, 65535) for v in struct.unpack(">9216H", data)
        ):
            raise ValueError("unexpected debug font data")
        return data
    # Small original fallback glyphs. Uppercase shapes also serve lowercase.
    glyphs = {
        "0": "0E11131519110E",
        "1": "040C040404040E",
        "2": "0E11010204081F",
        "3": "1E01010601111E",
        "4": "02060A121F0202",
        "5": "1F10101E01111E",
        "6": "0608101E11110E",
        "7": "1F010204080808",
        "8": "0E11110E11110E",
        "9": "0E11110F01020C",
        "A": "0E11111F111111",
        "B": "1E11111E11111E",
        "C": "0E11101010110E",
        "D": "1E11111111111E",
        "E": "1F10101E10101F",
        "F": "1F10101E101010",
        "G": "0E11101711110F",
        "H": "1111111F111111",
        "I": "0E04040404040E",
        "J": "0702020212120C",
        "K": "11121418141211",
        "L": "1010101010101F",
        "M": "111B1515111111",
        "N": "11191513111111",
        "O": "0E11111111110E",
        "P": "1E11111E101010",
        "Q": "0E11111115120D",
        "R": "1E11111E141211",
        "S": "0F10100E01011E",
        "T": "1F040404040404",
        "U": "1111111111110E",
        "V": "11111111110A04",
        "W": "11111115151B11",
        "X": "11110A040A1111",
        "Y": "11110A04040404",
        "Z": "1F01020408101F",
        " ": "00000000000000",
        ".": "00000000000004",
        ":": "00040000040000",
        "-": "0000001F000000",
        "_": "0000000000001F",
        "/": "01010204081010",
        "\\": "10100804020101",
        "(": "02040808080402",
        ")": "08040202020408",
        "=": "00001F001F0000",
        "%": "19190204081313",
        "!": "04040404040004",
        "?": "0E110102040004",
        ",": "00000000000408",
        "+": "0004041F040400",
        "*": "00150E1F0E1500",
        "[": "0E08080808080E",
        "]": "0E02020202020E",
    }
    out = bytearray()
    for c in range(32, 128):
        rows = bytes.fromhex(glyphs.get(chr(c).upper(), glyphs["?"]))
        for y in range(12):
            for x in range(8):
                ink = 2 <= y < 9 and 1 <= x < 6 and rows[y - 2] & (1 << (5 - x))
                out += bytes((0, 0)) if ink else bytes((255, 255))
    return bytes(out)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--firmware", required=True)
    p.add_argument("--hh3", required=True)
    p.add_argument("--root", help="Optional read-only fixture directory")
    p.add_argument("--app-name", help="Guest filename (default: HH3 basename)")
    p.add_argument("--out", required=True)
    p.add_argument(
        "--clock-profile",
        choices=["sh7305-58mhz"],
        help="Synthetic initialized SH7305 clock registers for clock-sensitive apps",
    )
    p.add_argument(
        "--writable",
        action="store_true",
        help="Enable bounded RAM overlay for fls0; export with tools/mirror_fls0.py",
    )
    p.add_argument(
        "--debug-font-rom",
        type=Path,
        help="Local 7002 ROM dump; extract only the debug font into the boot ELF",
    )
    a = p.parse_args()
    raw = Path(a.hh3).read_bytes()
    if len(raw) < E.size:
        raise ValueError("short HH3")
    entry = E.unpack_from(raw)[4]
    lo, hi = (
        (HIGH_APP_START, HIGH_APP_LIMIT)
        if HIGH_APP_START <= entry < HIGH_APP_LIMIT
        else (0x8C052800, APP_LIMIT)
    )
    entry, flags, app = parse_elf(a.hh3, lo, hi)
    fw, _, firmware = parse_elf(a.firmware, FW, 0x8CFF0000)
    fs = filesystem(a.root)
    guard = b"2023.0209.1500\0"
    version = b"02.01.7002.0001\0"
    name = a.app_name or Path(a.hh3).name
    if not name.lower().endswith(".hh3"):
        name += ".hh3"
    if (
        not name
        or any(c in name for c in "/\\\0:")
        or any(ord(c) < 32 or ord(c) > 126 for c in name)
    ):
        raise ValueError("app name must be an ASCII filename")
    guest_name = ("\\fls0\\" + name).encode("ascii")
    if len(guest_name) >= 128:
        raise ValueError("app name too long")
    boot = struct.pack(
        ">II128sI", 0x50454254, entry, guest_name, 0x464C5357 if a.writable else 0
    )
    extras = [
        (BOOT, boot, len(boot), 6),
        (FS, fs, len(fs), 4),
        (0x814FFFE0, guard, len(guard), 4),
        (0x80020020, version, len(version), 4),
        # OS 02.01.700 tells gint to read this ClassPad calibration table.
        # Values invert ExQlem's cp_touch_raw() conversion (x/y base, divisors).
        (0x8C1BEA50, struct.pack(">IIII", 0x1B8, 0x104, 0x9E5, 0x660), 16, 4),
    ]
    font = debug_font(a.debug_font_rom)
    extras.append((DEBUG_FONT, font, len(font), 4))
    if a.clock_profile:
        # Synthetic CPG setup: PLL=16, FLL=450, Iphi=58.9824 MHz, Pphi=29.4912 MHz.
        extras.extend(
            [
                (0xA4150000, struct.pack(">I", 0x0F011112), 4, 6),
                (0xA4150024, struct.pack(">I", 0x5000), 4, 6),
                (0xA4150050, struct.pack(">I", 0x4384), 4, 6),
            ]
        )
    write_elf(a.out, fw, flags, app + firmware + extras)
    print(
        json.dumps(
            {
                "hh3_sha256": hashlib.sha256(Path(a.hh3).read_bytes()).hexdigest(),
                "entry": hex(entry),
                "firmware_entry": hex(fw),
                "filesystem_bytes": len(fs),
                "guest_app_name": guest_name.decode("ascii"),
                "app_segments": [
                    {"address": hex(x), "file_bytes": len(b), "memory_bytes": n}
                    for x, b, n, _ in app
                ],
            },
            indent=2,
        )
    )


if __name__ == "__main__":
    main()
