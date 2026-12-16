"""Exercise the guest PEG-style desktop via ExQlem's real LCD controller."""
import argparse
import json
from pathlib import Path
import socket
import subprocess
import tempfile
import time

W, H = 320, 528

def rgb(r, g, b):
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))

TITLE = rgb(4,25,30)
INACTIVE = rgb(13,26,29)
DESKTOP = rgb(5,23,24)
ACCENT = rgb(3,45,28)

def test(qemu, elf, out, direct=False):
    out.mkdir(parents=True, exist_ok=True)
    serial = out / "serial.txt"
    serial.write_bytes(b"")
    with tempfile.TemporaryDirectory() as tmp:
        path = str(Path(tmp) / "qmp")
        machine = "classpad,vram=0x0c000000" if direct else "classpad"
        proc = subprocess.Popen([qemu, "-M", machine, "-kernel", str(elf),
                                 "-display", "none", "-monitor", "none",
                                 "-serial", "file:" + str(serial),
                                 "-qmp", f"unix:{path},server=on,wait=off"],
                                stdout=subprocess.DEVNULL)
        try:
            until = time.monotonic() + 20
            while not Path(path).exists():
                if time.monotonic() > until or proc.poll() is not None:
                    raise RuntimeError("QMP unavailable")
                time.sleep(.025)
            with socket.socket(socket.AF_UNIX) as sock:
                sock.settimeout(15)
                sock.connect(path)
                f = sock.makefile("rwb")
                f.readline()
                def call(name, args=None):
                    f.write((json.dumps({"execute": name, "arguments": args or {}})+"\n").encode())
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
                def wait_log(fragment, count=1):
                    end=time.monotonic()+15
                    while time.monotonic()<end:
                        log=serial.read_text(errors="replace")
                        if "FAIL" in log or "!" in log or proc.poll() is not None:
                            raise RuntimeError(log)
                        if log.count(fragment)>=count:
                            return
                        time.sleep(.02)
                    raise RuntimeError(f"missing {fragment!r}: {log}")
                def screenshot(name, samples):
                    frame=out/(name+".ppm")
                    call("stop")
                    call("screendump", {"filename": str(frame.resolve())})
                    call("cont")
                    head,pixels=frame.read_bytes().split(b"255\n",1)
                    assert head.split()==[b"P6",b"320",b"528"] and len(pixels)==W*H*3
                    for x,y,color in samples:
                        i=(y*W+x)*3
                        assert tuple(pixels[i:i+3])==color,(name,x,y,tuple(pixels[i:i+3]),color)
                    print(machine,name,"PASS",flush=True)
                def pen(x,y,down,button=True):
                    ev=[{"type":"abs","data":{"axis":"x","value":(x*32768+W-1)//W}},
                        {"type":"abs","data":{"axis":"y","value":(y*32768+H-1)//H}}]
                    if button:
                        ev.append({"type":"btn","data":{"button":"left","down":down}})
                    call("input-send-event",{"events":ev})
                wait_log("6 standby")
                screenshot("01-desktop",[(200,115,INACTIVE),(265,254,TITLE),(3,100,DESKTOP)])
                call("send-key",{"keys":[{"type":"qcode","data":"1"}],"hold-time":100})
                wait_log("8 key up 0031")
                screenshot("02-key-focus",[(200,115,TITLE),(265,254,INACTIVE)])
                pen(255,500,True)
                wait_log("8 pen down")
                pen(255,500,False)
                wait_log("8 pen up")
                screenshot("03-about",[(230,166,TITLE),(265,254,rgb(31,63,31))])
                pen(135,167,True)
                wait_log("8 pen down",2)
                pen(160,207,True,False)
                wait_log("8 pen down",3)
                pen(160,207,False)
                wait_log("8 pen up",2)
                screenshot("04-dragged",[(275,206,TITLE),(250,166,DESKTOP)])
                pen(282,210,True)
                wait_log("8 pen down",4)
                pen(282,210,False)
                wait_log("8 pen up",3)
                screenshot("05-closed",[(200,115,TITLE),(265,254,INACTIVE)])
                call("quit")
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("qemu")
    p.add_argument("elf",type=Path)
    p.add_argument("--out",type=Path,default=Path("build/peg"))
    args=p.parse_args()
    test(args.qemu,args.elf,args.out/"panel")
    test(args.qemu,args.elf,args.out/"vram",direct=True)
