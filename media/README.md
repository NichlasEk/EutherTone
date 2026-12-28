# Doom on a VoIP phone adapter

**EutherTone · Ping Communication NPA201E · By Apothic TECH and Astra**

We had a box with two phone jacks and no phone. We put the keypad in a browser and made the 5 key fire the pistol.

## Hangar on the real hardware

The adapter runs [doomgeneric](https://github.com/ozkl/doomgeneric) on its Ubicom IP5100U. One hardware thread runs the game and renders 320 × 200 frames. A second thread handles Ethernet. The browser displays the frames, plays sound effects and sends input back to the adapter.

![Hangar with 50 rounds and the browser's telephone keypad on the right](hangar.png)

The two screenshots came from the hardware playtest on 27 December 2026. The second view shows 36 rounds remaining. We tested movement, shooting and sound. We have yet to test the level exit.

![A different view of Hangar after firing, with 36 rounds left](gameplay.png)

The keypad also lets you walk, turn and open doors. The link underneath the game opens a recipe for **Växeltoast**, a grilled sandwich with Västerbotten cheese, mushrooms and apple.

## Inside the adapter

Our shareware WAD was 4,196,020 bytes. The entire SPI flash chip holds 4,194,304 bytes. We kept just E1M1 and compressed the game data with LZ4. That left room for the engine, our Ethernet driver and the web interface on the original chip.

<a href="ip5100u.png"><img src="ip5100u.png" width="520" alt="Board close-up showing the Ubicom IP5100U and two Realtek Ethernet PHYs"></a>

The box acquired an address on our home network through its **WAN** port. We retrieved the game page in Firefox using both `euthertone.local` and the assigned IP address. Both copies matched the page read back from the chip.

[Hardware test log](../EXPERIMENT.md#spel-på-fysisk-npa201e) · [Ethernet driver](../lan/gmac.c) · [HTTP server](../lan/http.c) · [Browser client](../host/play.html) · [Build notes](../lan/README.md)

The repository contains source code and build instructions. The original firmware, complete flash images and game data stay on the owner's machine.
