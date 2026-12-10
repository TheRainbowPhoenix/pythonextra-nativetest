# Writable fls0 (stub ABI overlay)
The supplied wince-classpad Fugue writer operates at logical 4 KiB cluster
level over NOR program/erase callbacks; its reader exposes FAT16 sectors.
PEFS is not a Fugue/FAT volume. This implementation keeps the immutable PEFS
fixture and adds opt-in file-level RAM storage at 0x8ce80000..0x8cfbffff.
It is not a hardware Fugue implementation. Up to 16 entries and about 1.24 MiB
of data; one write descriptor at a time; no directory removal or rename.
Use pack.py --writable. Snapshot on guest close; mirror_fls0.py validates
the snapshot and exports files to a dedicated local fls0 folder. No host paths
are directly accessible to the guest. The fixture stays unchanged. Guest
reboot clears the overlay; repack the mirrored directory to re-import files.

## SPUtr test
Make the input directory `spu` and the output directory `spu/out` in the
fixture. SPUtr opens the output using flags 6 (WRITE|CREATE); it does not
create the parent directory. Use an input SPU2CTNR containing a type-1 PRAM
blob and readback requests 0x12/0x13 for X/Y RAM (offset and length in
bytes; requests have no payload). The original HH3 exports type 2/3 data
records. A local test wrote X[0x10]=42 and Y[0x10]=-1, then saved a 44-byte
container with 00002a00 and ffffff00 at offset 0x40.
After the app closes the file:
```sh
python3 tools/mirror_fls0.py --qmp /tmp/qmp.sock --root ./fls0 --snapshot overlay.bin --report export.json
```
The VM is paused only for the snapshot, then resumed if it was running.
The snapshot records generation and an active-writer guard; the exporter
validates bounds, names, duplicates and overlapping extents. It writes files
atomically, refuses symlinks, and reports tombstones without deleting local
files. This is snapshot export, not live bidirectional filesystem sharing.
Use a dedicated mirror directory.
