import subprocess,socket,time,json,os,pathlib
out=pathlib.Path('/mnt/data/peg-cpp'); path='/tmp/peg-cpp-qmp'; pathlib.Path(path).unlink(missing_ok=True)
q='/tmp/exqlem-local/bin/qemu-system-sh4eb'; elf='/tmp/peg-build/build/pegcpp.elf'; log=out/'serial.txt';log.write_text('')
p=subprocess.Popen([q,'-M','classpad','-kernel',elf,'-display','none','-monitor','none','-serial',f'file:{log}','-qmp',f'unix:{path},server=on,wait=off','-no-reboot'],env=dict(os.environ,LD_LIBRARY_PATH='/tmp/exqlem-libs/lib'),stderr=open(out/'qemu.log','w'))
try:
 for _ in range(100):
  if pathlib.Path(path).exists():break
  time.sleep(.025)
 s=socket.socket(socket.AF_UNIX);s.settimeout(4);s.connect(path);f=s.makefile('rwb');f.readline()
 def call(e,a={}):
  f.write((json.dumps({'execute':e,'arguments':a})+'\n').encode());f.flush()
  while True:
   m=json.loads(f.readline())
   if 'error'in m:raise RuntimeError(m)
   if 'return'in m:return m['return']
 call('qmp_capabilities');time.sleep(2)
 print(log.read_text());call('stop');print(call('human-monitor-command',{'command-line':'info registers'}));call('screendump',{'filename':str(out/'desktop.ppm')});call('cont');
 def pen(x,y,down,button=True):
  ev=[{'type':'abs','data':{'axis':'x','value':(x*32768+319)//320}},{'type':'abs','data':{'axis':'y','value':(y*32768+527)//528}}]
  if button:ev.append({'type':'btn','data':{'button':'left','down':down}})
  call('input-send-event',{'events':ev});time.sleep(.25)
 if 'PEG C++ ready' in log.read_text():
  pen(45,221,True);pen(45,221,False);call('send-key',{'keys':[{'type':'qcode','data':'1'}],'hold-time':100});time.sleep(.5);call('screendump',{'filename':str(out/'edit.ppm')});pen(70,24,True);pen(84,58,True,False);pen(84,58,False);time.sleep(.5);call('screendump',{'filename':str(out/'dragged.ppm')})
 print(log.read_text());call('quit')
finally:
 if p.poll() is None:p.terminate()
 p.wait(timeout=5)
