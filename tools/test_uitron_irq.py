"""Drive ExQlem peripherals from outside the guest, checking serial and SH INTEVT."""
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import tempfile
import time


def packet(sock, kind, data=b""):
    sock.sendall(struct.pack(">BH", kind, len(data)) + data)


def expect(sock, kind, data=b""):
    want = struct.pack(">BHB", kind, len(data) + 1, 0) + data
    got = sock.recv(len(want), socket.MSG_WAITALL)
    if want != got:
        raise RuntimeError(f"USB expected {want!r}, received {got!r}")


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
        with socket.socket(socket.AF_UNIX) as usb:
            usb.settimeout(3)
            usb.connect(str(link))
            wait("USB attach")
            packet(usb, 1)
            wait("USB state")
            packet(usb, 2, struct.pack("<BBHHH", 0x80, 0, 0, 0, 2))
            wait("USB setup=0080")
            packet(usb, 4, struct.pack(">BH", 0, 64))
            expect(usb, 0x81, b"\0\0")
            expect(usb, 0x83)
            packet(usb, 2, struct.pack("<BBHHH", 0x40, 0xfe, 0, 0, 0))
            expect(usb, 0x82)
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
