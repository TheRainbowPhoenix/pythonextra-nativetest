APP_NAME := fsprobe
ifndef SDK_DIR
$(error Set SDK_DIR to the hollyhock-3 sdk directory)
endif
CC := sh4a_nofpueb-elf-g++
STRIP := sh4a_nofpueb-elf-strip
FLAGS := -flto -ffat-lto-objects -ffunction-sections -fdata-sections -O2 -Wall -Wextra -I $(SDK_DIR)/include/
all: $(APP_NAME).hh3
$(APP_NAME).o: main.cpp
	$(CC) $(FLAGS) -c $< -o $@
$(APP_NAME).elf: $(APP_NAME).o $(SDK_DIR)/libsdk.a
	$(CC) $(FLAGS) -Wl,--gc-sections -Wl,-Map,$@.map -L$(SDK_DIR) -o $@ $(APP_NAME).o -lsdk
$(APP_NAME).hh3: $(APP_NAME).elf
	$(STRIP) -o $@ $<
clean:
	rm -f $(APP_NAME).o $(APP_NAME).elf $(APP_NAME).elf.map $(APP_NAME).hh3
.PHONY: all clean
