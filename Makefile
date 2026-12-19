CROSS ?= sh4a_nofpueb-elf-
CC = $(CROSS)gcc
LD = $(CROSS)ld
CFLAGS = -mb -m4a-nofpu -fno-leading-underscore -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra
OBJS = build/start.o build/main.o build/services.o build/serial.o build/debug.o
.PHONY: all check
all: build/bare.elf build/hh3.elf
build/%.o: firmware/%.c firmware/abi.h
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/start.o: firmware/start.S
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/firmware.elf: $(OBJS) firmware/link.ld
	$(LD) -EB -T firmware/link.ld -Map build/firmware.map -o $@ $(OBJS)
CORE = src/kernel.c src/tasks.c src/memory.c src/events.c src/time.c src/switch.S src/terminal.c
HEADERS = src/usb.inc src/boot_tests.inc $(wildcard src/*.h)
build/bare.elf: $(CORE) $(HEADERS) src/start.S firmware/link.ld
	mkdir -p build
	$(CC) $(CFLAGS) -nostdlib -Wl,-T,firmware/link.ld -o $@ src/start.S $(CORE) -lgcc
build/citron.hh3: $(CORE) $(HEADERS) src/hh3.ld
	mkdir -p build
	$(CC) $(CFLAGS) -DHH3 -nostdlib -Wl,-T,src/hh3.ld -o $@ $(CORE) -lgcc
build/hh3.elf: build/citron.hh3 build/firmware.elf tools/pack.py
	python3 tools/pack.py --firmware build/firmware.elf --hh3 $< --out $@
check:
	python3 tools/kit/test_report.py
	mkdir -p build
	cc -Wall -Werror -Isrc tools/check.c src/memory.c src/events.c src/kernel.c -o build/check
	build/check

RUSH_DIR ?= build/reference/uitron
KITFLAGS = $(CFLAGS) -ffunction-sections -fdata-sections -nostdlib -Wl,--gc-sections,-T,firmware/link.ld
.PHONY: kit
kit: build/kit-citron.elf build/kit-rush.elf
build/kit-citron.elf: tools/kit/probe.c $(filter-out src/terminal.c,$(CORE)) src/start.S $(HEADERS) firmware/link.ld
	mkdir -p build
	$(CC) $(KITFLAGS) -Isrc -o $@ $(filter %.c %.S,$^) -lgcc
build/kit-rush.elf: tools/kit/probe.c $(addprefix $(RUSH_DIR)/,kernel.c kernel.h start.S) firmware/link.ld
	mkdir -p build
	$(CC) $(KITFLAGS) -DRUSH -I$(RUSH_DIR) -o $@ $(filter %.c %.S,$^) -lgcc

.PHONY: compare
compare:
	tools/kit/prepare.sh "$(RUSH_REF)"
	$(MAKE) -B kit
	python3 tools/kit/run.py --qemu "$(or $(QEMU),qemu-system-sh4eb)"
	python3 tools/kit/report.py
CLANG_FORMAT ?= clang-format
RUFF ?= ruff
C_FILES := $(wildcard firmware/*.[ch] src/*.[ch] src/*.inc tools/*.c tools/kit/*.c)
.PHONY: format format-check
format:
	$(CLANG_FORMAT) -i $(C_FILES)
	$(RUFF) format tools
format-check:
	$(CLANG_FORMAT) --dry-run --Werror $(C_FILES)
	$(RUFF) format --check tools
