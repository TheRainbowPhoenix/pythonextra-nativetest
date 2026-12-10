// ExQlem SCIF audio bridge. No external runtime beyond Windows .NET Framework.
// Receives actual DMA bytes; never decodes the original QOA/WAV as audio.
using System;
using System.IO;
using System.Text;
using System.Net;
using System.Net.Sockets;
using System.Diagnostics;
using System.Threading;
using System.Runtime.InteropServices;
using System.Collections.Generic;

class ScifAudio {
    static uint BE(byte[] b,int i) {return ((uint)b[i]<<24)|((uint)b[i+1]<<16)|((uint)b[i+2]<<8)|b[i+3];}
    static void PutBE(byte[] b,int i,uint v){b[i]=(byte)(v>>24);b[i+1]=(byte)(v>>16);b[i+2]=(byte)(v>>8);b[i+3]=(byte)v;}
    static int Round(double v){return (int)Math.Round(v,MidpointRounding.AwayFromZero);}
    static int QoaRate(byte[] b) {
        if(b.Length<16 || BE(b,0)!=0x716f6166 || BE(b,4)==0)throw new Exception("Expected a nonempty mono QOA file.");
        int rate=(int)(BE(b,8)&0xffffff);
        if(b[8]!=1 || rate<8000 || rate>48000)throw new Exception("Use mono QOA at 8–48 kHz.");
        for(int p=8;p<b.Length;) {
            if(b.Length-p<8 || b[p]!=1 || (BE(b,p)&0xffffff)!=rate)throw new Exception("QOA frames must keep one channel and sample rate.");
            int n=(b[p+6]<<8)|b[p+7];
            if(n<24 || n>b.Length-p)throw new Exception("Invalid QOA frame size.");
            p+=n;
        }
        // QOAPlay's synthetic CPG profile: FLL=450, PLL=16, Pphi/8.
        // Match ExQlem's integer FLL/2 and SCIF divider behavior.
        int bps=rate*64,nbr=Round(29491200.0/(4*bps));
        if(nbr<1||nbr>256)throw new Exception("Unsupported QOA SCIF divider.");
        double flf=(double)bps*4*nbr*8/(16*32768);
        int f=Round(flf*2)<=2047?Round(flf*2)/2:Round(flf);
        return Round((32768.0*f*16/8)/(4*nbr*64));
    }
    static long ValidateWav(byte[] b) {
        if(b.Length<44 || b.Length>4*1024*1024 || Encoding.ASCII.GetString(b,0,4)!="RIFF" || Encoding.ASCII.GetString(b,8,4)!="WAVE")throw new Exception("Use PCM mono WAV, at most 4 MiB.");
        bool fmt=false; int rate=0,bits=0,dataBytes=0;
        for(int i=12;i+8<=b.Length;) {
            int n=BitConverter.ToInt32(b,i+4);
            if(n<0||n>b.Length-i-8)throw new Exception("Truncated WAV chunk.");
            string tag=Encoding.ASCII.GetString(b,i,4);
            if(tag=="fmt ") {
                if(n<16||BitConverter.ToUInt16(b,i+8)!=1||BitConverter.ToUInt16(b,i+10)!=1)throw new Exception("Use uncompressed mono PCM WAV.");
                rate=BitConverter.ToInt32(b,i+12);bits=BitConverter.ToUInt16(b,i+22);
                if(rate<4000||rate>48000||(bits!=8&&bits!=16))throw new Exception("WAV: 4–48 kHz, 8/16-bit mono only.");
                fmt=true;
            }
            if(tag=="data"&&n>0){if(dataBytes!=0)throw new Exception("Multiple WAV data chunks.");dataBytes=n;}
            i+=8+n+(n&1);
        }
        if(!fmt||dataBytes==0||dataBytes%(bits/8)!=0)throw new Exception("Missing or invalid WAV format/data.");
        return ((dataBytes/(bits/8))*28800L+rate-1)/rate;
    }
    static void Pack(string template,string dest,string name,byte[] media) {
        if(media.Length>25300992-152)throw new Exception("Media exceeds the fixture filesystem limit.");
        byte[] elf=File.ReadAllBytes(template),fs=new byte[152+media.Length];
        if(elf.Length<52||BE(elf,0)!=0x7f454c46||elf[4]!=1||elf[5]!=2)throw new Exception("Invalid boot template.");
        PutBE(fs,0,0x50454653);PutBE(fs,4,1);PutBE(fs,8,(uint)fs.Length);
        Encoding.ASCII.GetBytes(name).CopyTo(fs,12);
        PutBE(fs,144,(uint)media.Length);PutBE(fs,148,152);
        Buffer.BlockCopy(media,0,fs,152,media.Length);
        int ph=(int)BE(elf,28),count=(elf[44]<<8)|elf[45],size=(elf[42]<<8)|elf[43];
        if(ph<52||size!=32||count<1||count>128||ph+count*32>elf.Length)throw new Exception("Invalid ELF program table.");
        byte[] header=new byte[ph+count*32];Buffer.BlockCopy(elf,0,header,0,header.Length);
        using(var m=new MemoryStream()) {
            m.Write(header,0,header.Length);bool found=false;
            for(int i=0;i<count;i++) {
                int h=ph+i*32;
                if(BE(elf,h)!=1)throw new Exception("Unexpected non-loadable template segment.");
                int off=(int)BE(elf,h+4),n=(int)BE(elf,h+16);uint addr=BE(elf,h+8);
                if(off<0||n<0||off>elf.Length-n)throw new Exception("Invalid ELF segment.");
                while((m.Position&3)!=0)m.WriteByte(0);
                PutBE(header,h+4,(uint)m.Position);
                if(addr==0x82000000u) {
                    if(found)throw new Exception("Duplicate fixture segment.");
                    found=true;PutBE(header,h+16,(uint)fs.Length);PutBE(header,h+20,(uint)fs.Length);
                    m.Write(fs,0,fs.Length);
                } else m.Write(elf,off,n);
            }
            if(!found)throw new Exception("Missing fixture segment.");
            m.Position=0;m.Write(header,0,header.Length);File.WriteAllBytes(dest,m.ToArray());
        }
    }

    class Decoder {
        readonly bool lofi; readonly int[] pop=new int[256]; readonly byte[] ring=new byte[64];
        readonly double[,] weights=new double[64,256]; int pos,fill,skip; double prev,dc;
        public Decoder(bool lofiMode) {
            lofi=lofiMode;skip=lofi?4096:0;
            for(int i=0;i<256;i++){int v=i;while(v!=0){pop[i]+=v&1;v>>=1;}}
            for(int i=0;i<64;i++)ring[i]=0xaa;
            // 512-tap Hamming-windowed low-pass, normalized for 64:1 PDM decimation.
            double[] w=new double[512];double sum=0;double fc=0.42/64.0;
            for(int i=0;i<w.Length;i++){
                double x=i-(w.Length-1)/2.0;
                w[i]=Math.Sin(2*Math.PI*fc*x)/(Math.PI*x)*(0.54-0.46*Math.Cos(2*Math.PI*i/(w.Length-1)));
                sum+=w[i];
            }
            for(int j=0;j<64;j++)for(int v=0;v<256;v++)
                for(int bit=0;bit<8;bit++)weights[j,v]+=w[j*8+bit]/sum*(((v>>(7-bit))&1)*2-1);
        }
        public int Decode(byte[] b,int n,short[] pcm) {
            int count=0;
            for(int i=0;i<n;i++) {
                if(skip>0){skip--;continue;}
                ring[pos]=b[i];pos=(pos+1)&63;fill++;
                if(fill!=(lofi?64:8))continue;
                fill=0;double s=0;
                if(lofi) {
                    for(int j=0;j<64;j++)s+=pop[ring[j]];
                    s=(s-256)*128.0;
                } else {
                    for(int j=0;j<64;j++)s+=weights[j,ring[(pos+j)&63]];
                    s*=65536;
                }
                // Mild DC blocking, retains audible tone and removes idle offset.
                dc=s-prev+0.998*dc;prev=s;
                pcm[count++]=(short)Math.Max(-32768,Math.Min(32767,Round(dc)));
            }
            return count;
        }
    }

    [StructLayout(LayoutKind.Sequential,Pack=2)]
    struct WaveFormat {
        public ushort tag,channels;public uint rate,average;public ushort align,bits,extra;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct WaveHeader {
        public IntPtr data;public uint length,recorded;public UIntPtr user;
        public uint flags,loops;public IntPtr next;public UIntPtr reserved;
    }
    [DllImport("winmm.dll")]static extern uint waveOutOpen(out IntPtr h,uint device,ref WaveFormat fmt,IntPtr cb,IntPtr inst,uint flags);
    [DllImport("winmm.dll")]static extern uint waveOutPrepareHeader(IntPtr h,IntPtr header,uint size);
    [DllImport("winmm.dll")]static extern uint waveOutWrite(IntPtr h,IntPtr header,uint size);
    [DllImport("winmm.dll")]static extern uint waveOutUnprepareHeader(IntPtr h,IntPtr header,uint size);
    [DllImport("winmm.dll")]static extern uint waveOutReset(IntPtr h);
    [DllImport("winmm.dll")]static extern uint waveOutClose(IntPtr h);
    class Speaker : IDisposable {
        IntPtr handle;
        readonly int capacity=2048;
        readonly short[] pending=new short[2048];
        int used,next;
        readonly IntPtr[] headers=new IntPtr[6],data=new IntPtr[6];
        readonly bool[] busy=new bool[6];
        readonly uint hs=(uint)Marshal.SizeOf(typeof(WaveHeader));
        public Speaker(int rate){
            var f=new WaveFormat{tag=1,channels=1,rate=(uint)rate,average=(uint)(rate*2),align=2,bits=16,extra=0};
            uint rc=waveOutOpen(out handle,0xffffffff,ref f,IntPtr.Zero,IntPtr.Zero,0);
            if(rc!=0)throw new Exception("waveOutOpen returned "+rc);
            try {
                for(int i=0;i<headers.Length;i++){headers[i]=Marshal.AllocHGlobal((int)hs);data[i]=Marshal.AllocHGlobal(capacity*2);}
            } catch {Dispose();throw;}
        }
        void Release(int slot,bool wait){
            if(!busy[slot])return;
            if(wait){
                var timer=Stopwatch.StartNew();
                while((((WaveHeader)Marshal.PtrToStructure(headers[slot],typeof(WaveHeader))).flags&1)==0){
                    if(timer.ElapsedMilliseconds>5000)throw new Exception("Audio device stopped draining.");Thread.Sleep(2);
                }
            }
            uint rc=waveOutUnprepareHeader(handle,headers[slot],hs);
            if(rc!=0)throw new Exception("waveOutUnprepareHeader returned "+rc);
            busy[slot]=false;
        }
        void Submit(){
            if(used==0)return;
            int slot=next;Release(slot,true);
            Marshal.Copy(pending,0,data[slot],used);
            var h=new WaveHeader{data=data[slot],length=(uint)(used*2)};
            Marshal.StructureToPtr(h,headers[slot],false);
            uint rc=waveOutPrepareHeader(handle,headers[slot],hs);
            if(rc!=0)throw new Exception("waveOutPrepareHeader returned "+rc);
            busy[slot]=true;
            rc=waveOutWrite(handle,headers[slot],hs);
            if(rc!=0)throw new Exception("waveOutWrite returned "+rc);
            used=0;next=(next+1)%headers.Length;
        }
        public void Add(short[] b,int n){
            for(int i=0;i<n;){
                int k=Math.Min(n-i,capacity-used);Array.Copy(b,i,pending,used,k);used+=k;i+=k;
                if(used==capacity)Submit();
            }
        }
        public void Finish(){Submit();for(int i=0;i<headers.Length;i++)Release(i,true);}
        public void Dispose(){
            if(handle==IntPtr.Zero)return;
            waveOutReset(handle);
            for(int i=0;i<headers.Length;i++){
                if(busy[i])waveOutUnprepareHeader(handle,headers[i],hs);
                if(headers[i]!=IntPtr.Zero)Marshal.FreeHGlobal(headers[i]);
                if(data[i]!=IntPtr.Zero)Marshal.FreeHGlobal(data[i]);
            }
            waveOutClose(handle);handle=IntPtr.Zero;
        }
    }
    class Wav : IDisposable {
        readonly FileStream stream;readonly BinaryWriter writer;long bytes;
        public Wav(string path,int rate){
            stream=new FileStream(path,FileMode.Create,FileAccess.Write,FileShare.Read);
            writer=new BinaryWriter(stream);
            writer.Write(Encoding.ASCII.GetBytes("RIFF"));writer.Write(0u);
            writer.Write(Encoding.ASCII.GetBytes("WAVEfmt "));writer.Write(16u);
            writer.Write((ushort)1);writer.Write((ushort)1);writer.Write((uint)rate);
            writer.Write((uint)rate*2);writer.Write((ushort)2);writer.Write((ushort)16);
            writer.Write(Encoding.ASCII.GetBytes("data"));writer.Write(0u);
        }
        public void Add(short[] b,int n){
            if(bytes+n*2L>uint.MaxValue-36)throw new Exception("WAV size limit reached.");
            byte[] raw=new byte[n*2];Buffer.BlockCopy(b,0,raw,0,raw.Length);
            writer.Write(raw);bytes+=raw.Length;
        }
        public void Dispose(){writer.Flush();stream.Position=4;writer.Write((uint)(bytes+36));stream.Position=40;writer.Write((uint)bytes);writer.Dispose();}
    }
    static long DecodeStream(Stream input,string rawPath,string wavPath,bool lofi,int rate,bool live,long target=0){
        var decoder=new Decoder(lofi);Speaker speaker=null;
        if(live)try{speaker=new Speaker(rate);}catch(Exception e){Console.WriteLine("Audio device unavailable; capturing WAV only: "+e.Message);}
        long total=0,samples=0;byte[] b=new byte[32768];short[] pcm=new short[4096+1];
        try {
            using(var raw=rawPath==null?null:new FileStream(rawPath,FileMode.Create,FileAccess.Write,FileShare.Read))
            using(var wav=new Wav(wavPath,rate)){
                int n;
                while((n=input.Read(b,0,(int)Math.Min(b.Length,target>0?target-total:b.Length)))>0){
                    if(raw!=null)raw.Write(b,0,n);total+=n;
                    int count=decoder.Decode(b,n,pcm);samples+=count;wav.Add(pcm,count);
                    if(speaker!=null)try{speaker.Add(pcm,count);}catch(Exception e){Console.WriteLine("Playback disabled; capture continues: "+e.Message);speaker.Dispose();speaker=null;}
                }
                if(speaker!=null)try{speaker.Finish();}catch(Exception e){Console.WriteLine(e.Message);}
            }
        }finally{if(speaker!=null)speaker.Dispose();Console.WriteLine("Captured "+total+" SCIF bytes; "+samples+" PCM samples.");}
        return total;
    }
    static string Quote(string s){return "\""+s.Replace("\"","\\\"")+"\"";}
    static void Launch(string[] args){
        bool lofi=args[0]=="lofi";byte[] media=File.ReadAllBytes(args[3]);
        int rate=lofi?28800:QoaRate(media);long target=lofi?4096L+64L*ValidateWav(media):0;
        bool buffered=lofi&&Array.IndexOf(args,"--live")<0;
        bool capture=Array.IndexOf(args,"--capture-only")>=0;
        bool normal=Array.IndexOf(args,"--normal-clock")>=0;
        bool deterministic=Array.IndexOf(args,"--deterministic")>=0;
        string folder=Path.Combine(Path.GetFullPath(args[4]),args[0]+"-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+Process.GetCurrentProcess().Id);
        Directory.CreateDirectory(folder);
        string boot=Path.Combine(folder,"boot.elf"),raw=Path.Combine(folder,"scif.bin"),wav=Path.Combine(folder,"audio.wav");
        Pack(args[2],boot,lofi?"tone.wav":"tone.qoa",media);
        Console.WriteLine("Native "+args[0]+"; PCM reconstruction rate "+rate+" Hz. Output: "+folder);
        Console.WriteLine(lofi?"In the ClassPad window, press EXE to start.":"Select tone.qoa with EXE, then dismiss the two clock/coefficient screens with EXE.");
        Console.WriteLine(lofi?"LoFi capture finalizes at the end of the track. Buffered playback is the default; --live is experimental.":"Close the QEMU window to finish and finalize the WAV.");
        var listener=new TcpListener(IPAddress.Loopback,0);listener.Start();
        int port=((IPEndPoint)listener.LocalEndpoint).Port;
        var si=new ProcessStartInfo(Path.GetFullPath(args[1]));
        si.UseShellExecute=false;si.CreateNoWindow=true;
        si.WorkingDirectory=folder;
        si.Arguments="-M classpad,vram=0x0c000000 -kernel "+Quote(boot)+" -display sdl,show-cursor=on -monitor none -serial file:diagnostics.log -serial tcp:127.0.0.1:"+port+" -no-reboot";
        if(deterministic)si.Arguments+=" -icount shift=0,align=off,sleep=off";
        else if(lofi&&!normal)si.Arguments+=" -icount shift=4,align=on,sleep=on";
        Process p=null;TcpClient client=null;
        try{
            p=Process.Start(si);
            Console.CancelKeyPress+=delegate(object sender,ConsoleCancelEventArgs e){e.Cancel=true;try{if(!p.HasExited)p.Kill();}catch{}};
            var clock=Stopwatch.StartNew();
            while(!listener.Pending()){
                if(p.HasExited)throw new Exception("QEMU exited before connecting. Check diagnostics.log.");
                if(clock.ElapsedMilliseconds>15000)throw new Exception("Timed out connecting to QEMU.");
                Thread.Sleep(20);
            }
            client=listener.AcceptTcpClient();listener.Stop();
            long received=DecodeStream(client.GetStream(),raw,wav,lofi,rate,!capture&&!buffered,target);
            if(target>0&&received!=target)Console.WriteLine("Incomplete track: expected "+target+" SCIF bytes.");
            if(buffered&&!capture&&received==target){
                Console.WriteLine("Capture complete; playing reconstructed WAV.");
                try{using(var player=new System.Media.SoundPlayer(wav))player.PlaySync();}catch(Exception e){Console.WriteLine("Open audio.wav manually: "+e.Message);}
            }
            Console.WriteLine("WAV: "+wav+". Close the emulator to exit.");
            p.WaitForExit();
        }finally{
            if(client!=null)client.Close();listener.Stop();
            if(p!=null){if(!p.HasExited)p.Kill();p.Dispose();}
        }
        Console.WriteLine("WAV: "+wav);
    }
    static void SelfTest(){
        var d=new Decoder(true);short[] pcm=new short[8192];
        byte[] raw=new byte[4096+128];for(int i=4096;i<4160;i++)raw[i]=0xaa;for(int i=4160;i<4224;i++)raw[i]=0xff;
        int n=d.Decode(raw,raw.Length,pcm);
        if(n!=2||pcm[0]!=0||pcm[1]!=32767)throw new Exception("PWM decode failed.");
        var pdm=new Decoder(false);byte[] silence=new byte[4096];for(int i=0;i<silence.Length;i++)silence[i]=0xaa;
        n=pdm.Decode(silence,silence.Length,pcm);
        if(n!=512)throw new Exception("PDM frame count failed.");
        for(int i=0;i<n;i++)if(Math.Abs((int)pcm[i])>50)throw new Exception("PDM silence failed.");
        Console.WriteLine("SCIF decoder self-test passed.");
    }
    public static int Main(string[] args){
        try{
            if(args.Length==1&&args[0]=="--self-test"){SelfTest();return 0;}
            if(args.Length==5&&args[0]=="--decode"){
                using(var f=File.OpenRead(args[3]))DecodeStream(f,null,args[4],args[1]=="lofi",int.Parse(args[2]),false);
                return 0;
            }
            if(args.Length>=5&&(args[0]=="qoa"||args[0]=="lofi")){Launch(args);return 0;}
            Console.WriteLine("ScifAudio qoa|lofi QEMU.exe template.elf media output-dir [--capture-only] [--normal-clock|--deterministic]");
            Console.WriteLine("ScifAudio --decode qoa|lofi rate raw.bin output.wav");return 2;
        }catch(Exception e){Console.Error.WriteLine(e.Message);return 1;}
    }
}