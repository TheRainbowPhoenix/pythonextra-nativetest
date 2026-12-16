"""Drive ExQlem peripherals from outside the guest, checking serial and SH INTEVT."""
from pathlib import Path
import re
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


def run(qemu, elf, tmp):
    serial = elf.with_suffix(".serial")
    link = tmp / "usb"
    irq = tmp / "interrupts"
    cmd = [qemu, "-M", "classpad,scif-strict=on,usbbridge=bridge",
           "-chardev", f"socket,id=bridge,path={link},server=on,wait=off",
           "-kernel", str(elf), "-display", "none", "-monitor", "none",
           "-serial", "stdio", "-d", "int", "-D", str(irq)]
    with serial.open("wb") as stream:
        proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=stream)

    def wait(marker):
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline and proc.poll() is None:
            output = serial.read_text(errors="replace")
            if "FAIL" in output or "!" in output:
                break
            if marker in output.rpartition("\n")[0]:
                return
            time.sleep(.01)
        raise RuntimeError(f"missing {marker!r}\n{serial.read_bytes()!r}")

    try:
        wait("CMT compare")
        wait("TMU2 underflow")
        wait("SCIF TX empty")
        proc.stdin.write(b"Z!")
        proc.stdin.flush()
        wait("SCIF RX=005a")
        wait("SCIF RX=0021")
        with socket.socket(socket.AF_UNIX) as usb, elf.with_suffix(".usb").open("w") as trace:
            bridge = Bridge(usb, trace)
            usb.settimeout(3)
            usb.connect(str(link))
            wait("USB attach")
            bridge.send(1)
            wait("USB state")
            bridge.send(2, struct.pack("<BBHHH", 0x80, 0, 0, 0, 2))
            wait("USB setup=0080")
            bridge.send(4, struct.pack(">BH", 0, 64))
            bridge.expect(0x81, b"\0\0")
            bridge.expect(0x83)
            bridge.send(2, struct.pack("<BBHHH", 0x40, 0xfe, 0, 0, 0))
            bridge.expect(0x82)
            wait("USB setup=fe40")
        wait("USB detach")
        wait("[alive]")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
    print(serial.read_text())
    events = re.findall(rb"exception (0x[0-9a-f]+) \[interrupt\]", irq.read_bytes())
    for code, low, high in [(0x400, 500, 5000), (0x440, 1, 1), (0xf00, 1, 1),
                            (0xa20, 5, 5), (0xc00, 2, 3)]:
        n = events.count(hex(code).encode())
        if not low <= n <= high:
            raise RuntimeError(f"unexpected INTEVT {code:#x} count {n}")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        run(sys.argv[1], Path(sys.argv[2]), Path(tmp))
