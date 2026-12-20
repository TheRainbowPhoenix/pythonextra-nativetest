#!/usr/bin/env python3
"""Verify/extract the genuine 7002 RGB565 8x12 debug font locally.

No proprietary ROM or font data is checked in. The HH3 ELF packer also
accepts --debug-font-rom and embeds exactly these bytes at DEBUG_FONT_ADDR.
"""
import argparse
import hashlib
from pathlib import Path
import struct

ROM_SHA256="a475ebdd303b5adf03f0d2b2c679fb55efd0a4c83d9492c9d2c70916b429755d"
FONT_SHA256="3e775e3a74942176cf5901957496dacaf0542836fc156a20d4a1e1cea8d5a7bf"
ROM_ADDR=0x80633f50
FILE_OFFSET=ROM_ADDR-0x80000000
GLYPHS=96
WIDTH=8
HEIGHT=12
SIZE=GLYPHS*WIDTH*HEIGHT*2

def extract(rom):
    if hashlib.sha256(rom).hexdigest()!=ROM_SHA256:
        raise ValueError("not the exact known OS 02.01.7002 firmware")
    data=rom[FILE_OFFSET:FILE_OFFSET+SIZE]
    if len(data)!=SIZE:
        raise ValueError("truncated debug font")
    colors=struct.unpack(">"+str(GLYPHS*WIDTH*HEIGHT)+"H",data)
    if set(colors)!={0x0000,0xffff}:
        raise ValueError("unexpected RGB565 palette")
    if hashlib.sha256(data).hexdigest()!=FONT_SHA256:
        raise ValueError("debug font digest mismatch")
    if not any(x==0 for x in colors[(ord("A")-32)*WIDTH*HEIGHT:(ord("B")-32)*WIDTH*HEIGHT]):
        raise ValueError("ASCII A glyph unexpectedly blank")
    return data

def atlas(data,path):
    # 16 columns by six rows; 2x nearest-neighbor and one-pixel borders.
    cols,rows=16,6
    scale=2
    w=cols*(WIDTH*scale+2)
    h=rows*(HEIGHT*scale+2)
    img=bytearray(b"\xff"*(w*h*3))
    for index in range(GLYPHS):
        gx=(index%cols)*(WIDTH*scale+2)+1
        gy=(index//cols)*(HEIGHT*scale+2)+1
        for y in range(HEIGHT):
            for x in range(WIDTH):
                v=int.from_bytes(data[(index*WIDTH*HEIGHT+y*WIDTH+x)*2:][:2],"big")
                c=0 if v==0 else 255
                for yy in range(scale):
                    for xx in range(scale):
                        off=((gy+y*scale+yy)*w+(gx+x*scale+xx))*3
                        img[off:off+3]=bytes((c,c,c))
    Path(path).write_bytes(f"P6\n{w} {h}\n255\n".encode()+img)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--rom",type=Path,required=True)
    p.add_argument("--atlas",type=Path)
    p.add_argument("--raw",type=Path)
    a=p.parse_args()
    data=extract(a.rom.read_bytes())
    print(f"7002 debug font OK: ROM {ROM_ADDR:#010x}, file {FILE_OFFSET:#x}, {SIZE} bytes, SHA-256 {FONT_SHA256}")
    if a.atlas:atlas(data,a.atlas);print(f"atlas: {a.atlas}")
    if a.raw:a.raw.write_bytes(data);print(f"raw glyphs: {a.raw}")
if __name__=="__main__":main()
