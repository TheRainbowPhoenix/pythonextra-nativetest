CROSS ?= sh4-linux-gnu-
CC = $(CROSS)gcc
LD = $(CROSS)ld
CFLAGS = -mb -m4-nofpu -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra
OBJS = build/start.o build/main.o build/services.o build/extra.o build/serial.o build/debug.o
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
build/uitron.elf build/uitron-test.elf build/uitron-services.elf: uitron/start.S uitron/kernel.c uitron/boot.c uitron/kernel.h uitron/selftest.inc uitron/pvos.inc uitron/peg.c uitron/peg.h firmware/link.ld
	mkdir -p build
	$(CC) $(CFLAGS) -Werror -c uitron/start.S -o $@-start.o
	$(CC) $(CFLAGS) -Werror -c uitron/kernel.c -o $@-kernel.o
	$(CC) $(CFLAGS) -Werror $(if $(findstring -test,$@),-DSELFTEST) $(if $(findstring -services,$@),-DSERVICE_TEST) -c uitron/boot.c -o $@-boot.o
	$(CC) $(CFLAGS) -Werror -c uitron/peg.c -o $@-peg.o
	$(LD) -EB -T firmware/link.ld -Map $@.map -o $@ $@-start.o $@-kernel.o $@-boot.o $@-peg.o
test-uitron: build/uitron.elf build/uitron-test.elf build/uitron-services.elf
	python3 tools/test_uitron.py "$(QEMU)" $^

.PHONY: uitron-stub
uitron-stub: build/uitron-stub.elf
build/uitron-stub.elf: Makefile uitron/start.S uitron/kernel.c uitron/stub.c uitron/kernel.h firmware/link.ld
	mkdir -p build
	$(CC) $(CFLAGS) -Werror -ffunction-sections -fdata-sections -c uitron/start.S -o $@-start.o
	$(CC) $(CFLAGS) -Werror -ffunction-sections -fdata-sections -c uitron/kernel.c -o $@-kernel.o
	$(CC) $(CFLAGS) -Werror -ffunction-sections -fdata-sections -c uitron/stub.c -o $@-stub.o
	$(LD) -EB --gc-sections -T firmware/link.ld -Map $@.map -o $@ $@-start.o $@-kernel.o $@-stub.o

SPU_CORE ?= $(dir $(QEMU))native_core.so
.PHONY: test-uitron-irq test-fsi
test-uitron-irq: build/uitron-stub.elf
	python3 tools/test_uitron_irq.py "$(QEMU)" $<
test-fsi:
	mkdir -p build
	cc -std=c11 -O2 -Wall -Wextra -Werror uitron/test_fsi.c "$(SPU_CORE)" -o build/test-fsi
	LD_LIBRARY_PATH="$(dir $(SPU_CORE))" build/test-fsi


# Opt-in µITRON + native HH3 task. The PEG C/C++ application layer is
# deliberately excluded; no Casio ROM is linked or embedded in this ELF.
# Use HollyHock's sh4a_nofpueb-elf GCC (not distro sh4-linux-gnu).
RUSH_CROSS ?= sh4a_nofpueb-elf-
RUSH_CC = $(RUSH_CROSS)gcc
RUSH_LD = $(RUSH_CROSS)ld
RUSH_CFLAGS = -mb -fno-leading-underscore -DRUSH_HH3 -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra
RUSH_SRC = uitron/start.S uitron/kernel.c uitron/boot.c uitron/hh3_input.c uitron/hh3_lcd.c firmware/main.c firmware/services.c firmware/hostfs.c firmware/extra.c firmware/debug.c firmware/serial.c
RUSH_OBJS = $(patsubst %.S,build/rush-%.o,$(filter %.S,$(RUSH_SRC))) $(patsubst %.c,build/rush-%.o,$(filter %.c,$(RUSH_SRC)))
.PHONY: rush-hh3
rush-hh3: build/rush-hh3.elf
build/rush-%.o: %.S
	@mkdir -p $(dir $@)
	$(RUSH_CC) $(RUSH_CFLAGS) -c $< -o $@
build/rush-%.o: %.c firmware/abi.h uitron/kernel.h
	@mkdir -p $(dir $@)
	$(RUSH_CC) $(RUSH_CFLAGS) -c $< -o $@
build/rush-hh3.elf: $(RUSH_OBJS) firmware/link.ld
	$(RUSH_LD) -EB --gc-sections -T firmware/link.ld -Map build/rush-hh3.map -o $@ $(RUSH_OBJS)
