include $(SRC)/Makefile
CC := ubicom32-elf-gcc
VPATH := $(SRC):$(SDK):../../board:../../target-ip5k
CFLAGS := -march=ubicom32v3 -std=gnu99 -Os -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections -DNORMALUNIX -DLINUX -D_DEFAULT_SOURCE -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -D__BYTE_ORDER__=4321 -D__ORDER_BIG_ENDIAN__=4321 -D__ORDER_LITTLE_ENDIAN__=1234 -I../../target-ip5k -I$(SRC) -I$(SDK) -I. -DET_BOARD
ASFLAGS := -march=ubicom32v3
CORE := $(filter-out doomgeneric_xlib.o,$(SRC_DOOM))
bridge.o: ../../board/bridge.c client.h
	$(CC) $(CFLAGS) -Wall -c $< -o $@
board.elf: $(CORE) audio.o runtime.o adapter.o storage.o bridge.o entry.o ../../board/board.ld
	$(CC) -march=ubicom32v3 -nostartfiles -nostdlib -Wl,--gc-sections,-Map=board.map,-T,../../board/board.ld -o $@ $(filter %.o,$^) -Wl,--start-group -lc -lm -lgcc -Wl,--end-group
	ubicom32-elf-size $@
	ubicom32-elf-objcopy -O binary $@ board.bin
