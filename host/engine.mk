include $(SRC)/Makefile
CC := gcc
VPATH := $(SRC):$(SDK):../../host
CFLAGS := -std=gnu11 -O2 -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections -DNORMALUNIX -DLINUX -D_DEFAULT_SOURCE -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -I$(SRC) -I$(SDK)
CORE := $(filter-out doomgeneric_xlib.o,$(SRC_DOOM))
bridge: $(CORE) bridge.o audio.o
	$(CC) -Wl,--gc-sections -o $@ $^ -lm
