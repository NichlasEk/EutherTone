# EutherTone v2 med automatisk adress

Boxen fungerar som klient bakom hemroutern. I [det fysiska provet](../EXPERIMENT.md#spel-på-fysisk-npa201e) fick den en adress efter byte till WAN. Ägaren bekräftade bild, styrning och ljud. Startkoden, Ethernetdrivrutinen, DHCP, mDNS, HTTP och spelet körs på Ubicom32. Endast webbläsaren behövs på spelardatorn. [Mätresultat och aktuell kretsversion](../EXPERIMENT.md) skiljer programvarutest från fysisk uppstart.

## Första inkoppling

1. Den senaste verifierade återläsningen av U3 har prefix `7a60b754` och gäller v2. Kontrollera slutraden `PASS` i `private/install-lan.log`. Vid en återställning till `4e848c02` gäller [v1-instruktionen](../README.md).
2. På färdigmonterat och kontrollerat kort ansluts **WAN** till ett vanligt aktivt Ethernetuttag bakom hemroutern. LAN, telefonuttag och J2 lämnas tomma. Använd ordinarie matning. Undvik gästnät och isolerade portar.
3. Prova [http://euthertone.local/](http://euthertone.local/) efter cirka 30 sekunder. Namnet använder [mDNS på den lokala länken](https://www.rfc-editor.org/rfc/rfc6762.html#section-3). Tiden till första adress är inte uppmätt.
4. Om namnet inte går att slå upp, hitta **euthertone** eller **02:45:54:51:00:0c** i hemrouterns DHCP-lista. Använd `http://` följt av adressen. Den här lokalt administrerade MAC-adressen är vald för ett enda kort. Flera exemplar på samma nät behöver egna MAC-adresser och namn. Adressen i simulatortestet används bara i testet.
5. [tone.txt](http://euthertone.local/tone.txt) ger modell och signatur. Roten och [tone.html](http://euthertone.local/tone.html) ger spelklienten. Alla som når servern delar spelkontroll. Använd ett betrott hemnät. Spelet behöver ingen portöppning i routern.

På en Linux-dator med Avahi kan ett riktat namnuppslag skilja mDNS från ett problem i Firefox. Kör efter inkoppling av v2.

```sh
avahi-resolve-host-name -4 euthertone.local
getent ahostsv4 euthertone.local
```

För en frivillig kontroll efter inkoppling finns [check_device.py](check_device.py). Den vanliga spelaren öppnar bara adressen i webbläsaren. Utvecklingsprovet nedan körs från projektroten i samma Playwright-miljö som simulatorprovet.

```sh
export FIREFOX_BIN="$HOME/.cache/ms-playwright/firefox-1586/firefox/firefox"
.local/ui/bin/python lan/check_device.py
```

Om bara adressen fungerar går det att ange `--ip` följt av boxens IPv4-adress från routern. Kontrollen öppnar en egen Firefox-instans med JavaScript avstängt. Den hämtar enbart `/tone.txt` och `/` utan omdirigeringar och jämför innehållet med SHA-256 för 65 respektive 12 092 byte i återläsningen av U3 vid offset 1e6854 och 1e3914. Den skickar inga spelkommandon. Kontrollera DHCP-leasen i routern separat från namnuppslag och HTTP.

| Observation | Kontroll |
|---|---|
| Ingen länk | Kontrollera kabel, uttag, switchens portindikator, matning och montering av U3. |
| Länk men ingen ny post i routern | Bekräfta DHCP på uttaget med en annan vanlig klient. Anteckna om switchen visar 10 eller 100 Mbit/s. Kontrollera att kabeln sitter i WAN på boxen. På provkortet gav portbytet fungerande DHCP. |
| Adressen fungerar men namnet saknas | Kontrollera att dator och box finns på samma lokala nät och att multicast tillåts. Använd adressen direkt. |
| Namn eller adress finns men inget webbsvar | Prova HTTP på port 80 och /tone.txt. Kontrollera att routerns post gäller rätt MAC och är aktuell. |
| Spelsidan öppnas men spelet fastnar | Skilj första hämtningen av en bild från senare hämtningar i Firefox. Notera eventuell statuskod och feltext. |

## Bygg och verifiera utan programmerare

Utgå från [v1-bygget](../board/README.md) och de verifierade, privata filerna. Kör från projektroten. `lan/build.sh` hämtar [lwIP 2.2.1](https://github.com/lwip-tcpip/lwip/tree/77dcd25a72509eb83f72b033d219b1d40cd8eb95) med låst revision till .local/lwip. Licensen finns i [COPYING](https://github.com/lwip-tcpip/lwip/blob/77dcd25a72509eb83f72b033d219b1d40cd8eb95/COPYING). Fulla avbilder och speldata ska förbli privata.

```sh
umask 077
python3 -m unittest -q
bash lan/build.sh
python3 lan/image.py
sha256sum private/lan-candidate.bin
python3 flash_board.py plan --lan
bash lan/sim.sh
for block in app data network port
do
  .local/model/lan-sim --damage "$block"
done
python3 lan/test_link.py --cable
python3 lan/test_link.py --renew
python3 lan/test_link.py --move
python3 lan/test_link.py --frame
export FIREFOX_BIN="$HOME/.cache/ms-playwright/firefox-1586/firefox/firefox"
.local/ui/bin/python lan/test_browser.py --reset
```

Referensfilen är 4 194 304 byte med SHA-256 `7a60b754a2b24ba7829a05c22f753dba499babc84b2a729380b89933e93380f9`. `plan` använder det låsta arkivet om en tidigare installation redan sparat filen. Jämför därför också det aktuella bygget med sha256sum. En ändrad avbild behöver egen verifiering.

[sim.cpp](sim.cpp) börjar normalt vid 3ffc0098 efter DDR-initiering och ARJ-uppackning. Med `--reset` exekverar simulatorn från 60000000, med `--loader` kan det separata programmet .local/model/lan-sim börja vid 60060020. Båda lägena låter originalladdaren kopiera sin egen kod till SRAM och packa upp huvudprogrammet. Varje byte av resultatet jämförs med 7-Zips utdata. `--damage` ändrar en bit i enbart simulatorns egen minneskopia och förväntar sig att starten avbryts. SID exekverar båda trådarnas maskinkod. Modellen tillhandahåller klocka, MDIO-svar, GMAC-register och förenklade FIFO:er. [test_link.py](test_link.py) kopplar en syntetisk motpart direkt till barnprocessen via rör. Testet håller all trafik inom processen och dess barn. Ett DHCP-erbjudande, tre adresskontroller, annonsering, ARP, mDNS-svar och TCP/HTTP kontrolleras inklusive kontrollsummor. `--cable` provar en start utan kabel och tre återanslutningar. `--renew` hoppar över den första begäran och låter klienten förnya en kort tilldelning. `--frame` kontrollerar att svaret på samma bildbegäran är identiskt.

Med `--move` får klienten först en upptagen adress. Testet kräver att klienten tackar nej, försöker på nytt, får en ledig adress och svarar på nätet. Det flyttar sedan kabeln till en annan virtuell router i ett annat subnät och kontrollerar ny adress, namnsvar och webbsida utan omstart.

[test_browser.py](test_browser.py) låter Firefox göra riktiga sidhämtningar och översätter dessa med Playwright till samma isolerade TCP-klient. Testet kontrollerar klienten och kortets egen HTTP-kod. Webbläsarens ordinarie namnuppslag, fysisk länk, riktig router, oscillator, cache, GPIO-nivåer och realtidsegenskaper ingår inte. Lyckat svar på mDNS-frågan kontrolleras separat. Ingen verklig bildfrekvens kan utläsas ur simuleringen.

### Oberoende DHCP-server och vanlig Firefox-trafik

Med pkg-config och libslirp 4.9 eller senare vid bygge av simulatorn går det att göra ett andra prov. Det använder ett [virtuellt nät av samma typ som i QEMU](https://www.qemu.org/docs/master/system/devices/net.html#using-the-user-mode-network-stack). Det virtuella nätet är avskilt, IPv4 med DHCP och utan extern åtkomst. Den enda inkommande anslutningen från datorn går via 127.0.0.1 på port 5163 till gästens port 80. Detta prov använder webbläsarens vanliga HTTP-klient utan att ersätta några förfrågningar i Playwright.

```sh
.local/ui/bin/python lan/test_browser.py --router --reset
```

För ett manuellt, långsamt spelprov kan man i stället starta `.local/model/lan-sim --router --reset`, invänta meddelandet om DHCP och öppna [den lokala simulatorn](http://127.0.0.1:5163/) i Firefox. Avsluta med Ctrl+C. Datorns port används bara för simulering. På den riktiga boxen används port 80 direkt. I det manuella provet kan start och första spelbild ta var sin minut.

## Laddning och minneskarta

V1:s ompekning i sektor 6 används. När originalets laddare har packat upp huvudapplikationen går styrningen till 60190000. [boot.c](boot.c) kopierar och kontrollerar fyra block. Vid fel stannar uppstarten före nätverksstart. Vid framgång tömmer [boot.S](boot.S) datacachen och går direkt till 40450000. Den uppackade ipOS-applikationen startas aldrig på den här normala vägen. Därmed startas varken dess router, DHCP-server, administrationssidor, telefoni eller provisionering. Originalets tidiga uppstart och reservväg finns kvar i flash.

| Flashoffset | Längd i byte | Innehåll |
|---|---:|---|
| 190000 | 460 | Startkod |
| 191000 | 414 660 | Spel, ljudeffekter, webbklient och recept från v1 |
| 200000 | 1 744 488 | Komprimerade spelresurser från v1 |
| 3b0000 | 84 736 | Nätverkskod och initialiserade data |
| 3c4b00 | 1 888 | Kod för Ethernettråden |

| RAM, exklusive slutadress | Användning |
|---|---|
| 3ffc4000–3ffc8000 | OCM:s första 32 KiB-bank innehåller redan laddaren. Nätverkstråden använder ett ledigt område i samma kodbank. |
| 3ffd0000–3ffe0000 | Buffertar för 32 mottagna och 8 utgående paket. |
| Under 3ffec000 | Stack för nätverkstråden. |
| 40450000–4055e4d0 | lwIP, DHCP, mDNS, HTTP, klientbuffertar och BSS. |
| Under 40970000 | Huvudstack. |
| 40980000–40fd7e28 | Samma spelkod, heap och resurser som i [v1](../board/README.md). |

Tråd 0 kör [network.c](network.c), [http.c](http.c) och spelet. [thread.S](thread.S) startar tråd 1 för [gmac.c](gmac.c) så att mottagningen kan fortgå när spelmotorn arbetar. Bildbegäran går direkt till samma `et_route` vid 409b0f14 som i v1. Servern håller högst fem klienter och en pågående begäran per anslutning. Den svarar endast på de fasta resurserna och bildformatet i v1. Den saknar åtkomst till ipOS-filer och funktioner för flashskrivning.

## Underlag och osäkerhet

* [Familjedatabladet för IP51xx](https://datasheet.octopart.com/IP5170U-Ubicom-datasheet-181463565.pdf#page=117) avsnitt 5.11, 5.13, 7.5, 7.6 och 7.12.1 beskriver OCM, timer, gemensamma portregister och GMAC. IP5100U är avläst från U1. Databladets beställningstabell gäller andra modeller i familjen.
* I den privata reservapplikationen pekar beteckningen eth_wan_ vid filoffset 2f1f9 och anropen vid 4000392c på PHY-adress 3. Rutinen 40003478 använder PI10 som MDIO och PI11 som MDC. 40004268 sätter upp port F vid 02005000 i MII-läge. Huvudapplikationens 40011ee8 har motsvarande konfiguration. WAN bekräftades som fungerande port på det här kortet. Märkningen finns också i [Bahnhofs inkopplingsanvisning](https://manuals.plus/m/ac088d7339db3b06658a533e2714d3834ac7f3cb3f9c666b410c434d6bed927b.pdf).
* [RTL8201CP](https://docs.rs-online.com/018c/0900766b80bfd63c.pdf#page=24) avsnitt 7.4 beskriver automatisk förhandling. [phy.c](phy.c) kontrollerar länkstatus två gånger per mätning, läser annonserade hastigheter och väljer 10 eller 100 Mbit/s. Vid sex uteblivna MDIO-svar provas 100 Mbit/s full duplex. Adress måste fortfarande tilldelas av DHCP. Systemtid antar en 12 MHz-referens för MPT. Den är inte uppmätt.
* Adressen delas ut enligt [DHCP](https://www.rfc-editor.org/rfc/rfc2131.html). Ingen fast adress är inbyggd i v2. För en annan enhet på samma nät behövs en annan lokalt administrerad MAC och ett annat värdnamn.

## Programmering och återställning

Följ [TL866A-anvisningarna](../programmer/README.md) och bekräfta monterad krets innan ström slås på. Alla kommandon nedan är separata åtgärder. Installation kräver att den fysiska kretsen exakt matchar den verifierade v1-avbilden. Programmets första åtgärd är fullständig läsning och jämförelse. `--lan` anger övergång mellan v1 och v2.

```sh
python3 flash_board.py install --lan --confirmed straight-top --sha256 7a60b754a2b24ba7829a05c22f753dba499babc84b2a729380b89933e93380f9
```

Sektor 59 och 60 skrivs på tidigare ledigt utrymme. Hela kretsen verifieras före aktivering. Sektor 25 innehåller startkoden tillsammans med början av spelprogrammet och behöver raderas och byggas upp på nytt. Första sidan läggs tillbaka sist. Programmeraren gör sedan en ny matningscykel, läser alla 4 MiB och sparar resultatet som private/readback-*.bin. Om en känd installation avbrutits kan `resume` ersätta `install`. För enbart kontroll används `verify`. Okända sidor medför stopp.

För att återgå från v2 till v1 med extern programmerare, använd följande separata kommando. Det tar bort DHCP-bygget. För att därefter återgå till fabriksavbilden används [v1-återställningen](../board/README.md#programmering-och-återställning) utan `--lan` och med originalets hash.

```sh
python3 flash_board.py restore --lan --confirmed straight-top --sha256 4e848c029e08e45bc7b3b7fd5dd226aaa7515124738275a902c021fe8ef16cf3
```
