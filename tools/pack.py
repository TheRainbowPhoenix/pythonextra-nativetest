#!/usr/bin/env python3
"""Build a combined ELF without modifying a single HH3 payload byte."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
E=struct.Struct(">16sHHIIIIIHHHHHH")
P=struct.Struct(">IIIIIIII")
IDENT=b"\x7fELF\x01\x02\x01"+b"\0"*9
BOOT=0x8cfc0000
FW=0x8cfd0000
FS=0x82000000
FS_LIMIT=0x83821000
APP_LIMIT=0x8c200000
HIGH_APP_START=0x8cc80000
HIGH_APP_LIMIT=0x8ce80000
HEAP_START=0x8c280000
HEAP_END=0x8ce80000
DEBUG_FONT=0x8c252800
ROM_FONT_OFFSET=0x633f50
def parse_elf(path,lo,hi,allowed=None):
    raw=Path(path).read_bytes()
    if len(raw)<E.size: raise ValueError("short ELF")
    ident,typ,mach,ver,entry,phoff,_,flags,ehsize,phsize,phnum,*_=E.unpack_from(raw)
    if ident[:7]!=IDENT[:7] or (typ,mach,ver,ehsize,phsize)!=(2,42,1,E.size,P.size):
        raise ValueError("expected static big-endian ELF32 SH")
    if not 0<phnum<=128 or phoff+phnum*P.size>len(raw): raise ValueError("invalid program table")
    segments=[]
    for i in range(phnum):
        typ,off,vaddr,paddr,filesz,memsz,perm,align=P.unpack_from(raw,phoff+i*P.size)
        if typ in (2,3):raise ValueError("dynamic/interpreted ELF unsupported")
        if typ!=1 or not memsz:continue
        regions=allowed if allowed is not None else [(lo,hi)]
        if not any(start<=vaddr<end and memsz<=end-vaddr for start,end in regions) or filesz>memsz or off+filesz>len(raw) or perm&~7:
            raise ValueError(f"invalid segment {vaddr:#x}")
        segments.append((vaddr,raw[off:off+filesz],memsz,perm))
    if entry&1 or not any(a<=entry<a+n and f&1 for a,b,n,f in segments):raise ValueError("entry outside executable segment")
    return entry,flags,segments

def filesystem(root):
    if root is None:
        return struct.pack(">III",0x50454653,0,12)
    root=Path(root)
    if not root.is_dir() or root.is_symlink():raise ValueError("expected directory")
    entries=[]
    for p in sorted(root.rglob("*")):
        if p.is_symlink():raise ValueError(f"no symlinks: {p}")
        name=p.relative_to(root).as_posix().encode("ascii")
        if len(name)>127 or any(len(part)>63 for part in name.split(b"/")):raise ValueError("name too long")
        if p.is_dir():entries.append((name,1,b""))
        elif p.is_file():
            if p.stat().st_size>FS_LIMIT-FS:raise ValueError("oversized file")
            entries.append((name,0,p.read_bytes()))
        else:raise ValueError("not a regular file")
        if sum(140+len(item[2]) for item in entries)>FS_LIMIT-FS-12:raise ValueError(f"fixture filesystem exceeds {FS_LIMIT-FS:,} bytes")
    data=bytearray(12+140*len(entries))
    for i,(name,dir,raw) in enumerate(entries):
        offset=len(data)
        struct.pack_into(">128sIII",data,12+i*140,name,dir,len(raw),offset)
        data+=raw
    struct.pack_into(">III",data,0,0x50454653,len(entries),len(data))
    return bytes(data)

def write_elf(path,entry,flags,segments):
    segments=sorted(segments,key=lambda s:s[0])
    for (a,_,n,_),(b,*_) in zip(segments,segments[1:]):
        if a+n>b:raise ValueError(f"overlapping segments {a:#x}, {b:#x}")
    header=E.pack(IDENT,2,42,1,entry,E.size,0,flags,E.size,P.size,len(segments),0,0,0)
    out=bytearray(header+b"\0"*(len(segments)*P.size))
    for i,(a,raw,n,f) in enumerate(segments):
        out+=b"\0"*((-len(out))%4)
        P.pack_into(out,E.size+i*P.size,1,len(out),a,a,len(raw),n,f,4)
        out+=raw
    Path(path).write_bytes(out)

def debug_font(rom=None):
    """The HH3 newlib expects 96 ASCII glyphs, 8x12 RGB565, black=0."""
    n=96*8*12*2
    if rom is not None:
        raw=rom.read_bytes()
        if raw[0x14fffe0:0x14fffee]!=b"2023.0209.1500":
            raise ValueError("expected OS 02.01.7002 ROM guard")
        data=raw[ROM_FONT_OFFSET:ROM_FONT_OFFSET+n]
        if len(data)!=n or any(v not in (0,65535) for v in struct.unpack(">9216H",data)):
            raise ValueError("unexpected debug font data")
        return data
    # Exact 7002 debug glyphs, ASCII 0x20..0x7e, MSB-first rows.
    rows = bytes.fromhex(
        "000000000000000000000000001818181818180000181800006c244800000000000000000008282c78282c7828282000"
        "001038545030181454381000002454280810102028544800003048483020505448483400003010200000000000000000"
        "00081010202020202010100800201010080808080810102000001054543810385454100000101010107c101010100000"
        "00000000000000000018081000000000007c000000000000000000000000000000181800000404080810102020404000"
        "003844444444444444443800001030501010101010103800003844440408102040447c00003844440418040444443800"
        "00081818282848487c081c00007c40404078440404443800003844404078444444443800007c44440408101010101000"
        "00384444443844444444380000384444443c040404443800000018180000000018180000000018180000000018081000"
        "000408102040201008040000000000007c00007c00000000004020100804081020400000003844440408101010001000"
        "0038444c5454545448443800001010102828287c4444440000782424243824242424780000344c444040404044443800"
        "007824242424242424247800007c24202838282020247c00007c2420283828202020700000142c4440404c44442c1400"
        "00444444447c444444444400003810101010101010103800003c08080808080808483000004448505060505048484400"
        "007020202020202024247c0000446c6c6c54545454545400004464646454544c4c4c4400001028444444444444281000"
        "00782424242438202020700000102844444444447428140000782424242438282824740000344c444030080444645800"
        "007c54101010101010103800004444444444444444443800004444444428282810101000005454545454545428282800"
        "004444282810102828444400004444442828281010103800007c44080810102020447c00007840404040404040404078"
        "00404020201010080804040000780808080808080808087800102800000000000000000000000000000000000000007c"
        "0020100000000000000000000000000038441c24444c3400006020202834242424342800000000003844404040443800"
        "001808082858484848582c00000000003844447c4044380000081410381010101010380000000000344c444c34044438"
        "006020202834242424247400001000003010101010103800000800001808080808084830006020202c24283028286c00"
        "00301010101010101010380000000000587c545454545400000000005864444444444400000000003844444444443800"
        "00000000683424243428207000000000285848485828081c000000006c30202020207000000000003844403804443800"
        "000010107c10101014140c000000000044444444444c3400000000004444442828101000000000005454545428282800"
        "000000004444281028444400000000004444282828105060000000007c44081020447c00000810101010201010101008"
        "000000101010001010100000002010101010081010101020000000002054080000000000"
    )
    data = b"".join(b"\x00\x00" if row & (128 >> x) else b"\xff\xff"
                    for row in rows for x in range(8))
    assert hashlib.sha256(data).hexdigest() == "e462801068f1858f045ad99dc91429b4e17b563c0617dd96fb71a8f26d46bec5"
    return data + b"\xff" * 192  # unused DEL slot

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--firmware",required=True);p.add_argument("--hh3")
    p.add_argument("--root",help="Optional read-only fixture directory")
    p.add_argument("--app-name",help="Guest filename (default: HH3 basename)")
    p.add_argument("--out",required=True)
    p.add_argument("--clock-profile",choices=["sh7305-58mhz"],help="Synthetic initialized SH7305 clock registers for clock-sensitive apps")
    p.add_argument("--writable",action="store_true",help="Enable bounded RAM overlay for fls0; export with tools/mirror_fls0.py")
    p.add_argument("--debug-font-rom",type=Path,help="Local 7002 ROM dump; extract only the debug font into the boot ELF")
    a=p.parse_args()
    entry,flags,app,heap_end=0,0,[],HEAP_END
    if a.hh3:
        raw=Path(a.hh3).read_bytes()
        if len(raw)<E.size: raise ValueError("short HH3")
        entry=E.unpack_from(raw)[4]
        # As in YAL, honor every PT_LOAD rather than assuming a single section
        # or deriving the location of all segments from the entry point.
        # Exclude reserved launcher, VRAM, debug font, and LCD backup ranges.
        allowed=[(0x8c052800,APP_LIMIT),(HEAP_START,HIGH_APP_LIMIT),(0x8cff0000,0x8d000000)]
        entry,flags,app=parse_elf(a.hh3,0,HIGH_APP_LIMIT,allowed=allowed)
        # Reserve the *lowest* loaded segment in the heap address space. A
        # secondary PT_LOAD below a high-loaded entry must not be overwritten
        # by the synthetic allocator before the app even starts.
        heap_end=min([HEAP_END]+[start for start,_,_,_ in app
                               if HEAP_START<=start<HEAP_END])
        if heap_end<=HEAP_START+4*1024*1024+8192:
            raise ValueError(f"HH3 PT_LOAD at {heap_end:#x} leaves less than the 4 MiB test heap")

    fw,_,firmware=parse_elf(a.firmware,FW,0x8cff0000)
    fs=filesystem(a.root)
    guard=b"2023.0209.1500\0";version=b"02.01.7002.0001\0"
    name=a.app_name or (Path(a.hh3).name if a.hh3 else "launcher.hh3")
    if not name.lower().endswith(".hh3"):name+=".hh3"
    if not name or any(c in name for c in "/\\\0:") or any(ord(c)<32 or ord(c)>126 for c in name):
        raise ValueError("app name must be an ASCII filename")
    guest_name=("\\fls0\\"+name).encode("ascii")
    if len(guest_name)>=128:raise ValueError("app name too long")
    boot=struct.pack(">II128sII",0x50454254,entry,guest_name,
                     0x464c5357 if a.writable else 0,heap_end)
    extras=[(BOOT,boot,len(boot),6),
            (FS,fs,len(fs),4),(0x814fffe0,guard,len(guard),4),
            (0x80020020,version,len(version),4),
            # OS 02.01.700 tells gint to read this ClassPad calibration table.
            # Values invert ExQlem's cp_touch_raw() conversion (x/y base, divisors).
            (0x8c1bea50,struct.pack(">IIII",0x1b8,0x104,0x9e5,0x660),16,4)]
    font=debug_font(a.debug_font_rom)
    extras.append((DEBUG_FONT,font,len(font),4))
    if a.clock_profile:
        # Synthetic CPG setup: PLL=16, FLL=450, Iphi=58.9824 MHz, Pphi=29.4912 MHz.
        extras.extend([(0xa4150000,struct.pack(">I",0x0f011112),4,6),
                       (0xa4150024,struct.pack(">I",0x5000),4,6),
                       (0xa4150050,struct.pack(">I",0x4384),4,6)])
    write_elf(a.out,fw,flags,app+firmware+extras)
    print(json.dumps({"hh3_sha256":hashlib.sha256(Path(a.hh3).read_bytes()).hexdigest() if a.hh3 else None,
        "entry":hex(entry),"firmware_entry":hex(fw),"heap_end":hex(heap_end),"filesystem_bytes":len(fs),
        "guest_app_name":guest_name.decode("ascii"),
        "app_segments":[{"address":hex(x),"file_bytes":len(b),"memory_bytes":n} for x,b,n,_ in app]},indent=2))
if __name__=="__main__":main()
