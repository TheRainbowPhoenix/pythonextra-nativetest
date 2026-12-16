#!/usr/bin/env python3
"""Import licensed PEG 1.0 and extract 7002 font objects from a local ROM.
The original archives and firmware stay local; no synthetic font fallback.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zipfile

ROOTS = (0x8c1a70cc, 0x8c1a718c, 0x8c1a71a4)
ROM_SHA = 'a475ebdd303b5adf03f0d2b2c679fb55efd0a4c83d9492c9d2c70916b429755d'
RAM_DATA_DELTA = 0xd17dac


def fonts(rom, dest):
    if hashlib.sha256(rom).hexdigest() != ROM_SHA:
        raise ValueError('expected OS 02.01.7002 fw3070.bin')
    pages = {}
    def span(address, size):
        offset = address - 0x80000000 if address >> 24 == 0x80 else address - 0x8c000000 + RAM_DATA_DELTA
        if offset < 0 or offset + size > len(rom):
            raise ValueError(f'font address outside image: {address:#x}')
        return rom[offset:offset+size]
    def visit(addr):
        if not addr or addr in pages:
            return
        raw = span(addr, 24)
        typ, asc, desc, height, stride, first, last, offs, nxt, data = struct.unpack('>4B3H2x3I', raw)
        assert typ == 1 and 0 < height <= 64 and first <= last and stride
        offsets = struct.unpack(f'>{last-first+2}H', span(offs, (last-first+2)*2))
        assert all(a <= b for a,b in zip(offsets,offsets[1:])) and offsets[-1] <= stride*8
        bitmap = span(data, height*stride)
        pages[addr] = dict(meta=[typ,asc,desc,height,stride,first,last], offsets=offsets, next=nxt, bitmap=bitmap, offsets_addr=offs, bitmap_addr=data)
        visit(nxt)
    for root in ROOTS:
        visit(root)
    names = {a: f'font_{a:08x}' for a in pages}
    names[ROOTS[0]] = 'StockFont1'
    names[ROOTS[1]] = 'Latin_Font_9'  # default PEG 1.0 name
    names[ROOTS[2]] = 'StockFont3'
    lines = ['// Generated from a locally supplied, SHA256-pinned 7002 image.', '#include <gui/peg/peg.hpp>', '']
    for a in pages:
        lines.append('extern PegFont '+names[a]+';')
    seen_o, seen_b = set(),set()
    def array(typ,name,items):
        lines.append(f'static {typ} {name}[] = {{')
        for i in range(0,len(items),16):
            lines.append('    '+', '.join(hex(v) for v in items[i:i+16])+',')
        lines.append('};')
    report=[]
    for a,p in pages.items():
        o=f'offsets_{p["offsets_addr"]:08x}'; b=f'bits_{p["bitmap_addr"]:08x}'
        if o not in seen_o:
            array('WORD',o,p['offsets']);seen_o.add(o)
        if b not in seen_b:
            array('UCHAR',b,p['bitmap']);seen_b.add(b)
        lines.append(f'PegFont {names[a]} = {{'+', '.join(str(v) for v in p['meta'])+f', {o}, '+('&'+names[p['next']] if p['next'] else '0')+f', {b}}};')
        report.append(dict(address=hex(a),symbol=names[a],meta=p['meta'],next=hex(p['next']),offsets_sha256=hashlib.sha256(struct.pack(f'>{len(p["offsets"])}H',*p['offsets'])).hexdigest(),bitmap_sha256=hashlib.sha256(p['bitmap']).hexdigest(),bitmap_bytes=len(p['bitmap'])))
    (dest/'stock_fonts.cpp').write_text('\n'.join(lines)+'\n')
    (dest/'font_manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    return pages


def import_core(archive,dest):
    include=dest/'include/gui/peg'; source=dest/'src'; include.mkdir(parents=True,exist_ok=True);source.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(archive) as z:
        for entry in z.namelist():
            if entry.startswith('v1_0/include/') and entry.endswith('.hpp'):
                (include/Path(entry).name).write_bytes(z.read(entry))
            if entry.startswith('v1_0/src/') and entry.endswith('.cpp'):
                (source/Path(entry).name).write_bytes(z.read(entry))
    def edit(path, old, new):
        s=path.read_text(encoding='latin-1'); assert old in s, (path,old); path.write_text(s.replace(old,new),encoding='latin-1')
    cfg=include/'pconfig.hpp'
    edit(cfg,'#define PEG_NUM_COLORS 2','#define PEG_NUM_COLORS 65535')
    edit(cfg,'//#define PEG_TOUCH_SUPPORT','#define PEG_TOUCH_SUPPORT')
    edit(cfg,'#define PEG_BITMAP_WRITER','//#define PEG_BITMAP_WRITER')
    edit(cfg,'#define ONE_SECOND   18','#define ONE_SECOND   2')
    edit(include/'pegtypes.hpp','PEG_NUM_C0LORS','PEG_NUM_COLORS')
    # Host test must keep the original 32-bit DWORD/LONG even on LP64.
    edit(include/'pegtypes.hpp','typedef long LONG;','typedef int32_t LONG;')
    edit(include/'pegtypes.hpp','typedef unsigned long DWORD;','typedef uint32_t DWORD;')
    edit(include/'pfonts.hpp','#warning No UI included, defaulting to Latin_Font_9','// Stock 7002 font provided by stock_fonts.cpp')
    # PEG 1.0 used scalar delete for array buffers. Match modern allocation.
    edit(include/'pegtypes.hpp','delete mBitmap.pStart;','delete [] mBitmap.pStart;')
    edit(source/'pscreen.cpp','delete pMap->pStart;','delete [] pMap->pStart;')
    # Nonblocking drain for the existing single-threaded PVOS mailbox consumer.
    edit(include/'pmessage.hpp','void Pop(PegMessage *);','void Pop(PegMessage *);\n            BOOL Pending() const { return mpFirst != NULL; }')
    (include/'_screendriver.h').write_text('#define PSCREEN "l16screen.hpp"\n')
    shim=dest/'include/util/tchar';shim.mkdir(parents=True,exist_ok=True)
    (shim/'tchar.h').write_text('''#pragma once
#include <stdint.h>
#include <stddef.h>
using TCHAR = char16_t;
inline size_t tstrlen(const TCHAR *s) { size_t n=0; while(s[n]) ++n; return n; }
inline TCHAR *tstrcpy(TCHAR *d,const TCHAR *s) { TCHAR *p=d; while((*d++=*s++)); return p; }
inline TCHAR *tstrncpy(TCHAR *d,const TCHAR *s,size_t n) { TCHAR *p=d; while(n && *s) { *d++=*s++; --n; } while(n--) *d++=0; return p; }
inline TCHAR *tstrcat(TCHAR *d,const TCHAR *s) { tstrcpy(d+tstrlen(d),s); return d; }
''')
    shim=dest/'include/cyg/infra';shim.mkdir(parents=True,exist_ok=True)
    (shim/'diag.h').write_text('#pragma once\nextern "C" void peg_diag(const char *);\n#define diag_printf(s, ...) peg_diag(s)\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('archive',type=Path);p.add_argument('rom',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);import_core(a.archive,a.output);fonts(a.rom.read_bytes(),a.output)
