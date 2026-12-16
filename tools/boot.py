"""Exercise both ClassPad entry paths with ExQlem."""
from pathlib import Path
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
            raise RuntimeError(f"USB expected {kind:#x} ep{endpoint} {data!r}, got {reply:#x} {body!r}")


def boot(mode, tmp):
    image = Path("build", mode + ".elf")
    serial = image.with_suffix(".serial")
    link = tmp / mode
    hmp = tmp / (mode + "-hmp")
    cmd = ["qemu-system-sh4eb", "-M", "classpad,usbbridge=bridge",
           "-chardev", f"socket,id=bridge,path={link},server=on,wait=off",
           "-kernel", str(image), "-display", "none", "-monitor", f"unix:{hmp},server=on,wait=off",
           "-serial", "stdio"]
    with serial.open("wb") as stream:
        proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=stream)
    control = socket.socket(socket.AF_UNIX)

    def wait(marker):
        deadline = time.monotonic() + 8
        while proc.poll() is None and time.monotonic() < deadline:
            if serial.exists() and marker in serial.read_bytes():
                return
            time.sleep(.02)
        raise RuntimeError(f"{mode}: missing {marker}, got {serial.read_bytes()[:500]}")

    def monitor(command):
        control.sendall((command + "\n").encode())

    try:
        wait(b"cITRON " + mode.upper().encode())
        wait(b"\nREADY\n")
        control.connect(str(hmp))
        proc.stdin.write(b"Z9")
        proc.stdin.flush()
        wait(b"Z9")
        monitor("sendkey 1 200")
        wait(b"KEY 1")
        monitor("mouse_button 1")
        wait(b"PEN ")
        monitor("mouse_button 0")
        monitor(f"screendump build/{mode}.ppm")
        with socket.socket(socket.AF_UNIX) as usb, image.with_suffix(".usb").open("w") as log:
            usb.settimeout(4)
            usb.connect(str(link))
            bridge = Bridge(usb, log)
            bridge.send(1)
            time.sleep(.1)
            bridge.send(2, struct.pack("<BBHHH", 0x80, 0, 0, 0, 2))
            time.sleep(.1)
            bridge.send(4, struct.pack(">BH", 0, 64))
            bridge.expect(0x81, b"\0\0")
            bridge.expect(0x83)
            bridge.send(2, struct.pack("<BBHHH", 0x40, 1, ord("@"), 0, 0))
            wait(b"@")
        header, pixels = image.with_suffix(".ppm").read_bytes().split(b"255\n", 1)
        assert header.split() == [b"P6", b"320", b"528"]
        assert len(pixels) == 320 * 528 * 3
        background = pixels[:3]
        def ink(x, y):
            i = (320 * y + x) * 3
            return pixels[i:i+3] != background
        # First row of C in the title and Z from the SCIF.
        assert [ink(x, 2) for x in range(5)] == [False, True, True, True, False]
        assert all(ink(x, 14) for x in range(5))
        print(mode, serial.read_bytes())
    finally:
        control.close()
        proc.terminate()
        proc.wait(timeout=5)


with tempfile.TemporaryDirectory() as d:
    failures = []
    for mode in ("bare", "hh3"):
        try:
            boot(mode, Path(d))
        except Exception as error:
            failures.append((mode, repr(error)))
    if failures:
        sys.exit(str(failures))
