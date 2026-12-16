#!/usr/bin/env python3
"""Boot the standalone kernel on the existing ClassPad ExQlem machine."""
import argparse
import json
import os
import subprocess
import time
from pathlib import Path

def main():
    p = argparse.ArgumentParser(description=__doc__)
    backend = p.add_mutually_exclusive_group(required=True)
    backend.add_argument("--qemu", type=Path)
    backend.add_argument("--image", help="Already pulled ExQlem Docker image ID or digest")
    p.add_argument("--kernel", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--timeout", type=float, default=30)
    a = p.parse_args()
    out = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    serial = out / "serial.log"
    serial.write_text("")
    cmd = ["-M", "classpad,vram=0x0c000000",
           "-kernel", str(a.kernel.resolve()), "-display", "none", "-monitor", "none",
           "-serial", "file:" + str(serial), "-no-reboot", "-d", "guest_errors,unimp",
           "-D", str(out / "qemu.log")]
    container = None
    if a.image:
        container = "uitron-boot-" + str(os.getpid())
        cmd = ["docker", "run", "--rm", "--pull", "never", "--network", "none",
               "--name", container, "--user", f"{os.getuid()}:{os.getgid()}",
               "-v", str(a.kernel.resolve()) + ":" + str(a.kernel.resolve()) + ":ro",
               "-v", str(out) + ":" + str(out),
               "--entrypoint", "/usr/bin/qemu-system-sh4eb", a.image] + cmd
    else:
        cmd = [str(a.qemu.resolve())] + cmd
    required = ["UITRON: BOOT SH4BE", "UITRON: PASS dispatch semaphore flag context",
                "UITRON: PASS timeout release sleep wake", "UITRON: PASS FIFO activation restart",
                "UITRON: PASS waiter ordering multi flag",
                "UITRON: PASS priority rotation queue cancellation deadline order",
                "UITRON: PASS live HIOS queues delta timer suspend delete ABI",
                "UITRON: PASS binary-derived SYSMT limits and live SYSCB",
                "UITRON: PASS ABI layout assertions",
                "UITRON: ALL PASS"]
    log = ""
    with (out / "stderr.log").open("wb") as err:
        proc = subprocess.Popen(cmd, stdout=err, stderr=err)
        try:
            deadline = time.monotonic() + a.timeout
            while time.monotonic() < deadline and proc.poll() is None:
                log = serial.read_text(errors="replace")
                if "UITRON: ALL PASS" in log or "UITRON: FAIL" in log or "UITRON: FAULT" in log:
                    break
                time.sleep(.05)
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
            if container:
                subprocess.run(["docker", "rm", "-f", container],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
    log = serial.read_text(errors="replace")
    lines = log.splitlines()
    ok = [line for line in lines if line in required] == required and not any(
        x in log for x in ("UITRON: FAIL", "UITRON: FAULT", "unexpected IRQ"))
    report = {"passed": ok, "required": required, "command": cmd, "serial": log}
    (out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))
    return 0 if ok else 1

if __name__ == "__main__":
    raise SystemExit(main())
