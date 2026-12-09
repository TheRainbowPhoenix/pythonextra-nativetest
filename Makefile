CROSS ?= sh4-linux-gnu-
CC = $(CROSS)gcc
LD = $(CROSS)ld
CFLAGS = -mb -m4-nofpu -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra
OBJS = build/start.o build/main.o build/services.o
.PHONY: all clean pack run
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
clean:
	rm -rf build
