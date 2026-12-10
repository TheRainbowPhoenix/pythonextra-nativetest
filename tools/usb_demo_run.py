#!/usr/bin/env python3
"""Exercise the pinned USB_test HH3 with actual QMP input and USB bridge frames."""
import argparse, json, socket, struct, subprocess, tempfile, time
from pathlib import Path
from app_run import QMP

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--qemu",required=True)
    p.add_argument("--kernel",required=True)
    p.add_argument("--symbols",type=Path,required=True,help="sh-elf-nm -n debug.elf")
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
    symbols={x[2]:int(x[0],16) for line in a.symbols.read_text().splitlines()
             if len(x:=line.split())==3 and all(c in "0123456789abcdefABCDEF" for c in x[0])}
    read_addr=symbols["_read_buffer"]
    status_addr=next(v for k,v in symbols.items() if k.startswith("_status_buf"))
    report={"checks":{}}
    with tempfile.TemporaryDirectory(prefix="hh3-usb-") as td:
        qpath=Path(td)/"qmp.sock"
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        args=[str(Path(a.qemu).resolve()),"-M","classpad,vram=0x0c000000,usbbridge=usb0",
              "-kernel",str(Path(a.kernel).resolve()),"-display","none","-monitor","none",
              "-serial",f"file:{out}/serial.log","-qmp",f"unix:{qpath},server=on,wait=off",
              "-chardev",f"socket,id=usb0,host=127.0.0.1,port={port},server=on,wait=off",
              "-no-reboot","-d","int","-D",str(out/"interrupts.log")]
        q=h=None
        with (out/"stderr.log").open("w") as err:
            proc=subprocess.Popen(args,stderr=err)
            try:
                q=QMP(qpath,proc)
                h=socket.create_connection(("127.0.0.1",port),timeout=4)
                h.settimeout(4)
                def shot(label):
                    q.call("screendump",filename=str(out/(label+".ppm")))
                def tap(x,y):
                    q.call("input-send-event",events=[
                        {"type":"abs","data":{"axis":"x","value":round(x*32767/319)}},
                        {"type":"abs","data":{"axis":"y","value":round(y*32767/527)}},
                        {"type":"btn","data":{"button":"left","down":True}}])
                    time.sleep(.25)
                    q.call("input-send-event",events=[{"type":"btn","data":{"button":"left","down":False}}])
                    time.sleep(.5)
                def send(t,data=b""):
                    h.sendall(bytes([t])+struct.pack(">H",len(data))+data)
                def exact(n):
                    data=b""
                    while len(data)<n:
                        b=h.recv(n-len(data))
                        if not b:raise RuntimeError("USB bridge disconnected")
                        data+=b
                    return data
                def recv():
                    t,n=struct.unpack(">BH",exact(3));b=exact(n)
                    if not b:raise RuntimeError("empty bridge frame")
                    return t,b[0],b[1:]
                def ctrl(bm,req,val=0,n=0):
                    send(2,struct.pack("<BBHHH",bm,req,val,0,n));data=b"";ack=False
                    if bm&0x80 and n:
                        while len(data)<n:
                            send(4,struct.pack(">BH",0,64))
                            t,e,b=recv()
                            if t==0x82:raise RuntimeError("control stall")
                            if t==0x83:ack=True;break
                            if t!=0x81 or e!=0:raise RuntimeError("unexpected control response")
                            data+=b
                            if len(b)<64:break
                    if not ack:
                        t,e,b=recv()
                        if (t,e)!=(0x83,0):raise RuntimeError("missing control ACK")
                    return data[:n]
                def mem(name,addr,n):
                    path=out/name
                    q.call("pmemsave",val=addr&0x1fffffff,size=n,filename=str(path))
                    return path.read_bytes()
                def status(name):
                    return mem(name,status_addr,64).split(b"\0",1)[0].decode(errors="replace")
                def receive_in():
                    t,e,b=recv()
                    if (t,e)!=(0x81,1):raise RuntimeError("unexpected bulk response")
                    return b
                # Coordinates are for the pinned USB_test revision and 320x528 ClassPad layout.
                time.sleep(3);shot("startup")
                tap(208,508);shot("usb-tab")
                tap(103,110);time.sleep(.6);shot("opened")
                report["open_status"]=status("open-status.bin")
                report["checks"]["open"]=report["open_status"]=="usb_open: 0"
                send(1);time.sleep(.15);ctrl(0,5,7)
                dev=ctrl(0x80,6,0x100,18);cfg=ctrl(0x80,6,0x200,255)
                report["device"]=dev.hex();report["config"]=cfg.hex()
                report["checks"]["device"]=len(dev)==18 and dev[8:10]==b"\xcf\x07"
                report["checks"]["config"]=len(cfg)==32 and b"\x07\x05\x81\x02" in cfg and b"\x07\x05\x02\x02" in cfg
                ctrl(0,9,1);report["checks"]["configured"]=True
                expected=bytes.fromhex("000100000d000000000800006a75737475690000000000000000000074657874000000000000000000000000")+b"Hello JustUI!"
                for x,y in [(104,224),(103,300),(206,262)]:tap(x,y)
                send(4,struct.pack(">BH",1,512));data=receive_in()
                report["async_in"]=data.hex();report["checks"]["async_in"]=data==expected
                shot("async-sent")
                tap(205,338)
                payload=b"HOST TO CLASSPAD "+b"A"*47
                send(3,b"\x02"+payload);time.sleep(1)
                shot("received")
                received=mem("received.bin",read_addr,64)
                report["received"]=received.hex()
                report["read_status"]=status("read-status.bin")
                report["checks"]["bulk_out"]=received==payload[:63]+b"\0" and report["read_status"].startswith("Read 64: HOST TO CLASSPAD")
                for x,y in [(206,110),(205,186)]:tap(x,y)
                send(4,struct.pack(">BH",1,512));tap(206,300)
                data=receive_in();report["sync_in"]=data.hex()
                report["checks"]["sync_in"]=data==expected
                shot("sync-sent")
                report["checks"]["alive"]=proc.poll() is None
                report["passed"]=all(report["checks"].values())
            except Exception as e:
                report["error"]=repr(e);report["passed"]=False
            finally:
                report["qemu_exit_before_cleanup"]=proc.poll()
                if h:h.close()
                if q:q.close()
                proc.terminate()
                try:proc.wait(timeout=5)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
                (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))
    return 0 if report["passed"] else 1

if __name__=="__main__":raise SystemExit(main())
