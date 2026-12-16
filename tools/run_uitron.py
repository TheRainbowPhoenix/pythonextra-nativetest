#!/usr/bin/env python3
"""Boot the standalone kernel on the existing ClassPad ExQlem machine."""
import argparse
import json
import os
import socket
import subprocess
import time
from pathlib import Path
from hios_state import Memory, RELOCATED_CONFIG, decode, extract

EXPECTED = Path(__file__).resolve().parents[1] / 'uitron/snapshot-expected.json'

def capture(qmp_path, out, table_base):
    """Stop the CPU and capture real big-endian RAM, not guest printouts."""
    ram = out / "hios-ram.bin"
    ram.unlink(missing_ok=True)
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(5)
        s.connect(str(qmp_path))
        with s.makefile("rwb") as stream:
            greeting = json.loads(stream.readline())
            if "QMP" not in greeting:
                raise RuntimeError("invalid QMP greeting")

            def command(name, args=None):
                stream.write(json.dumps({"execute": name, "arguments": args or {}}).encode() + b"\n")
                stream.flush()
                while True:
                    line = stream.readline()
                    if not line:
                        raise RuntimeError("QMP disconnected")
                    reply = json.loads(line)
                    if "error" in reply:
                        raise RuntimeError(f"{name}: {reply['error']}")
                    if "return" in reply:
                        return reply["return"]

            command("qmp_capabilities")
            command("stop")
            regs = command("human-monitor-command", {"command-line": "info registers"})
            (out / "registers.txt").write_text(regs)
            # P1 virtual RAM aliases physical RAM through low 29 bits.
            result = command("human-monitor-command", {
                "command-line": f'pmemsave {table_base & 0x1fffffff:#x} 0x1378 "{ram}"'})
            (out / "pmemsave.txt").write_text(result)
    mem = Memory(ram.read_bytes(), table_base)
    state = decode(mem, extract(mem, table_base + RELOCATED_CONFIG))
    (out / "hios-state.json").write_text(json.dumps(state, indent=2, sort_keys=True) + "\n")
    expected = json.loads(EXPECTED.read_text())
    diff = {k: {"expected": expected.get(k), "actual": state.get(k)}
            for k in sorted(expected.keys() | state.keys()) if expected.get(k) != state.get(k)}
    (out / "hios-state-diff.json").write_text(json.dumps(diff, indent=2) + "\n")
    return not diff

def main():
    p = argparse.ArgumentParser(description=__doc__)
    backend = p.add_mutually_exclusive_group(required=True)
    backend.add_argument("--qemu", type=Path)
    backend.add_argument("--image", help="Already pulled ExQlem Docker image ID or digest")
    p.add_argument("--kernel", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--timeout", type=float, default=30)
    p.add_argument("--nm", default="sh4-linux-gnu-nm", help="cross nm executable")
    p.add_argument("--table-base", type=lambda s: int(s, 0), help="override ui_hios symbol address")
    a = p.parse_args()
    out = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    serial = out / "serial.log"
    serial.write_text("")
    table_base = a.table_base
    if table_base is None:
        symbols = subprocess.check_output([a.nm, str(a.kernel)], text=True)
        table_base = next(int(p[0], 16) for line in symbols.splitlines()
                          if len(p := line.split()) == 3 and p[2] == "ui_hios")
    qmp_path = out / "qmp.sock"
    qmp_path.unlink(missing_ok=True)
    cmd = ["-M", "classpad,vram=0x0c000000",
           "-kernel", str(a.kernel.resolve()), "-display", "none", "-monitor", "none",
           "-serial", "file:" + str(serial), "-qmp", "unix:" + str(qmp_path) + ",server=on,wait=off",
           "-no-reboot", "-d", "guest_errors,unimp",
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
                "UITRON: PASS ABI layout assertions", "UITRON: SNAPSHOT READY",
                "UITRON: ALL PASS"]
    log = ""
    snapshot_ok = False
    snapshot_error = None
    with (out / "stderr.log").open("wb") as err:
        proc = subprocess.Popen(cmd, stdout=err, stderr=err)
        try:
            deadline = time.monotonic() + a.timeout
            while time.monotonic() < deadline and proc.poll() is None:
                log = serial.read_text(errors="replace")
                if "UITRON: ALL PASS" in log or "UITRON: FAIL" in log or "UITRON: FAULT" in log:
                    break
                time.sleep(.05)
            if "UITRON: ALL PASS" in log and proc.poll() is None:
                try:
                    snapshot_ok = capture(qmp_path, out, table_base)
                except (OSError, ValueError, RuntimeError) as exc:
                    snapshot_error = str(exc)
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
    report = {"passed": ok and snapshot_ok, "serial_passed": ok,
              "snapshot_passed": snapshot_ok, "snapshot_error": snapshot_error,
              "table_base": hex(table_base), "required": required, "command": cmd, "serial": log}
    (out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))
    return 0 if ok and snapshot_ok else 1

if __name__ == "__main__":
    raise SystemExit(main())
