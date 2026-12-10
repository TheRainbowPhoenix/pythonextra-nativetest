# QOAPlay application regression

Source: https://git.planet-casio.com/QBos07/QOAPlay at 7b139c92c0eb344375700f52bced96b4b1406027 (the revision in the supplied archive). The workflow checks out upstream rather than publishing a duplicate of the supplied sources. It builds against the pinned gint-exword dev revision b5dcf320f03890dbe4ed4b6b1e0872c36d167f7f, and generates a 2-second mono 22.05 kHz QOA tone.

The supplied older ELF already boots but its direct Fygue backend is not the synthetic HHK File_* ABI. The rebuilt app should use the current Fugue backend. Successful UI startup is not a playback pass: require file selection, actual QOA bytes read, DSP output verification, then SCIF/DMA transfer checks. Do not equate opening USB UI with USB enumeration or data exchange.

USB_test source: https://github.com/TheRainbowPhoenix/USB_test/tree/92c2b099ae2da9c2a464c054393972dba58601fc. Its actual USB demo is built unchanged. ExQlem's usbbridge chardev provides a packet-level USB host interface, rather than a native libusb physical device.

## Separate codec/DSP fixture

The full QOAPlay build needs a gint implementation of `dma_transfer_repeat`, `dma_transfer_stop` and `DMA_MODE_DMARS` not present in the pinned gint revision. The independent `qoaplay-dsp` matrix entry compiles the original `src/tc.S` and `src/qoa.c` unchanged into a real HH3. It decodes the generated tone, then accepts 1/2/3 for each kernel with the original DSR settings. It deliberately omits audio output. Require the serial `QOA: DSP returned` and app return zero before treating a kernel as executable; that alone does not establish numeric accuracy. The full player build remains a separate job and is not marked successful on SDK incompatibility.

## Reproduce the QOA and USB regressions

After downloading the native-hh3-qoaplay-dsp artifact, pack its HH3 with its root directory. Run each kernel independently using the generic runner, e.g.:

```sh
python3 tools/app_run.py --qemu "$QEMU" --kernel build/qoaplay-dsp.elf --out build/tc --expect-log 'QOA: decoded 44100 mono samples' --action key:1 --action wait:2 --expect-log 'QOA: DSP returned' --expect-return 0
```

Use key:2 for SigmaDelta and key:3 for SigmaDelta2. All three are expected to fail on ExQlem 3df08fe: PCOPY and MOVX.W are not implemented. Do not ignore these failures when validating a DSP implementation.

For USB, pack MyAddin.hh3 from the native-hh3-usb artifact, then run:

```sh
python3 tools/usb_demo_run.py --qemu "$QEMU" --kernel build/usb.elf --symbols artifacts/usb/symbols.txt --out build/usb-evidence
````

The USB test uses the pinned app's actual touch layout and read-only guest memory inspection of its receive buffer. It asserts exact fxlink text packets (both async and sync), descriptor/configuration data, and the 64-byte host-to-guest read. ExQlem PR #5 corrects USB0 event 0xa20 and BRDY delivery. It is not a physical USB/libusb test.
