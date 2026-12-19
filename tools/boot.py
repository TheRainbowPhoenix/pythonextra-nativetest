"""Exercise both ClassPad entry paths with ExQlem."""

from pathlib import Path
import json
import socket
import struct
import subprocess
import sys
import tempfile
import time


class Bridge:
    def __init__(self, sock, trace):
        self.sock = sock
        self.trace = trace

    def send(self, kind, data=b""):
        frame = struct.pack(">BH", kind, len(data)) + data
        print("host", frame.hex(), file=self.trace, flush=True)
        self.sock.sendall(frame)

    def read_exact(self, size):
        data = bytearray()
        while len(data) < size:
            chunk = self.sock.recv(size - len(data))
            if not chunk:
                raise EOFError(f"short USB read: {len(data)}/{size} bytes")
            data.extend(chunk)
        return bytes(data)

    def expect(self, kind, data=b"", endpoint=0):
        header = self.read_exact(3)
        reply, size = struct.unpack(">BH", header)
        body = self.read_exact(size)
        print("device", (header + body).hex(), file=self.trace, flush=True)
        if reply != kind or body != bytes([endpoint]) + data:
            raise RuntimeError(
                f"USB expected {kind:#x} ep{endpoint} {data!r}, got {reply:#x} {body!r}"
            )


def boot(mode, tmp):
    image = Path("build", mode + ".elf")
    serial = image.with_suffix(".serial")
    link = tmp / mode
    hmp = tmp / (mode + "-hmp")
    qmp = tmp / (mode + "-qmp")
    irq = tmp / (mode + "-irq")
    cmd = [
        "qemu-system-sh4eb",
        "-d",
        "int",
        "-D",
        str(irq),
        "-M",
        "classpad,usbbridge=bridge",
        "-chardev",
        f"socket,id=bridge,path={link},server=on,wait=off",
        "-kernel",
        str(image),
        "-display",
        "none",
        "-monitor",
        f"unix:{hmp},server=on,wait=off",
        "-qmp",
        f"unix:{qmp},server=on,wait=off",
        "-serial",
        "stdio",
    ]
    with serial.open("wb") as stream:
        proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=stream)
    control = socket.socket(socket.AF_UNIX)

    def wait(marker):
        deadline = time.monotonic() + 8
        while proc.poll() is None and time.monotonic() < deadline:
            if serial.exists() and marker in serial.read_bytes():
                return
            time.sleep(0.02)
        raise RuntimeError(f"{mode}: missing {marker}, got {serial.read_bytes()[:500]}")

    def monitor(command):
        control.sendall((command + "\n").encode())

    try:
        wait(b"cITRON " + mode.upper().encode())
        wait(b"\nREADY\n")
        expected = [
            b"IRQ MASK OK",
            b"AND WAIT OK",
            b"LOCATE HANDOFF OK",
            b"FLAG DELETE OK",
            b"ROTATE OK",
            b"DISPATCH OK",
            b"FLAGS OK",
            b"PREEMPT OK",
            b"READY",
        ]
        lines = serial.read_bytes().splitlines()
        start = lines.index(b"cITRON " + mode.upper().encode()) + 1
        if lines[start:] != expected:
            raise RuntimeError(f"{mode} unexpected boot sequence {lines!r}")
        control.connect(str(hmp))
        proc.stdin.write(b"Z9")
        proc.stdin.flush()
        wait(b"Z9")
        monitor("sendkey 1 200")
        wait(b"KEY 1")
        with socket.socket(socket.AF_UNIX) as pen:
            pen.settimeout(4)
            pen.connect(str(qmp))
            with pen.makefile("rb") as stream:
                assert "QMP" in json.loads(stream.readline())

                def call(name, **args):
                    pen.sendall(
                        json.dumps({"execute": name, "arguments": args}).encode()
                        + b"\n"
                    )
                    while True:
                        reply = json.loads(stream.readline())
                        if "event" not in reply:
                            assert "return" in reply, reply
                            return

                call("qmp_capabilities")
                # Position first so an in-flight ADC read cannot mix the old
                # coordinates with the new contact bit. Keep one press per test.
                call(
                    "input-send-event",
                    events=[
                        {
                            "type": "abs",
                            "data": {"axis": "x", "value": 16 * 32768 // 320},
                        },
                        {
                            "type": "abs",
                            "data": {"axis": "y", "value": 445 * 32768 // 528},
                        },
                    ],
                )
                time.sleep(0.1)
                call(
                    "input-send-event",
                    events=[{"type": "btn", "data": {"button": "left", "down": True}}],
                )
                wait(b"PEN Q")
                call(
                    "input-send-event",
                    events=[{"type": "btn", "data": {"button": "left", "down": False}}],
                )
        monitor(f"screendump build/{mode}.ppm")
        with (
            socket.socket(socket.AF_UNIX) as usb,
            image.with_suffix(".usb").open("w") as log,
        ):
            usb.settimeout(4)
            usb.connect(str(link))
            bridge = Bridge(usb, log)
            bridge.send(1)
            time.sleep(0.1)

            def setup(kind, req, value=0, size=0, expected=b""):
                bridge.send(2, struct.pack("<BBHHH", kind, req, value, 0, size))
                time.sleep(0.04)
                if size:
                    bridge.send(4, struct.pack(">BH", 0, 64))
                    bridge.expect(0x81, expected)
                bridge.expect(0x83)

            setup(0, 5, 7)
            setup(
                0x80,
                6,
                0x100,
                18,
                bytes.fromhex("1201000200000040feca01c1000100000001"),
            )
            setup(
                0x80,
                6,
                0x200,
                255,
                bytes.fromhex(
                    "0902200001010080320904000002ff0000000705810240000007050202400000"
                ),
            )
            setup(0, 9, 1)
            setup(0x80, 8, 0, 1, b"\x01")
            setup(0x80, 0, 0, 2, b"\0\0")
            setup(0xC0, 2, 0, 2, b"\x02Q")
            setup(0x40, 1, ord("@"))
            wait(b"@")
            time.sleep(0.25)
            monitor("sendkey 2 80")
            wait(b"KEY 2")
            bridge.send(4, struct.pack(">BH", 1, 64))
            bridge.expect(0x81, b"2", 1)
            for msg in (b"BULK-OUT", b"0123456789ABCDEF" * 4, b"END-OF-TEST"):
                bridge.send(3, b"\x02" + msg)
                wait(msg)
                bridge.send(4, struct.pack(">BH", 1, 64))
                bridge.expect(0x81, msg, 1)
            setup(0, 9, 0)
            setup(0x80, 8, 0, 1, b"\x00")
            setup(0, 9, 1)
            bridge.send(3, b"\x02REOPEN")
            wait(b"REOPEN")
            bridge.send(4, struct.pack(">BH", 1, 64))
            bridge.expect(0x81, b"REOPEN", 1)
        header, pixels = image.with_suffix(".ppm").read_bytes().split(b"255\n", 1)
        assert header.split() == [b"P6", b"320", b"528"]
        assert len(pixels) == 320 * 528 * 3
        background = pixels[:3]

        def ink(x, y):
            i = (320 * y + x) * 3
            return pixels[i : i + 3] != background

        # First row of C in the title and Z from the SCIF.
        assert [ink(x, 2) for x in range(5)] == [False, True, True, True, False]
        assert all(ink(x, 14) for x in range(5))
        if mode == "hh3":
            proc.stdin.write(b"\x04")
            proc.stdin.flush()
            wait(b"PE: APP_RETURN 00000000")
        print(mode, serial.read_bytes())
    finally:
        control.close()
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
    with irq.open("rb") as stream:
        ticks = sum(b"exception 0x400 [interrupt]" in line for line in stream)
    image.with_suffix(".irq").write_text(f"TMU0 interrupts {ticks}\n")
    print(mode, "TMU0 interrupts", ticks)
    if ticks < 10:
        raise RuntimeError(f"Too few TMU0 interrupts: {ticks}")


with tempfile.TemporaryDirectory() as d:
    failures = []
    for mode in ("bare", "hh3"):
        try:
            boot(mode, Path(d))
        except Exception as error:
            failures.append((mode, repr(error)))
    if failures:
        sys.exit(str(failures))
