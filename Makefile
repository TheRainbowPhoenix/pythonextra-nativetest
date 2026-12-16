CROSS ?= sh4-linux-gnu-
CC = $(CROSS)gcc
LD = $(CROSS)ld
CFLAGS = -mb -m4-nofpu -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra
OBJS = build/start.o build/main.o build/services.o build/serial.o build/debug.o
.PHONY: all clean pack run run-app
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

.PHONY: uitron test-uitron
uitron: build/uitron.elf
build/uitron.elf build/uitron-test.elf build/uitron-services.elf: uitron/start.S uitron/kernel.c uitron/boot.c uitron/kernel.h uitron/selftest.inc uitron/pvos.inc firmware/link.ld
	mkdir -p build
	$(CC) $(CFLAGS) -Werror -c uitron/start.S -o $@-start.o
	$(CC) $(CFLAGS) -Werror -c uitron/kernel.c -o $@-kernel.o
	$(CC) $(CFLAGS) -Werror $(if $(findstring -test,$@),-DSELFTEST) $(if $(findstring -services,$@),-DSERVICE_TEST) -c uitron/boot.c -o $@-boot.o
	$(LD) -EB -T firmware/link.ld -Map $@.map -o $@ $@-start.o $@-kernel.o $@-boot.o
test-uitron: build/uitron.elf build/uitron-test.elf build/uitron-services.elf
	python3 tools/test_uitron.py "$(QEMU)" $^
