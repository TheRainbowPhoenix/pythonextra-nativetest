#!/usr/bin/env python3
"""Launch real ExQlem, capture serial/QMP evidence, fail unless guest lists fixture."""
import argparse
import json
import hashlib
import struct
from pathlib import Path
import socket
import subprocess
import time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--qemu",type=Path,required=True)
    p.add_argument("--kernel",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--machine",default="classpad,vram=0x0c000000")
    p.add_argument("--timeout",type=float,default=25)
    p.add_argument("--expect",default="hello.py")
    p.add_argument("--expect-nested",default="apps/nested.py")
    p.add_argument("--expect-size",type=int,default=47)
    a=p.parse_args()
    out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
    sock=out/"qmp.sock"
    serial=out/"serial.log"
    command=[str(a.qemu.resolve()),"-M",a.machine,"-kernel",str(a.kernel.resolve()),
             "-display","none","-monitor","none","-serial","file:"+str(serial),
             "-qmp","unix:"+str(sock)+",server=on,wait=off","-no-reboot",
             "-d","guest_errors,unimp","-D",str(out/"qemu.log")]
    status="not_started";log="";qmp_errors=[]
    def complete(log):
        exact="PE: File_FindFirst \\fls0\\"+a.expect+"\nPE: File_FindEntry "+a.expect+"\nPE: File_FindSize "+f"{a.expect_size:08x}"+"\nPE: File_FindClose"
        return ("PE: File_FindEntry "+a.expect_nested+"\n" in log and exact in log and "PE: FAULT" not in log)
    with (out/"stderr.log").open("wb") as err:
        proc=subprocess.Popen(command,stdout=err,stderr=err)
        try:
            deadline=time.monotonic()+a.timeout
            while time.monotonic()<deadline and proc.poll() is None:
                log=serial.read_text(errors="replace") if serial.exists() else ""
                if "PE: FAULT" in log or "PE: APP_RETURN" in log or "PE: invalid" in log:break
                if complete(log):
                    time.sleep(.5);break
                time.sleep(.1)
            log=serial.read_text(errors="replace") if serial.exists() else ""
            status="listed" if complete(log) else "booted" if "PE: ABI_READY" in log else "failed"
            if proc.poll() is None and sock.exists():
                try:
                    with socket.socket(socket.AF_UNIX) as s:
                        s.settimeout(3);s.connect(str(sock));f=s.makefile("rwb")
                        greeting=json.loads(f.readline());assert "QMP" in greeting
                        def qmp(name,args=None):
                            f.write(json.dumps({"execute":name,"arguments":args or {}}).encode()+b"\n");f.flush()
                            while True:
                                res=json.loads(f.readline())
                                if "return" in res or "error" in res:return res
                        qmp("qmp_capabilities");qmp("stop")
                        vram=out/"vram.rgb565be"
                        for filename,request in [
                          ("registers.json",("human-monitor-command",{"command-line":"info registers"})),
                          ("vram-result.json",("human-monitor-command",{"command-line":f'pmemsave 0x0c000000 337920 "{vram}"'})),
                          ("screen-result.json",("screendump",{"filename":str(out/"screen.ppm")}))]:
                            result=qmp(*request);(out/filename).write_text(json.dumps(result,indent=2))
                except Exception as exc:qmp_errors.append(str(exc))
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=3)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
    # Raw VRAM is the actual ClassPad-shaped framebuffer, not the EX-word LCD.
    vram=out/"vram.rgb565be"
    frame={}
    if vram.is_file():
        data=vram.read_bytes()
        if len(data)==320*528*2:
            colors=set()
            rgb=bytearray()
            for (p,) in struct.iter_unpack(">H",data):
                colors.add(p)
                rgb.extend(((p>>11)*255//31,((p>>5)&63)*255//63,(p&31)*255//31))
            (out/"vram.ppm").write_bytes(b"P6\n320 528\n255\n"+rgb)
            frame={"sha256":hashlib.sha256(data).hexdigest(),"colors":len(colors),"bytes":len(data)}
    if status=="listed" and frame.get("colors",0)<2:status="missing_menu_pixels"
    report={"framebuffer":frame,"status":status,"boot": "PE: BOOT SH4BE" in log,"abi_ready":"PE: ABI_READY" in log,
            "listed_fixture":complete(log),"serial":log,"qmp_errors":qmp_errors,"command":command}
    (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))
    return 0 if status=="listed" else 1
if __name__=="__main__":raise SystemExit(main())
