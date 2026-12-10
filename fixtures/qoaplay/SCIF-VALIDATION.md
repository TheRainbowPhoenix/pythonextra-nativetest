# Full graphical QOAPlay playback

Validated locally with:
- gint-exword PR 8, d91c0668f89cdffa2ce442b64e7c3be96bd5f495.
- ExQlem PR 7, c75b7a8422b80369308f7c9cb754930723b8fc99; run 48558257203, Linux artifact 16411094729; all six jobs passed.
- QOAPlay integration commit 3b3b3df3b5fb78b51f55eaae03018224e1cb799a; run 48558144594, artifact 16411991208.
- Native stub firmware artifact 16397993465.

Pack with the optional synthetic clock profile:

```sh
python tools/pack.py --firmware firmware.elf --hh3 QOAPlay.hh3 --root root --out player.elf --clock-profile sh7305-58mhz
python tools/qoaplay_audio_run.py --qemu /path/to/qemu-system-sh4eb --kernel player.elf --out capture --reference /path/to/SigmaDelta.bin
```

The runner uses QMP keyboard events to select the sole fixture tone.qoa and dismiss two upstream diagnostic screens. First serial backend records firmware diagnostics, second records DMA-originated SCIF bytes. No guest-state injection during playback.

Observed 388016 captured bytes; the first 352800 bytes (88200 32-bit words) are identical to the earlier independently computed SigmaDelta reference from the same QOA fixture. Tone prefix SHA256: 4588afc87cefb15e3fb3741bdd909662a153ea30c7ddbe80571584e5158af569. Input QOA SHA256: c25c4f0b967bcf9b44d0d3021aa0c1001079859564829c9bad911d332f76b057. HH3 SHA256: b5c4a27e08c067432fa3360f0b5b44ff35f62564a5b91cb65c7e0de8102be9e4.

18 half-transfer and 17 end-transfer events, 35 guest DMA2 interrupts. Pause/resume also verified in a separate run. Low-pass decimation of the actual tone bits gives 439.32154 Hz (expected 439.32154 at the effective 22016 Hz PCM rate, nominal 440 Hz at 22050 Hz), correlation 0.99919 with decoded PCM. Additional post-tone bytes are the player's continuing silence output.

Scope: SCIF DMA TX byte request, repeat modes, FIFO and digital capture; not analog line/pin accuracy, other peripheral request sources, reload-mode DMA, gapless resume, seek or clean exit. Original QOAPlay was patched for initial buffer priming, second-half indexing, channel stop, and initialization. No USB changes included. The separate low-level ExQlem regression is now wired into CI. 

## Host-load regression and buffering margin

ExQlem merged main 9491b530a9d9c3a8df8fb3bbeed30e19bfea9f70, CI 48575885260 Linux artifact 16418178811 (6/6 jobs passed). On three simultaneously running QEMU guests pinned to separate CPUs, each competing with one CPU-bound process, the original 125 ms QOAPlay circular buffer produced 249368 and 322244 mismatched bytes at 44.1/48 kHz respectively. With 500 ms circular buffers (250 ms per half), both rates matched all 458640 and 499200 bytes respectively in two independent normal-clock repeats (4/4). This trades memory/startup latency for refill margin; it is not proof of arbitrary-load real-time performance.

The capture runner also exposes `--timing aligned` (fixed `-icount shift=4,align=on,sleep=on`) and `--timing deterministic` (fixed shift=0, unaligned). Aligned timing passed QOA 44.1/48 kHz and the LoFi 14.7456 Mbit/s DMA5 workload under the same load, but the measured wall time could exceed audio duration. Do not equate exact bitstream capture with real-time delivery under insufficient host CPU capacity. Adaptive icount was not reliable in this experiment. Increase `--capture-timeout`, `--startup` and `--key-delay` as required for slow hosts.
