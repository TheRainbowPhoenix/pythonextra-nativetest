# QOAPlay application regression

Source: https://git.planet-casio.com/QBos07/QOAPlay at 7b139c92c0eb344375700f52bced96b4b1406027 (the revision in the supplied archive). The workflow checks out upstream rather than publishing a duplicate of the supplied sources. It builds against the pinned gint-exword dev revision b5dcf320f03890dbe4ed4b6b1e0872c36d167f7f, and generates a 2-second mono 22.05 kHz QOA tone.

The supplied older ELF already boots but its direct Fygue backend is not the synthetic HHK File_* ABI. The rebuilt app should use the current Fugue backend. Successful UI startup is not a playback pass: require file selection, actual QOA bytes read, DSP output verification, then SCIF/DMA transfer checks. Do not equate opening USB UI with USB enumeration or data exchange.

USB_test source: https://github.com/TheRainbowPhoenix/USB_test/tree/92c2b099ae2da9c2a464c054393972dba58601fc. Its actual USB demo is built unchanged. ExQlem's usbbridge chardev provides a packet-level USB host interface, rather than a native libusb physical device.

## Separate codec/DSP fixture

The full QOAPlay build needs a gint implementation of `dma_transfer_repeat`, `dma_transfer_stop` and `DMA_MODE_DMARS` not present in the pinned gint revision. The independent `qoaplay-dsp` matrix entry compiles the original `src/tc.S` and `src/qoa.c` unchanged into a real HH3. It decodes the generated tone, then accepts 1/2/3 for each kernel with the original DSR settings. It deliberately omits audio output. Require the serial `QOA: DSP returned` and app return zero before treating a kernel as executable; that alone does not establish numeric accuracy. The full player build remains a separate job and is not marked successful on SDK incompatibility.

## Full-stream numerical regression

The updated QOAPlayDSP fixture decodes the complete generated mono tone (44,100 samples), runs QOAPlay's real PMULS/PXOR feeder and the original tc.S kernels, and retains 88,200 32-bit output words per run. It exports the heap capture pointers and final state via its debug ELF symbols. The host runner uses read-only QMP memory reads, a native host build of the same upstream QOA decoder and an independent high-level fixed-point filter model. No guest-state injection or software fallback for the DSP instructions is used.

```sh
git clone https://git.planet-casio.com/QBos07/QOAPlay.git /tmp/QOAPlay
git -C /tmp/QOAPlay checkout 7b139c92c0eb344375700f52bced96b4b1406027
gh run download 48538961803 -n native-hh3-qoaplay-dsp -D artifacts/qoaplay
gh run download 48538051009 -R TheRainbowPhoenix/ExQlem -n ExQlem-linux-x86_64 -D artifacts/exqlem
tar -xzf artifacts/exqlem/ExQlem-linux-x86_64.tar.gz -C artifacts/exqlem
make all
python3 tools/qoa_dsp_run.py --qemu artifacts/exqlem/bin/qemu-system-sh4eb --firmware build/firmware.elf --artifact artifacts/qoaplay --source /tmp/QOAPlay --out build/qoa-dsp-evidence
```

Local test: ExQlem source build 261251787557182294833b61a4ee5f5e51d93007 (PR #6, artifact 16402871040), QOAPlayDSP artifact 16402142655, fixture SHA256 c25c4f0b967bcf9b44d0d3021aa0c1001079859564829c9bad911d332f76b057. All three native HH3 runs return zero; all 44,100 decoded and volume-converted samples per mode, all 264,600 total output words and final filter states match. The supplied original QOAPlay ELF's tc.S kernels independently pass the same bitstream comparison when invoked directly. This proves the exercised DSP subset, not exhaustive opcode or physical SCIF playback compatibility.

The full original player still requires the missing gint repeated DMA APIs and ExQlem request-paced/repeating SCIF DMA. Do not remove its DMA behavior to claim playback. USB work remains in ExQlem PR #5.

For USB, pack MyAddin.hh3 from the native-hh3-usb artifact, then run:

```sh
python3 tools/usb_demo_run.py --qemu "$QEMU" --kernel build/usb.elf --symbols artifacts/usb/symbols.txt --out build/usb-evidence
````

The USB test uses the pinned app's actual touch layout and read-only guest memory inspection of its receive buffer. It asserts exact fxlink text packets (both async and sync), descriptor/configuration data, and the 64-byte host-to-guest read. ExQlem PR #5 corrects USB0 event 0xa20 and BRDY delivery. It is not a physical USB/libusb test.
