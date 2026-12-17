"""Recover CPPEG theme RGB565 words from the supplied firmware revision."""
import argparse
import hashlib
import struct
from pathlib import Path

SHA256 = "a475ebdd303b5adf03f0d2b2c679fb55efd0a4c83d9492c9d2c70916b429755d"
RAM_BASE = 0x8C1A2A40
ROM_OFFSET = 0xEBA7EC
COPY_SIZE = 0x13658
TABLES = {
    "popup": (0x8C1A4188, 6),
    "notebook": (0x8C1A41BC, 9),
    "menu": (0x8C1A41E4, 9),
    "status": (0x8C1A41F6, 6),
    "title": (0x8C1A427C, 12),
}


def extract(data):
    if hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError("unexpected firmware revision (SHA-256 mismatch)")
    marker = b"CPPEG Library Version 3.00"
    if data[0x9F1150:0x9F1150 + len(marker)] != marker:
        raise ValueError("CPPEG version marker not found")
    for name, (ram, words) in TABLES.items():
        relative = ram - RAM_BASE
        if not 0 <= relative <= COPY_SIZE - 2 * words:
            raise ValueError("table outside initialized RAM copy")
        offset = ROM_OFFSET + relative
        yield name, offset, struct.unpack_from(f">{words}H", data, offset)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firmware", type=Path)
    args = parser.parse_args()
    for name, offset, values in extract(args.firmware.read_bytes()):
        print(f"{name} @ {offset:#08x}: " + ", ".join(f"{word:#06x}" for word in values))
