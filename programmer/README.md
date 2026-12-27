# TL866A med OD4, SBIN och valfri PP256

Kör från projektroten. Anslut aldrig målchipet vid byte av programmerarens applikation. TL866A har en egen PIC och bootloader. Följande gäller bara den redan konverterade TL866A med Open-TL866 och OD4 i detta projekt. För avläsning räcker NCAP och SCAP. Om även SPCAP svarar M25P32 PP256 V1 finns skrivstödet redan installerat.

Bygget använder XC8 1.45 i /opt/microchip/xc8/bin, CMake, patch och Git. Basen är [Open-TL866](https://github.com/JohnDMcMaster/open-tl866/tree/58f889638992d6a06a94e842fa8efa0a52c407a4) med EutherPrints OD4-filer från Dumma_HP/programmer. LAT-ändringen bevarar styrsignalernas utgångsvärden. EutherTV:s läsare gav den raka ZIF-kopplingen. SBIN bygger vidare på OD4:s RAM-buffertar, tabell-CRC och binära USB-överföring. Inget MX25PROG ingår.

```sh
bash programmer/build.sh baseline
bash programmer/build.sh
bash programmer/build.sh page
```

Varje byggkommando skriver ut sökväg och SHA-256. Spara basversionen som private/od4.hex och kombinationen som private/combo.hex och skrivversionen som private/page.hex utan att skriva över befintliga filer. Kontrollera båda med IntelHex, pyusb, pyserial och Python 3. install.py utan argument arbetar offline. Den kräver de exakta hashvärdena och bara PIC-applikationsområdet 0x1800–0x1fbff.

```sh
export PYTHONPATH="$PWD/.local/open/py:$PWD/.local/deps"
python3 programmer/install.py
```

Endast vid avsiktligt applikationsbyte med helt tom sockel och stabil USB. boot.py kräver viloläge, högimpedans och OD4. Vänta på 04d8:e11c och konfiguration 1. Vid USB-fel före överföring, verifiera först USB-enheten och bootloaderns status på nytt. Använd aldrig dessa steg med flashadaptern monterad.

```sh
python3 programmer/boot.py --empty-zif
# Vänta på färdig USB-anslutning i bootloaderläge.
python3 programmer/install.py --empty-zif combo
# Vänta på 1209:8661.
python3 read_flash.py empty --confirmed empty
```

För återställning av den tidigare applikationen välj od4 i stället för combo. Efter återställning ska NCAP svara NBIN TSOP40A OD4 och SCAP saknas. Läsaren kräver kombinationsversionen. Inga installationskommandon ingår i läsaren.

SBIN F000–F3FF gör en SPI-transaktion med 03 och tre adressbyte, 64 USB-paket à 64 byte, sedan tre adressekobyte och två CRC-byte i big-endian. R använder externa motstånd och växlar bara mellan låg nivå och högimpedans. SPI-rutinen kontrollerar riktningar, styrnivåer och matningens aktiveringsbitar. Den kan inte mäta spänning eller verifiera fysisk placering. PIC-klockan 48 MHz ger nominellt 3 MHz inom de utrullade bitgrupperna i F-läge. Pauser mellan byte och USB-avbrott tillkommer.

## Version för skrivfasen

Alla tre binärerna är lokala PIC-applikationer. Basen och kombinationsbygget behålls för återställning.

| Variant | SHA-256 för applikationens HEX |
|---|---|
| od4 | `c5a80ea1f6b4746b67ed733b8fbc928e1c2ccdbbacfc83864476f2a8ee50331b` |
| combo | `57801a67a0949ac5ff9d3a6c1af01f7ade51a3cf95b28d60542bc6ab4d39e7ca` |
| page | `ba17ff3b46e2ac893a0b00d8101b7e8c22589e85e721d78164db8b100bb95dc8` |

Välj `page` som sista argument till installationskommandot ovan för den här varianten. Kör `python3 page_spi.py --empty-zif` och `python3 read_flash.py empty --confirmed empty` med tom ZIF efteråt. Den gamla programmerarversionen är sparad. Det finns ingen funktion för massradering i det nya SPI-protokollet. Det generella bitbang-gränssnittet finns kvar.

SCHK och SPP tar tre adressbyte, en hel sida à 256 byte samt CRC16-CCITT med startvärde ffff som versal hex. CRC omfattar även ett inledande byte, 00 för kontroll och 02 för skrivning. SCHK kör aldrig SPI. SPP kräver rätt benriktningar, rätt matningsläge, 20 20 16, tomma skyddsbitar och klar krets. Endast sidjusterade adresser i sektorer 6–63 accepteras. Den första skrivningen föregås på värdsidan av en hel läsning. Programmeraren kontrollerar WEL och WIP för varje sida. Den verkliga sektorraderingen D8 ligger i `page_spi.py`, åtskild från `read_flash.py`. Se [kortbygget](../board/README.md) för ordningsföljd och återställning.
