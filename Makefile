CROSS ?= sh4a_nofpueb-elf-
CPU ?= -m4a-nofpu
QEMU ?= qemu-system-sh4eb

build/citron.elf: boot.S citron.c link.ld Makefile
	mkdir -p build
	$(CROSS)gcc -mb $(CPU) -fno-leading-underscore -Os -ffreestanding -nostdlib \
	    -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra -Werror \
	    -Wl,-T,link.ld -o $@ boot.S citron.c
	$(CROSS)size $@

.PHONY: test
test: build/citron.elf
	python3 test.py $(QEMU)
