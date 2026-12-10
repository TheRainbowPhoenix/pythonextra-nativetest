#!/usr/bin/env python3
"""Boot a packed full QOAPlay ELF, select tone.qoa and capture native SCIF DMA."""
import argparse, hashlib, json, socket, subprocess, tempfile, time
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--qemu',required=True); p.add_argument('--kernel',required=True)
p.add_argument('--out',required=True); p.add_argument('--reference',type=Path)
p.add_argument('--target',type=int,default=370000)
p.add_argument('--timing',choices=['normal','aligned','deterministic'],default='normal',
               help='Aligned instruction timing protects guest refill deadlines under host load; not a wall-time throughput guarantee')
p.add_argument('--capture-timeout',type=float,default=30)
p.add_argument('--startup',type=float,default=2)
p.add_argument('--key-delay',type=float,default=.4)
a=p.parse_args(); d=Path(a.out).resolve(); d.mkdir(parents=True,exist_ok=True)
for n in ('serial.log','scif.bin','stderr.log'): (d/n).write_bytes(b'')
with tempfile.TemporaryDirectory(prefix='qoa-') as td:
    sock=Path(td)/'qmp.sock'
    cmd=[str(Path(a.qemu).resolve()),'-M','classpad,vram=0x0c000000',
         '-kernel',str(Path(a.kernel).resolve()),'-display','none','-monitor','none',
         '-serial',f'file:{d}/serial.log','-serial',f'file:{d}/scif.bin',
         '-qmp',f'unix:{sock},server=on,wait=off','-no-reboot',
         '-d','int','-D',str(d/'interrupts.log')]
    if a.timing=='aligned': cmd+=['-icount','shift=4,align=on,sleep=on']
    elif a.timing=='deterministic': cmd+=['-icount','shift=0,align=off,sleep=off']
    (d/'command.json').write_text(json.dumps(cmd,indent=2))
    with (d/'stderr.log').open('w') as err:
        proc=subprocess.Popen(cmd,stderr=err)
        try:
            for _ in range(120):
                if proc.poll() is not None: raise RuntimeError('QEMU startup exit')
                try:
                    s=socket.socket(socket.AF_UNIX); s.settimeout(4); s.connect(str(sock)); break
                except OSError: s.close(); time.sleep(.05)
            else: raise RuntimeError('QMP startup timeout')
            f=s.makefile('rwb'); f.readline()
            def q(op,**args):
                f.write(json.dumps({'execute':op,'arguments':args}).encode()+b'\n'); f.flush()
                while True:
                    line=f.readline()
                    if not line: raise RuntimeError('QMP disconnected')
                    r=json.loads(line)
                    if 'error' in r: raise RuntimeError(r)
                    if 'return' in r: return r['return']
            def shot(name):
                q('screendump',filename=str(d/(name+'.ppm')))
            def key(name):
                for down in (True,False):
                    q('input-send-event',events=[{'type':'key','data':{'down':down,'key':{'type':'qcode','data':name}}}])
                    time.sleep(.2)
            q('qmp_capabilities'); time.sleep(a.startup); shot('startup')
            for i in range(3):
                key('ret'); time.sleep(a.key_delay); shot('step%02d'%i)
            deadline=time.monotonic()+a.capture_timeout
            while (d/'scif.bin').stat().st_size<a.target and time.monotonic()<deadline:
                if proc.poll() is not None: raise RuntimeError('QEMU exited during playback')
                time.sleep(.2)
            shot('final'); q('stop')
            (d/'registers.txt').write_text(q('human-monitor-command',**{'command-line':'info registers'}))
            f.close(); s.close()
        finally:
            proc.terminate(); proc.wait(timeout=5)
raw=(d/'scif.bin').read_bytes()
result={'bytes':len(raw),'sha256':hashlib.sha256(raw).hexdigest(),
        'target_reached':len(raw)>=a.target}
if a.reference:
    ref=a.reference.read_bytes()
    result['reference_bytes']=len(ref)
    result['prefix_matches']=raw[:len(ref)]==ref
(d/'result.json').write_text(json.dumps(result,indent=2))
print(json.dumps(result,indent=2))
raise SystemExit(0 if result['target_reached'] and result.get('prefix_matches',True) else 1)
