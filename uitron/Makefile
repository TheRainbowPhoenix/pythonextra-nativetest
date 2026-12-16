CROSS ?= sh4-linux-gnu-
HOSTCC ?= cc
OUT := ../build/uitron
COMMON := -std=c11 -O2 -Wall -Wextra -Werror
SHFLAGS := $(COMMON) -mb -m4-nofpu -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector
.PHONY: all host sh
all: host sh
$(OUT):
	mkdir -p $@
host: $(OUT)/host-test
	$(OUT)/host-test
$(OUT)/host-test: kernel.c test.c kernel.h rom_layout.h | $(OUT)
	$(HOSTCC) $(COMMON) -DUI_HOST kernel.c test.c -o $@
sh: $(OUT)/kernel.elf
$(OUT)/kernel.o: kernel.c kernel.h rom_layout.h | $(OUT)
	$(CROSS)gcc $(SHFLAGS) -c $< -o $@
$(OUT)/test.o: test.c kernel.h rom_layout.h | $(OUT)
	$(CROSS)gcc $(SHFLAGS) -c $< -o $@
$(OUT)/switch.o: switch.S | $(OUT)
	$(CROSS)gcc $(SHFLAGS) -c $< -o $@
$(OUT)/start.o: ../firmware/start.S | $(OUT)
	$(CROSS)gcc $(SHFLAGS) -c $< -o $@
$(OUT)/kernel.elf: $(OUT)/kernel.o $(OUT)/test.o $(OUT)/switch.o $(OUT)/start.o ../firmware/link.ld
	$(CROSS)ld -EB -T ../firmware/link.ld -Map $(OUT)/kernel.map -o $@ $(filter %.o,$^)
