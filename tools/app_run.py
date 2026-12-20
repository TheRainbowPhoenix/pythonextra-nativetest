#!/usr/bin/env python3
"""Generic native HH3 runner. App-specific checks must be requested explicitly."""
import argparse, json, os, re, socket, subprocess, time
from pathlib import Path

class QMP:
    def __init__(self, path, process):
        for _ in range(100):
            if process.poll() is not None:
                raise RuntimeError("QEMU exited during startup")
            try:
                self.sock = socket.socket(socket.AF_UNIX)
                self.sock.settimeout(4)
                self.sock.connect(str(path))
                break
            except OSError:
                self.sock.close()
                time.sleep(.05)
        else:
            raise RuntimeError("QMP connection timed out")
        self.stream = self.sock.makefile("rwb")
        json.loads(self.stream.readline())
        self.call("qmp_capabilities")

    def call(self, cmd, **args):
        self.stream.write(json.dumps({"execute":cmd,"arguments":args}).encode()+b"\n")
        self.stream.flush()
        while True:
            data=self.stream.readline()
            if not data:raise RuntimeError("QMP disconnected")
            r=json.loads(data)
            if "error" in r:raise RuntimeError(f"{cmd}: {r['error']}")
            if "return" in r:return r["return"]

    def close(self):
        self.stream.close()
        self.sock.close()

def pixels(path):
    data=path.read_bytes()
    m=re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s",data)
    if not m or (int(m[1]),int(m[2]))!=(320,528):
        raise ValueError("expected 320x528 RGB PPM")
    raw=data[m.end():]
    if len(raw)!=320*528*3:raise ValueError("short framebuffer")
    return raw

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--qemu",required=True);p.add_argument("--kernel",required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--action",action="append",default=[],help="wait:seconds, key:qcode, tap:x:y, shot:label")
    p.add_argument("--startup",type=float,default=3)
    p.add_argument("--expect-log",action="append",default=[])
    p.add_argument("--expect-return",type=lambda x:int(x,0))
    p.add_argument("--require-screen-change",action="store_true")
    p.add_argument("--require-render",action="store_true")
    a=p.parse_args()
    out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
    log=out/"serial.log";log.write_bytes(b"")
    sock=out/"qmp.sock";sock.unlink(missing_ok=True)
    cmd=[str(Path(a.qemu).resolve()),"-M","classpad,vram=0x0c000000",
         "-kernel",str(Path(a.kernel).resolve()),"-display","none","-monitor","none",
         "-serial",f"file:{log}","-qmp",f"unix:{sock},server=on,wait=off","-no-reboot"]
    report={"actions":a.action,"assertions":{},"kernel":str(Path(a.kernel).resolve())}
    q=None
    with (out/"stderr.log").open("w") as err:
        proc=subprocess.Popen(cmd,stderr=err)
        def shot(name):
            path=out/(name+".ppm")
            q.call("screendump",filename=str(path))
            return pixels(path)
        try:
            q=QMP(sock,proc)
            time.sleep(a.startup)
            first=shot("startup")
            for i,action in enumerate(a.action):
                fields=action.split(":")
                kind=fields[0]
                if kind=="wait" and len(fields)==2:
                    t=float(fields[1])
                    if not 0<=t<=60:raise ValueError("invalid wait")
                    time.sleep(t)
                elif kind=="key" and len(fields)==2:
                    for down in (True,False):
                        q.call("input-send-event",events=[{"type":"key","data":{"down":down,"key":{"type":"qcode","data":fields[1]}}}])
                        time.sleep(.2)
                elif kind=="sendkey" and len(fields)==2:
                    # ExQlem's native PVOS keyboard tests use QMP send-key,
                    # which drives both press and release via its KIU timer.
                    q.call("send-key",keys=[{"type":"qcode","data":fields[1]}],**{"hold-time":100})
                    time.sleep(.5)
                elif kind=="tap" and len(fields)==3:
                    x,y=map(int,fields[1:])
                    if not 0<=x<320 or not 0<=y<528:raise ValueError("tap outside screen")
                    q.call("input-send-event",events=[{"type":"abs","data":{"axis":"x","value":round(x*32767/319)}},{"type":"abs","data":{"axis":"y","value":round(y*32767/527)}},{"type":"btn","data":{"button":"left","down":True}}])
                    time.sleep(.25)
                    q.call("input-send-event",events=[{"type":"btn","data":{"button":"left","down":False}}])
                    time.sleep(.25)
                elif kind=="drag" and len(fields)==5:
                    x0,y0,x1,y1=map(int,fields[1:])
                    if not all(0<=x<320 and 0<=y<528 for x,y in ((x0,y0),(x1,y1))):
                        raise ValueError("drag outside screen")
                    def move(x,y,down=None):
                        ev=[{"type":"abs","data":{"axis":"x","value":round(x*32767/319)}},
                            {"type":"abs","data":{"axis":"y","value":round(y*32767/527)}}]
                        if down is not None:
                            ev.append({"type":"btn","data":{"button":"left","down":down}})
                        q.call("input-send-event",events=ev)
                    move(x0,y0,True)
                    time.sleep(.2)
                    for n in range(1,7):
                        move(round(x0+(x1-x0)*n/6),round(y0+(y1-y0)*n/6))
                        time.sleep(.18)
                    move(x1,y1,False)
                    time.sleep(.25)
                elif kind=="shot" and len(fields)==2 and re.fullmatch(r"[a-zA-Z0-9_-]+",fields[1]):
                    shot(f"{i:02d}-{fields[1]}")
                else:raise ValueError(f"invalid action {action}")
                shot(f"step-{i:02d}")
            q.call("stop")
            final=shot("final")
            (out/"registers.txt").write_text(q.call("human-monitor-command",**{"command-line":"info registers"}))
            serial=log.read_text(errors="replace").replace("\r","")
            checks=report["assertions"]
            checks["abi_ready"]="PE: ABI_READY" in serial
            checks["no_firmware_fault"]="PE: FAULT" not in serial
            checks["no_readonly_denial"]="read-only filesystem operation denied" not in serial
            for needle in a.expect_log:checks["log:"+needle]=needle in serial
            if a.expect_return is not None:
                checks["return"]=f"PE: APP_RETURN {a.expect_return&0xffffffff:08x}" in serial
            if a.require_screen_change:checks["screen_changed"]=first!=final
            if a.require_render:checks["nonuniform_screen"]=any(final[i:i+3]!=final[:3] for i in range(3,len(final),3))
            report["passed"]=all(checks.values())
        except Exception as e:
            report["error"]=str(e);report["passed"]=False
        finally:
            if q:q.close()
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
            sock.unlink(missing_ok=True)
            (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))
    return 0 if report["passed"] else 1

if __name__=="__main__":raise SystemExit(main())
