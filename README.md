# EutherTone

**Doom kör på en Ping Communication NPA201E.** Telefonadapterns Ubicom IP5100U kör spelmotorn, renderar bilder och skickar ljudeffekter över Ethernet. Webbläsaren visar Hangar (E1M1), spelar upp ljudet och skickar tillbaka knapptryckningar. I pausmenyn finns receptet på Växeltoast.

**By Apothic TECH and Astra** · [English overview, gameplay screenshots and board photo](media/README.md)

[![EutherTone på den fysiska telefonadaptern. Korridoren i Hangar och telefonknapparna i Firefox.](media/hangar.png)](media/README.md)

## Spela på den färdiga boxen

Anslut **WAN** till ett vanligt nätverksuttag bakom hemroutern. Boxen får en egen IPv4-adress via DHCP. Öppna **[http://euthertone.local/](http://euthertone.local/)** på samma nät. Ingen separat server eller telefon behövs.

Den 27 december 2026 bekräftade ägaren bild, styrning och ljud på det fysiska kortet efter byte till WAN. Firefox hämtade båda webbsidorna via namn och IP-adress. Kontrollsummorna för båda svaren stämde med återläsningen av U3. Se [hårdvaruprovet](EXPERIMENT.md#spel-på-fysisk-npa201e), [DHCP-versionen v2](lan/README.md) och [grundbygget v1](board/README.md).

Repot innehåller källkod, byggskript, tester och mätresultat. Fullständiga flashavbilder, enhetens privata konfiguration och spelmaterial hålls lokalt. En ny byggmiljö behöver en egen verifierad avläsning och den lokala EutherTV-källan för spel och SDK.

## Versioner och inkoppling

| Version | SHA-256 börjar med | Kabel från NPA201E | Adress i Firefox |
|---|---|---|---|
| v2, fristående DHCP-klient | `7a60b754` | **WAN** till ett aktivt uttag på hemrouterns lokala nät | [euthertone.local](http://euthertone.local/) eller boxens tilldelade IPv4-adress |
| v1, ipOS och webbtillägg | `4e848c02` | **LAN** direkt till en separat dator med automatisk IPv4 | [192.168.176.1/tone.html](http://192.168.176.1/tone.html) |

1. Dra ur programmerarens USB före urtagning av adaptern. Montera U3 på strömlöst kort. Kontrollera pinne 1 och lödfogarna. Använd ordinarie matning och lämna telefonuttagen och J2 fria.
2. För **v2** används en enda kabel. Lämna LAN-porten tom. Välj ett vanligt hemnätsuttag bakom routern, aldrig inkommande operatörsanslutning. Uttaget ska ha DHCP och kunna nå datorn. Vänta ungefär 30 sekunder på länk, adress och namn. Öppna [startsidan](http://euthertone.local/) från samma nät. Ingen dator behöver agera spelserver.
3. Om namnet inte fungerar, leta i hemrouterns enhetslista efter `euthertone` eller `02:45:54:51:00:0c`. Skriv `http://` följt av tilldelad adress i Firefox. Sökvägen `/tone.txt` ger ett kort svar med modell och signatur. Se [felsökning](lan/README.md#första-inkoppling).
4. Välj **Spela med ljud**. Knapparna 2/8 går framåt och bakåt, 4/6 svänger, 5 skjuter, 0 öppnar. WASD, piltangenter, mellanslag och E fungerar också. P pausar. Öppna **Pausmat · Växeltoast** för att läsa receptet.
5. Alla webbläsare delar samma spelomgång. **Börja om** påverkar därför alla som har spelet öppet.

För **v1** används ett separat direktprov. Håll WAN tom. Anslut aldrig v1:s LAN-port till det ordinarie hemnätet eftersom boxen kan dela ut adresser. Prova [tone.txt](http://192.168.176.1/tone.txt) och [tone.html](http://192.168.176.1/tone.html). Standardadressen förekommer i originalflash vid 0x30005. Om datorn får en annan gateway används den enligt [manualen](https://manuals.plus/m/da0f3fa10f8bdb34e1987f17e266c9a0b06290c2a6bf9adb212ef3ab51b3c0b5.pdf). Ordinarie webbåtkomst och eventuell inloggning gäller i v1.

Lokalt utvecklingsprov på datorn finns på [port 5161](http://127.0.0.1:5161/) med datorns motor och [port 5162](http://127.0.0.1:5162/tone.html) med Ubicom32-kod i SID. Båda använder loopback. Servern för 5162 förmedlar filförfrågningar till SID för v1. Det fristående provet av v2 körs med [lan/test_browser.py](lan/test_browser.py).

## Hårdvara och koppling

Kortrevision 0C, daterad 2008-05-23 enligt ägaren. Märkningarna nedan bygger på närbilder av kortet.

| Position | Krets | Bedömning |
|---|---|---|
| U1 | Ubicom IP5100U, 21DH0922AA | Tydlig märkning. Klocka och tillgänglig trådtid är omätta. |
| U3 | ST 25P32V6P | M25P32, SO16, 4 MiB. ID och tre hela läsningar bekräftade. |
| U4 | Zentel A3S56D40ETP-G5 | [256 Mbit, 16M × 16](https://manuelstechniques.com/files/AVR3600.pdf#page=156), nominellt 32 MiB DDR. Layouten håller sig inom 16 MiB. |
| U26/U27 | Realtek RTL8201CP | Två [10/100-PHY](https://docs.rs-online.com/018c/0900766b80bfd63c.pdf#page=20). Faktisk länkhastighet återstår att mäta. |
| U29 och möjligen U30 | Silicon Labs Si3215 | U29:s märkning och strängar i ipOS stöder [ProSLIC](https://www.mouser.com/datasheet/2/368/Si3215-276819.pdf#page=23). U30 är inte tydligt avläst. |
| J2 | 2 × 5 lödpunkter | Funktion, nivåer och stiftordning okända. Inga anslutningar. |

Märkningen 25P32V6P är förenlig med M25P32-VMF6P enligt [Micron TN-12-24, tabell 3](https://www.alliancememory.com/wp-content/uploads/pdf/flash/AllianceCoC-including_tn1224_Micron-spi_Flash-marking_27July2020_v1.pdf#page=9). Bandförpackningsvarianten har samma märkning.

[ST M25P32](https://media.digikey.com/pdf/Data%20Sheets/ST%20Microelectronics%20PDFS/M25P32.pdf) figur 3 och tabellerna för instruktioner, RDID och DC-nivåer ger SO16, 2,7–3,6 V, 64 sektorer à 64 KiB, 4 194 304 byte totalt. ID ska vara 20 20 16. Kontrollera ledningsvägarna med USB urkopplad. Tabellen förutsätter rak adapter med första kontaktparet vid spaken, sedd uppifrån. En bredare adapter kan ha fler oanvända rader. DU lämnas oanslutna.

| Chip | Signal | ZIF | Funktion i läsaren |
|---|---|---|---|
| 1 | HOLD# | 1 | hög |
| 2 | VCC | 2 | v 0, mät verklig nivå |
| 3–6 | DU | 3–6 | högimpedans |
| 7 | S# | 7 | låg under transaktion |
| 8 | Q | 8 | MISO, ingång på TL866A |
| 9 | W#/VPP | 33 | låg, VPP av |
| 10 | VSS | 34 | jord |
| 11–14 | DU | 35–38 | högimpedans |
| 15 | D | 39 | MOSI |
| 16 | C | 40 | klocka, vila låg |

Hög ingång får enligt DC-tabellen vara högst VCC + 0,4 V. Absolutgränsen VCC + 0,6 V är ingen driftpunkt. WP# skyddar inte ensam arrayen. Läsaren använder endast 9F och 03, aldrig skrivaktivering. Programmerarens allmänna bitbangfunktioner finns kvar. Flytta aldrig adapter eller krets med USB ansluten. Vid abrupt avbrott kan matningen ligga kvar.

Fas 1 var strikt skrivfri. Efter verifierad backup gav ägaren uttryckligt tillstånd att använda det ursprungliga exemplaret för kortbygget. Skrivning görs separat med [flash_board.py](flash_board.py). Skriptet `read_flash.py` är fortsatt skrivfritt.

## Avläsning av ett orört exemplar

Använd den kombinerade TL866A-versionen i [programmer](programmer/README.md), Python 3 och pyserial. Bekräfta först placering och nivåer. Argumentet straight-top är en manuell bekräftelse. Varje läsning slår själv till och från matningen. Läget --passive kräver separata externa pull-up-motstånd till VCC på HOLD#, CS#, MOSI och CLK. Kontrollera signalnivåer och stigtider separat för den kopplingen.

```sh
umask 077
mkdir -p private
python3 -m unittest -v
python3 read_flash.py id --confirmed straight-top
python3 read_flash.py read --confirmed straight-top --output private/read1.bin
python3 read_flash.py read --confirmed straight-top --output private/read2.bin
python3 preserve.py
python3 inspect_flash.py private/work.bin > private/map.txt
python3 unpack.py
python3 webfs.py
```

Använd en ny privat katalog för en ny bevarandekörning. `preserve.py` skyddar befintliga kopior. `unpack.py` kräver 7-Zip med ARJ-stöd och rätt originalhash. `webfs.py` gör en separat, okomprimerad förhandsvisning av det tidiga webbprovet. Två ID per läsning, 1 024 block med adresseko och CRC16-CCITT samt 16 byte via separat långsam SPI vid 0x000000, 0x123000 och 0x3ffff0. CRC gäller USB-data. Den upptäcker inte systematiska elektriska fel före programmerarens CRC-beräkning. Samma enhet för två filer ger ingen redundans mot diskfel. Håll alla avbilder och extrakt privata, även konfigurationssektorerna.

## Verktyg och egen kod

[IP51xx-databladet](https://datasheet.octopart.com/IP5170U-Ubicom-datasheet-181463565.pdf#page=17) anger 32-bitars instruktioner, big-endian, tio hårdvarutrådar, start vid 0x60000000, intern SRAM 192 KiB och DDR-fönster från 0x40000000. Den här utgåvans beställningstabell gäller IP5160U och IP5170U. Vi använder den som familjereferens. Frekvenser och specifika elektriska värden för IP5100U behöver egen verifiering. [Linux-portens Makefile](https://github.com/jameshilliard/ubicom32/blob/378f930f9d77a3c37c8043632bde3ad6d8e4b222/ubicom-linux-dist-3.2.1/linux-2.6.x/arch/ubicom32/Makefile) kopplar IP5K till ubicom32v3. Använd -m ubicom32dsp för rådata med denna binutils.

```sh
bash build-cross.sh
bash net/check.sh
.local/cross/bin/ubicom32-elf-objdump -D -b binary -m ubicom32dsp -EB \
  --adjust-vma=0x60000000 --stop-address=0x60000400 private/work.bin > private/reset.dis
```

Bygget behöver Git, GCC, GNU make, flex, bison, GMP och MPFR med utvecklingsfiler. Det bygger binutils 2.19 och GCC 4.4.1 för fristående C lokalt. Kör sedan `bash host/lib.sh` för newlib och libgcc. Se [byggordningen](board/README.md). [CodeLinaros spegel](https://github.com/CodeLinaro-mirror/external-ubicom_ubicom32-toolchain/tree/90b6f7a340f409a9f94295c3b7f4f783fdb558ef/src) har GCC men saknar bl.a. gas och bfd i den undersökta revisionen. [Ubicom-distributionen](https://github.com/jameshilliard/ubicom32/tree/378f930f9d77a3c37c8043632bde3ad6d8e4b222/ubicom-linux-dist-3.2.1) innehåller utvecklingskort för IP5160, Linux, uClibc och U-Boot. Ingen belagd NPA201E-konfiguration.

### Tidigare nätprov

[net/tone.c](net/tone.c) delar upp en syntetisk 320 × 200 indexbild i 50 UDP-nyttolaster om 1 290 byte. Vid 15 bilder/s blir det 7,74 Mbit/s före nätverkspåslag. `bash net/sim.sh` kör bild, inmatning och minispel i SID. Det här är ett separat prov. Kortbygget använder HTTP för att webbläsaren ska klara sig utan en UDP-brygga.

[U-Boots Ethernet-drivrutin](https://github.com/jameshilliard/ubicom32/blob/378f930f9d77a3c37c8043632bde3ad6d8e4b222/ubicom-linux-dist-3.2.1/u-boot/drivers/net/ubi32_eth.c) söker eth_lan och eth_wan i en Ubicom-enhetstabell och använder delade köer. Motsvarande gränssnitt i ipOS är inte belagt. Första versionen använder kortets egna drivrutiner. [DHCP-versionen](lan/README.md) har en egen drivrutin för port F.
