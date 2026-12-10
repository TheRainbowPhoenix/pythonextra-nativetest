#!/usr/bin/env python3
"""Compare the native QOAPlayDSP HH3's entire stream against a host oracle."""
import argparse, ctypes as C, hashlib, json, os, struct, subprocess, tempfile, time
from pathlib import Path
from app_run import QMP
from qoa_model import tc, sigma

N=44100
MODES=[("TcPredictive",[0x2000],tc),
       ("SigmaDelta",[0x20000000,0],sigma),
       ("SigmaDelta2",[0x20000000,0,0],lambda s,k,x:sigma(s,k,x,True))]

class Desc(C.Structure):
    _fields_=[("channels",C.c_uint),("rate",C.c_uint),("samples",C.c_uint),
              ("lms",C.c_int*(8*8))]

def reference(source, tone, out):
    libpath=out/"libqoa.so"
    subprocess.run(["cc","-shared","-fPIC","-O2","-I",str(source/"src/include"),
                    str(source/"src/qoa.c"),"-o",str(libpath)],check=True)
    lib=C.CDLL(str(libpath))
    lib.qoa_decode.argtypes=[C.c_void_p,C.c_int,C.POINTER(Desc)]
    lib.qoa_decode.restype=C.POINTER(C.c_int16)
    raw=tone.read_bytes()
    desc=Desc()
    data=lib.qoa_decode(raw,len(raw),C.byref(desc))
    if not data or (desc.channels,desc.rate,desc.samples)!=(1,22050,N):
        raise ValueError("unexpected QOA fixture metadata")
    pcm=list(data[:N])
    libc=C.CDLL(None)
    libc.free.argtypes=[C.c_void_p]
    libc.free(data)
    tray=[(((2*s*0x6000)>>16)&0xffff)^0x8000 for s in pcm]
    decoded=struct.pack(">%dh"%N,*pcm)
    traybytes=struct.pack(">%dH"%N,*tray)
    (out/"decoded.bin").write_bytes(decoded)
    (out/"tray.bin").write_bytes(traybytes)
    for name,state,fn in MODES:
        words=[]
        for value in tray:
            for _ in range(2):
                v,state=fn(state,[29858,2910],value)
                words.append(v)
        payload=struct.pack(">%dI"%(N*2),*words)
        final=struct.pack(">III",*[x&0xffffffff for x in state],*[0]*(3-len(state)))
        (out/(name+".bin")).write_bytes(payload)
        (out/(name+".state")).write_bytes(final)

def compare(actual,expected,width):
    if len(actual)!=len(expected):
        raise ValueError("capture size mismatch")
    diff=[i for i in range(0,len(actual),width) if actual[i:i+width]!=expected[i:i+width]]
    info={"elements":len(actual)//width,"mismatches":len(diff),
          "sha256":hashlib.sha256(actual).hexdigest()}
    if diff:
        i=diff[0]
        info.update(first_mismatch=i//width,actual=actual[i:i+width].hex(),expected=expected[i:i+width].hex())
    return info

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("qemu","firmware","artifact","source","out"):
        p.add_argument("--"+name,type=Path,required=True)
    a=p.parse_args()
    qemu,fw,artifact,source,out=(getattr(a,k).resolve() for k in ("qemu","firmware","artifact","source","out"))
    out.mkdir(parents=True,exist_ok=True)
    ref=out/"reference";ref.mkdir(exist_ok=True)
    reference(source,artifact/"root/tone.qoa",ref)
    kernel=out/"boot.elf"
    subprocess.run(["python3",str(Path(__file__).with_name("pack.py")),
                    "--firmware",str(fw),"--hh3",str(artifact/"QOAPlayDSP.hh3"),
                    "--root",str(artifact/"root"),"--out",str(kernel)],check=True)
    symbols={x[2]:int(x[0],16) for line in (artifact/"symbols.txt").read_text().splitlines()
             if len(x:=line.split())==3 and all(c in "0123456789abcdefABCDEF" for c in x[0])}
    report={}
    for i,(name,_,_) in enumerate(MODES,1):
        e=out/name;e.mkdir(exist_ok=True)
        log=e/"serial.log";log.write_bytes(b"")
        with tempfile.TemporaryDirectory(prefix="qoa-dsp-") as td, (e/"stderr.log").open("w") as err:
            sock=Path(td)/"qmp.sock"
            proc=subprocess.Popen([str(qemu),"-M","classpad,vram=0x0c000000",
                "-kernel",str(kernel),"-display","none","-monitor","none",
                "-serial",f"file:{log}","-qmp",f"unix:{sock},server=on,wait=off","-no-reboot"],stderr=err)
            q=None;data={}
            try:
                q=QMP(sock,proc)
                deadline=time.monotonic()+15
                while "QOA: decoded 44100 mono samples" not in log.read_text(errors="replace"):
                    if time.monotonic()>deadline or proc.poll() is not None:
                        raise RuntimeError("guest did not decode fixture")
                    time.sleep(.1)
                time.sleep(.3)
                q.call("screendump",filename=str(e/"startup.ppm"))
                for down in (True,False):
                    q.call("input-send-event",events=[{"type":"key","data":{"down":down,
                        "key":{"type":"qcode","data":str(i)}}}])
                    time.sleep(.18)
                deadline=time.monotonic()+25
                while time.monotonic()<deadline and proc.poll() is None:
                    text=log.read_text(errors="replace")
                    if "PE: APP_RETURN" in text or "PE: FAULT" in text:break
                    time.sleep(.1)
                q.call("screendump",filename=str(e/"final.ppm"))
                q.call("stop")
                (e/"registers.txt").write_text(q.call("human-monitor-command",**{"command-line":"info registers"}))
                def dump(sym,n,filename,indirect=False):
                    addr=symbols[sym]
                    if indirect:
                        ptr=e/(filename+".ptr")
                        q.call("pmemsave",val=addr&0x1fffffff,size=4,filename=str(ptr))
                        addr=int.from_bytes(ptr.read_bytes(),"big")
                        if not 0x8c280000<=addr<=0x8ce80000-n:
                            raise ValueError(f"{sym}: capture outside heap")
                    dest=e/filename
                    q.call("pmemsave",val=addr&0x1fffffff,size=n,filename=str(dest))
                    return dest.read_bytes()
                for sym,n,filename,expected,width,indirect in [
                    ("_decoded_samples",N*2,"decoded.bin","decoded.bin",2,True),
                    ("_dsp_tray",N*2,"tray.bin","tray.bin",2,True),
                    ("_dsp_words",N*8,"words.bin",name+".bin",4,True),
                    ("_dsp_final_state",12,"state.bin",name+".state",4,False)]:
                    data[filename]=compare(dump(sym,n,filename,indirect),(ref/expected).read_bytes(),width)
                data["done"]=dump("_dsp_done",4,"done.bin").hex()
                data["app_return_zero"]="PE: APP_RETURN 00000000" in log.read_text(errors="replace")
                data["passed"]=data["done"]=="44535021" and data["app_return_zero"] and all(
                    data[k]["mismatches"]==0 for k in ("decoded.bin","tray.bin","words.bin","state.bin"))
            except Exception as ex:
                data["error"]=repr(ex);data["passed"]=False
            finally:
                if q:q.close()
                proc.terminate()
                try:proc.wait(timeout=5)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
                report[name]=data
                (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))
    return 0 if all(x["passed"] for x in report.values()) else 1

if __name__=="__main__":raise SystemExit(main())
