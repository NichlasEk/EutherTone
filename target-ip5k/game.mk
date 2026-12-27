include $(SRC)/Makefile
CC := ubicom32-elf-gcc
VPATH := $(SRC):$(SDK):../../target-ip5k
CFLAGS := -march=ubicom32v3 -std=gnu99 -Os -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections -DNORMALUNIX -DLINUX -D_DEFAULT_SOURCE -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -D__BYTE_ORDER__=4321 -D__ORDER_BIG_ENDIAN__=4321 -D__ORDER_LITTLE_ENDIAN__=1234 -I../../target-ip5k -I$(SRC) -I$(SDK)
CORE := $(filter-out doomgeneric_xlib.o,$(SRC_DOOM))
game.elf: $(CORE) audio.o runtime.o adapter.o storage.o
	$(CC) -march=ubicom32v3 -nostartfiles -nostdlib -Wl,--gc-sections,-Map=game.map,-T,../../target-ip5k/ram.ld -o $@ $(filter %.o,$^) -Wl,--start-group -lc -lm -lgcc -Wl,--end-group
	ubicom32-elf-size $@
	ubicom32-elf-objcopy -O binary $@ game.bin

adapter.o: ../../target-ip5k/frame.h
game.elf: ../../target-ip5k/ram.ld
