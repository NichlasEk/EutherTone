LW := ../lwip/src
VPATH := ../../lan:$(LW)/core:$(LW)/core/ipv4:$(LW)/netif:$(LW)/apps/mdns
CC := ubicom32-elf-gcc
CFLAGS := -march=ubicom32v3 -std=gnu99 -Os -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections -D__BYTE_ORDER__=4321 -D__ORDER_BIG_ENDIAN__=4321 -D__ORDER_LITTLE_ENDIAN__=1234 -I../../lan -I$(LW)/include -Wall -MMD -MP
ASFLAGS := -march=ubicom32v3
OBJECTS := network.o http.o phy.o thread.o gmac.o init.o def.o inet_chksum.o ip.o mem.o memp.o netif.o pbuf.o stats.o sys.o tcp.o tcp_in.o tcp_out.o timeouts.o udp.o acd.o dhcp.o etharp.o icmp.o igmp.o ip4.o ip4_addr.o ethernet.o mdns.o mdns_domain.o mdns_out.o
gmac.o: CFLAGS += -O2
network.elf: $(OBJECTS) ../../lan/network.ld ../board/board.elf
	$(CC) -march=ubicom32v3 -nostartfiles -nostdlib -Wl,--gc-sections,-Map=network.map,-T,../../lan/network.ld,--defsym,et_route=0x$(shell ubicom32-elf-nm ../board/board.elf | awk '$$3=="et_route"{print $$1}') -o $@ $(OBJECTS) -Wl,--start-group -lc -lgcc -Wl,--end-group
	ubicom32-elf-size $@
	ubicom32-elf-objcopy -O binary --remove-section=.port $@ network.bin
	ubicom32-elf-objcopy -O binary --only-section=.port $@ port.bin
-include $(OBJECTS:.o=.d)
