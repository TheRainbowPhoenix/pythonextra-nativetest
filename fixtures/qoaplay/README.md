# QOAPlay application regression

Source: https://git.planet-casio.com/QBos07/QOAPlay at 7b139c92c0eb344375700f52bced96b4b1406027 (the revision in the supplied archive). The workflow checks out upstream rather than publishing a duplicate of the supplied sources. It builds against the pinned gint-exword dev revision b5dcf320f03890dbe4ed4b6b1e0872c36d167f7f, and generates a 2-second mono 22.05 kHz QOA tone.

The supplied older ELF already boots but its direct Fygue backend is not the synthetic HHK File_* ABI. The rebuilt app should use the current Fugue backend. Successful UI startup is not a playback pass: require file selection, actual QOA bytes read, DSP output verification, then SCIF/DMA transfer checks. Do not equate opening USB UI with USB enumeration or data exchange.

USB_test source: https://github.com/TheRainbowPhoenix/USB_test/tree/92c2b099ae2da9c2a464c054393972dba58601fc. Its actual USB demo is built unchanged. ExQlem's usbbridge chardev provides a packet-level USB host interface, rather than a native libusb physical device.
