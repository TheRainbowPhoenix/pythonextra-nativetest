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
