#!/usr/bin/env python3
"""Minimal upstream QOAPlay integration fixes; no DSP or audio fallback."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def change(path, changes):
    p=root/path;s=p.read_text()
    for old,new in changes:
        if s.count(old)!=1:raise RuntimeError(f"{path}: anchor {old!r} count {s.count(old)}")
        s=s.replace(old,new)
    p.write_text(s)
change("CMakeLists.txt",[
    ("find_package(LibProf 2.1 REQUIRED)\n",""),
    ("Gint::Gint LibProf::LibProf JustUI::JustUI","Gint::Gint JustUI::JustUI")])
change("src/include/pcm.h",[
    ("#define PCM_DMACHANNEL                  1","#define PCM_DMACHANNEL                  2"),
    # Four times the original refill margin (250 ms per half). This is a
    # latency/memory trade-off for host-loaded native test playback.
    ("#define FRACTION_SEC                    8","#define FRACTION_SEC                    2"),
    ("#define BUFFER_SIZE(SAMPLE_RATE)        (SAMPLE_RATE/FRACTION_SEC)","#define BUFFER_SIZE(SAMPLE_RATE)        ((SAMPLE_RATE/FRACTION_SEC)&~1u)")])
change("src/pcm.c",[
    ("    PCMGenerate(ret, false);\n\n    SCIFCopyDMA(ret->front_buf, ret->front_buf_end - ret->front_buf, GINT_CALL(PCMEmpty, (void *) ret));","    /* Prime the entire buffer, including tray and initial filter state. */\n    PCMGenerate(ret, true);\n    PCMGenerate(ret, false);\n    /* The caller starts DMA exactly once via PCMPlay. */"),
    ("    dma_transfer_wait(PCM_DMACHANNEL);","    SCIFStopDMA();\n    dma_transfer_wait(PCM_DMACHANNEL);"),
    ("size_t i = state->tray_length_half;","size_t i = state->tray_length_half * OVERSAMPLING_RATIO;")])
change("src/scif/scif.c",[
    ("fflfrq_t new_FLLFRQ;","fflfrq_t new_FLLFRQ = { .lword = 0 };")])
change("src/main.c",[
    ("    memset(state->tray, 0, sizeof(*state->tray)*samples);","    /* The modulator input is unsigned: midscale is PCM silence. */\n    for(int i=0;i<samples;i++) state->tray[i]=0x8000;"),
    ("            aud->sample = 0;\n            aud->samples = aud->header.samples;","            aud->sample = 0;\n            aud->samplesec = 0;\n            aud->samples = aud->header.samples;"),
    ("    aud->samples = 0;\n    aud->volume_frac","    aud->samples = 0;\n    aud->samplesec = 0;\n    aud->volume_frac"),
    ("            state = PCMInit(aud, Feed, aud->header.samplerate);\n            PCMPlay(state);","            state = PCMInit(aud, Feed, aud->header.samplerate);\n            if(!state) gint_panic(0xfffd);\n            PCMPlay(state);")])
