"""Capture raw observations for two independently linked SH4 guests."""

import argparse
from pathlib import Path
import subprocess
import time


def boot(qemu, root, target, timeout):
    image = root / f"kit-{target}.elf"
    log = image.with_suffix(".serial")
    log.write_bytes(b"")
    cmd = [
        qemu,
        "-M",
        "classpad",
        "-display",
        "none",
        "-monitor",
        "none",
        "-serial",
        f"file:{log}",
        "-kernel",
        str(image),
    ]
    with subprocess.Popen(cmd) as proc:
        try:
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline and proc.poll() is None:
                data = log.read_bytes()
                if f"END {target}\n".encode() in data or b"PANIC" in data:
                    break
                time.sleep(0.025)
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
    print(log.read_text(errors="replace"), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--qemu", default="qemu-system-sh4eb")
    parser.add_argument("--root", type=Path, default=Path("build"))
    parser.add_argument("--timeout", type=float, default=10)
    args = parser.parse_args()
    for name in ("citron", "rush"):
        boot(args.qemu, args.root, name, args.timeout)
