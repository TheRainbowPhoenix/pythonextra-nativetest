CROSS ?= sh4-linux-gnu-
CC = $(CROSS)gcc
LD = $(CROSS)ld
CFLAGS = -mb -m4-nofpu -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra
OBJS = build/start.o build/main.o build/services.o build/extra.o build/serial.o build/debug.o
.PHONY: all clean pack run run-app stub
all: build/firmware.elf
build/%.o: firmware/%.c firmware/abi.h
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/start.o: firmware/start.S
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/firmware.elf: $(OBJS) firmware/link.ld
	$(LD) -EB -T firmware/link.ld -Map build/firmware.map -o $@ $(OBJS)
pack: build/firmware.elf
	python3 tools/pack.py --firmware $< --hh3 "$(HH3)" --root "$(or $(ROOT),fixtures/root)" --out build/boot.elf
run: pack
	python3 tools/run.py --qemu "$(QEMU)" --kernel build/boot.elf --out build/evidence
run-app: pack
	python3 tools/app_run.py --qemu "$(QEMU)" --kernel build/boot.elf --out build/app-evidence $(ARGS)
clean:
	rm -rf build

# Reusable ROM-free HH3 autolaunch stub, using the HollyHock bare-metal ABI.
# The separate stub target clears objects from incompatible compiler configurations.
STUB_CROSS ?= sh4a_nofpueb-elf-
STUB_CFLAGS = -fno-leading-underscore -mb -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra
stub:
	$(MAKE) clean
	$(MAKE) CROSS=$(STUB_CROSS) CFLAGS="$(STUB_CFLAGS)" all
