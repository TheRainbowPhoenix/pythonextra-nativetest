"""End-to-end Communication diagnostic via the actual ExQlem SCIF chardev."""
import argparse
import json
from pathlib import Path
import socket
import subprocess
import tempfile
import threading
import time

PACKET = b"ClassPad SCIF test\r\n"
REPLY = b"CP7002"


def test(qemu, elf, out):
    out.mkdir(parents=True, exist_ok=True)
    log = bytearray()
    with tempfile.TemporaryDirectory() as tmp:
        qmp = str(Path(tmp) / "qmp")
        wire = str(Path(tmp) / "serial")
        proc = subprocess.Popen(
            [qemu, "-M", "classpad", "-kernel", str(elf), "-display", "none",
             "-monitor", "none", "-serial", f"unix:{wire},server=on,wait=on",
             "-qmp", f"unix:{qmp},server=on,wait=off"],
            stdout=subprocess.DEVNULL,
        )

        def connect(path):
            end = time.monotonic() + 15
            while time.monotonic() < end:
                sock = socket.socket(socket.AF_UNIX)
                try:
                    sock.connect(path)
                    return sock
                except OSError:
                    sock.close()
                    if proc.poll() is not None:
                        break
                    time.sleep(.025)
            raise RuntimeError(f"unavailable socket: {path}")

        ser = None
        q = None
        reader = None
        try:
            ser = connect(wire)

            def capture():
                while True:
                    try:
                        data = ser.recv(4096)
                    except OSError:
                        return
                    if not data:
                        return
                    log.extend(data)

            reader = threading.Thread(target=capture, daemon=True)
            reader.start()
            q = connect(qmp)
            q.settimeout(15)
            f = q.makefile("rwb")
            f.readline()

            def call(name, args=None):
                f.write((json.dumps({"execute": name, "arguments": args or {}}) + "\n").encode())
                f.flush()
                while True:
                    raw = f.readline()
                    if not raw:
                        raise RuntimeError("QMP closed")
                    msg = json.loads(raw)
                    if "error" in msg:
                        raise RuntimeError(msg["error"])
                    if "return" in msg:
                        return msg["return"]

            call("qmp_capabilities")

            def wait(fragment, n=1):
                fragment = fragment.encode() if isinstance(fragment, str) else fragment
                end = time.monotonic() + 15
                while time.monotonic() < end:
                    if log.count(fragment) >= n:
                        return
                    if proc.poll() is not None or b"FAIL" in log:
                        break
                    time.sleep(.02)
                raise RuntimeError(f"missing {fragment!r}: {log[-1500:]}")

            def pen(x, y, down):
                call("input-send-event", {"events": [
                    {"type": "abs", "data": {"axis": "x", "value": (x * 32768 + 319) // 320}},
                    {"type": "abs", "data": {"axis": "y", "value": (y * 32768 + 527) // 528}},
                    {"type": "btn", "data": {"button": "left", "down": down}},
                ]})

            def tap(x, y, starts_transfer=False):
                n = log.count(b"8 pen down")
                m = log.count(b"8 pen up")
                pen(x, y, True)
                wait("8 pen down", n + 1)
                pen(x, y, False)
                if not starts_transfer:
                    wait("8 pen up", m + 1)

            def shot(name):
                call("stop")
                call("screendump", {"filename": str((out / (name + ".ppm")).resolve())})
                call("cont")

            wait("PEG tasks changed")
            for x, y in [(65, 132), (65, 330), (65, 135), (65, 230), (65, 178),
                         (160, 230), (65, 330), (38, 104), (55, 169)]:
                tap(x, y)
            wait("PEG communication open")
            tap(100, 14)
            tap(112, 39)
            wait("PEG communication setup")
            for x, y in [(275, 72), (65, 98), (275, 122), (65, 162), (65, 355)]:
                tap(x, y)
            wait("PEG communication settings applied")
            shot("01-configured")

            tap(172, 14)
            shot("02-link-menu")
            tap(172, 107)
            wait("PEG communication transmit")
            shot("03-transmit")
            tap(65, 230, starts_transfer=True)
            wait("PEG SCIF TX complete")
            wait(PACKET)
            start = log.index(b"PEG SCIF TX start\n") + len(b"PEG SCIF TX start\n")
            end = log.index(b"PEG SCIF TX complete\n", start)
            assert bytes(log[start:end]) == PACKET, "unexpected bytes on SCIF TX wire"
            shot("04-transmitted")

            tap(172, 14)
            tap(172, 85)
            wait("PEG communication receive")
            shot("05-receive")
            tap(65, 230, starts_transfer=True)
            wait("PEG SCIF RX start")
            # The guest now owns SCIF. Deliver data through the real UART
            # chardev, not QMP memory writes or guest-side injection.
            time.sleep(.15)
            ser.sendall(REPLY)
            wait("PEG SCIF RX complete")
            wait(REPLY.hex())
            shot("06-received")
            (out / "wire-result.json").write_text(json.dumps({
                "tx": PACKET.hex(), "rx": REPLY.hex(), "baud": 38400,
                "transport": "SCIF chardev", "result": "pass"
            }, indent=2) + "\n")
            print("Communication SCIF TX and RX byte-for-byte PASS", flush=True)
            call("quit")
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
            if ser:
                ser.close()
            if q:
                q.close()
            if reader:
                reader.join(timeout=1)
            (out / "serial.txt").write_bytes(log)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("qemu")
    p.add_argument("elf", type=Path)
    p.add_argument("--out", type=Path, default=Path("build/pegcpp-test/wire"))
    args = p.parse_args()
    test(args.qemu, args.elf, args.out)
