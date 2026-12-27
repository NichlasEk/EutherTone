# EutherTone • experiment 2026-12-27

Projekt [NichlasEk/EutherTone](https://github.com/NichlasEk/EutherTone), gren `main`. Alla offset nedan är hexadecimala från filens början och ett slutvärde är exklusivt. Virtuella adresser har åtta hexsiffror. Rå avbilder, konfiguration, enhetsuppgifter, spelmaterial och extrakt ligger utanför Git. Publicera inte dessa filer eller en färdig kortavbild.

## Vad som är verifierat

| Prov | Resultat | Begränsning |
|---|---|---|
| Identifiering | Upprepade RDID 20 20 16, 4 MiB | Mätningen av hög nivå på S# var ungefärlig. |
| Bevarande | Två separata avläsningar, en tredje efter ommontering och en ytterligare hel kontroll före programmering. Samtliga lika. | Återställning till fysisk krets är inte provad. |
| Arkiv och filsystem | Två ARJ1-arkiv, kontrollerade CRC och fullt sammanhängande webbträd | Adresser som webbläsaren får öppna avgörs även av ipOS. |
| Ubicom32 | Korsbygge för v3. SID kör motor, filuppslag, bild, knappar och PCM. | Modellen mäter inte faktisk CPU-tid, DDR, cache, realtidstrådar, PHY eller LAN. |
| Firefox | Inmatning, ljudnivå, recept, paus och omstart via lokal HTTP-brygga till Ubicom32-koden | Simulatorprovet omfattar klienten och det modellerade kortet. |
| Programmering U3, v1 | PASS. 35 sektorer verifierade och 4 194 304 byte identiska med kandidaten efter ny matningscykel. | U3 låg i den externa adaptern. |
| DHCP och HTTP, v2 | SID kör två trådar. DHCP, förnyelse, namnuppslag, ARP, TCP och Firefox med spelkontroll fungerar på den simulerade länken. | Förnyelse och adresskonflikt är enbart provade i simulatorn. |
| Programmering U3, v2 | PASS. 581 programmerade sidor i tre sektorer. Alla 4 194 304 byte stämmer efter ny matningscykel. | U3 låg i den externa adaptern. |
| NPA201E, v2 | **Fysiskt spelprov godkänt.** Automatisk IPv4 på WAN, mDNS och HTTP i Firefox. Ägaren bekräftar bild, styrning och ljud i E1M1. | [Resultat på kort](#spel-på-fysisk-npa201e). Bildfrekvens och länkhastighet är omätta. |

## Programmerare och bevarande

Ursprunglig TL866A körde EutherPrints OD4. XC8 1.45 återskapade den lokala applikationen från källkod. Den bevarade versionen är ett reproducerat bygge, ingen oberoende PIC-avläsning. Med ägarens tillstånd och tom sockel byttes PIC-applikationen mot OD4 + SBIN. Första gången uppstod USB-fel -71 före överföring. Efter ny USB-konfiguration bekräftades TL866A i bootloaderläge tre gånger. Överföringen av 1 936 applikationsblock lyckades. SCAP och NCAP svarade efteråt. Ingen ny NAND-krets provades.

Adaptern på fotot är längre än kapseln. Chippet satt vid första kontaktparet. Ägaren kontrollerade genomgång och rak koppling. På tom sockel rapporterades omkring 3,4 V på matning och flera signaler, något högre på ZIF 7 och inget värde på 33. Exakt spänning eller översläng under last är inte verifierad. Vid första försöken svarade MISO FF, sedan 00 med ändrad bias och åter FF. Det är förenligt med en flytande ledare. Orsaken fastställdes inte. Efter kontaktkontroll lästes förväntat ID konsekvent.

I F-läge med W# låg, VPP av och en ny matningscykel per läsning tog 1 024 block à 4 096 byte ungefär 23,62 s per avbild inklusive tre långsamma stickprov. USB-ramen har ett adresseko och CRC16-CCITT. Varje läsning jämförs separat. VDD och VPP stängdes av och ZIF återgick till högimpedans. Inga raderingar eller skrivningar gjordes under undersökningen.

| Fil | Storlek | SHA-256 |
|---|---:|---|
| `private/read1.bin`, `read2.bin`, `original.bin`, `recheck.bin` | 4 194 304 | `ec41cb3b5dbc9ea3207175c6ac1db67e319b3198860119e01d4cf3ffb838ca91` |
| `private/fallback.bin` | 207 072 | `a01b6c3fa59992bffb247e2823f09d777f4883fadaee7eaf2b7dd2a367071690` |
| `private/main.bin` | 4 102 720 | `b192306bdd18023416aa9bccd27e01a426cf197e679f80bfe1df18b830118b04` |

Katalogen `private` har läge 0700. De tre arkivkopiorna är 0400. Arbetskopian `private/work.bin` är 0600. Ytterligare en bytejämförd kopia med egen kontrollsumma ligger på en annan lokal disk i `/run/media/nichlas/Kingston1TB/EutherTone-backup-20261227/NPA201E-0C-M25P32.bin`.

```sh
(cd private && sha256sum -c SHA256SUMS)
(cd /run/media/nichlas/Kingston1TB/EutherTone-backup-20261227 && sha256sum -c SHA256SUMS)
cmp private/original.bin private/recheck.bin
```

## Flashkarta och start

`python3 inspect_flash.py private/original.bin` hittar startmarkören och båda ARJ1-arkiven automatiskt. Både arkivhuvud och filhuvud har kontrollerad CRC32. `unpack.py` verifierar också utpackad längd och CRC32 för själva innehållet. I ett separat omprov gav 7-Zip två byteidentiska extrakt. Arkivens innehåll och placering stämmer mellan original, v1 och v2.

| Intervall | Observation |
|---|---|
| 000000–00526c | Ubicom32 startkod. Signatur c9008765 vid 0001e0. |
| 00526c–01dbe9 | Troligt nödprogram. ARJ metod 1, data 00531d, 100 552 komprimerade byte. CRC32 ae6059d1. |
| 01dbe9–060000 | Delvis FF och delvis enhetsspecifika data, bland annat adressen 192.168.176.1 vid 030005. Exakt sektorfunktion är okänd. |
| 060000–063880 | Ordinarie startprogram, DDR-initiering och SRAM-laddare. Signatur c90055aa. |
| 063880–184b89 | Huvudprogrammet. ARJ metod 1, data 063931, 1 184 340 komprimerade byte. CRC32 44a69979. |
| 184b89–400000 | Samtliga 2 602 103 byte var FF i originalet. Från 190000 ryms 39 hela sektorer. Det här visar innehållet vid läsning. Senare användning av sektorerna är inte fullständigt känd. |

Big-endian 32-bitars instruktioner vid 60000000 ger en sammanhängande resetkedja. Först en sökning i 4 KiB-steg till 60200000 efter c90055aa. Enda träffen ligger vid 60060000. Andra sökvägar finns, inklusive c9008765 i de första 64 KiB. Strängar och nätkod stöder hypotesen om en separat nödstart. U-Boot som aktiv laddare är inte belagt.

Ordinarie start kopierar 060ea8–063820 till 3ffc0000 och 063820–063880 till 3ffc8000. Laddaren får 60063880 i d0. Anrop vid 3ffc0038 och 3ffc0064 tolkar rubriker respektive packar upp till 40000000. Vid 3ffc0098 sparas ett justerat slutvärde i d15. Anropet vid 3ffc00a0 går via a4. [Kortbygget](board/README.md) använder denna övergång.

IP5100U är tydligt avläst på U1. IP5160U var en tidig gissning. Se [familjedatabladet](https://datasheet.octopart.com/IP5170U-Ubicom-datasheet-181463565.pdf) avsnitt 3, 5.4, 5.7, 6.4 och 7.13. Tabellvärden i originalet från 060e28 ger 02010c0e och 2d0a0302 vid index 2 och 12. Med familjens registertolkning blir det 14−2 radbitar och 12−3 kolumnbitar. Med fyra banker och 16-bitars databuss motsvarar detta 16 MiB. ipOS anger också 40545c00–41000000 som yttre heap. Märkningen på U4 indikerar dubbla den kapaciteten. Aliastest och mätning på kort saknas. Därför används bara den nedre delen. J2 saknar belagd koppling. Ubicoms debuggränssnitt har bland annat TSCK, TSI, TSO och TSSN. Anta ingen standardkoppling för UART eller JTAG.

```sh
umask 077
odump=.local/cross/bin/ubicom32-elf-objdump
"$odump" -D -b binary -m ubicom32dsp -EB --adjust-vma=0x60000000 --stop-address=0x60006000 private/work.bin > private/reset.dis
"$odump" -D -b binary -m ubicom32dsp -EB --adjust-vma=0x60000000 --start-address=0x60060000 --stop-address=0x60064000 private/work.bin > private/second.dis
dd if=private/work.bin of=private/stage.bin bs=1 skip=$((0x60ea8)) count=$((0x2978)) status=none
"$odump" -D -b binary -m ubicom32dsp -EB --adjust-vma=0x3ffc0000 private/stage.bin > private/stage.dis
"$odump" -D -b binary -m ubicom32dsp -EB --adjust-vma=0x40000000 --stop-address=0x40128600 private/main.bin > private/app.dis
```

## Programvara och resurskatalog

I det uppackade huvudprogrammet finns versionssträngarna `npa201e-6.0.1-staging-r30133` vid 12bcaf, Owera SIP SDK 6.0.1 vid 13891d och Ubicom IPOS 7.10 (0 1140) vid 1d929c. IP5K förekommer vid 1b2c90, Si3215 vid 138133. Enstaka ord som Linux, FAT16 eller IP3K är otillräckliga för att identifiera operativsystem, filsystem eller modell.

Kataloghuvudet börjar vid 16ddf8 med b0f5b0f5. Antalet 188 vid 16ddfc följs av poster från 16de00. Varje post är 160 byte med åtta big-endian-ord och 128 byte namn. Fälten motsvarar typ, förälder, föregående post, sista barn, möjlig tidsstämpel, dataoffset, längd och längd avrundad till 32 byte. Data börjar vid 175380 och slutar vid 3e9a40. Alla 9 kataloger inklusive roten och 179 filer nås exakt en gång. Bland filerna finns 87 SHTML, 13 JS, 18 GIF och 2 PNG. Hantera katalogen privat.

Förprovet `python3 webfs.py` ersätter enbart /test.shtml i en separat okomprimerad fil. Sidstorlek 2 447 av 2 817 byte. SSI-uttrycket för drifttid bygger på /Status/Device_Info.shtml och är oprövat på kortet. Denna fil används inte vid programmering.

## Spelprov

Den lokala EutherTV-källan kontrolleras med SHA-256. En privat arbetsfil behåller E1M1, gemensamma resurser och digitala ljudeffekter. Inga musiklumpdata medföljer i arbetsfilen. Full WAD är 4 196 020 byte. Arbetsfilen är 3 112 488 byte, SHA-256 `420af16f155d123c318f4a352d341b3fdce6acd8a65219bc7974b8b0bc5fe94e`. LZ4 HC i 48 block om högst 64 KiB med längdfält ger 1 744 486 byte.

Första SID-körningen var för kort för att passera bildövergången. Vid 90 bilder var samtliga bildkontrollsummor och ackumulerade räknare av ljudbyte skilda från noll identiska mellan filmatning från värden och LZ4 i modellerad flash. Ingen fullständig bitjämförelse av ljudströmmen gjordes. Den uppackade WAD-filen i modellerat RAM jämfördes byte för byte. Filåteranrop till värddatorn spärrades i det packade provet.

Målbygget använder 2 MiB spelzon och hoppar över den blockerande bildövergången. 55 unika bildhämtningar, med dubblettanrop, gav E1M1, 50 → 49 skott kvar, ändrad position och vinkel, 79 964 ljudbyte skilda från noll och lägsta observerade stackadress 40fff720. Firefox fick toppvärde 0,25 i ljudbufferten, fungerande skott, gång, sväng, omstart, receptpaus och en mobilvy på 375 CSS-pixlar. Ljudprov avser data och Web Audio, ingen akustisk mätning.

SID går från den uppackade applikationen och SRAM-överlämningen. Vid simulerad skada på spelet eller de packade resurserna startades överlämningen med orörd ipOS-kod. Med rätt innehåll ändrades exakt sex instruktionsord i RAM. 256 kommandon för cacheåterskrivning observerades. Modellen svarar på kontrollregistren och ger ingen garanti för verklig cachekoherens. Kataloginitiering, filuppslag, öppning och läsning kördes med originalets funktioner och modellerade minnesprimitiver. En ursprunglig PNG kontrollerades byte för byte. En värdprocess förmedlar HTTP till filsystemet. Den fysiska TCP/IP-stacken, rättigheter och MIME-hantering är ännu oprövade.

## Skrivfas efter ägarens godkännande

Ägaren godkände att använda originalkretsen efter undersökningen. Med ZIF bekräftat tom uppgraderades enbart TL866A:s applikation igen till OD4 + SBIN + PP256. 1 936 av 1 936 block överfördes. 64 kontrollramar på 0,997 s, fel CRC, för kort ram och skrivförsök utan matning testades på tom sockel. 32 av 32 läsramar med korrekt adress och CRC på 0,645 s. Efter återmontering stämde hela originalet igen på 22,66 s. Status lästes som 00 tre gånger.

`flash_board.py install` läste först hela flashen och jämförde med originalet. Sektorer 25–58 krävde ingen radering. Efter en andra komplett jämförelse raderades endast sektor 6, som återskapades med det nya överlämningsordet vid 060f44. Sidan med startmarkören skrevs sist. Totalt 8 693 sidor à 256 byte programmerades i 35 sektorer. En ny strömcykel följdes av full läsning inklusive oberoende stickprov. VDD och VPP är därefter av och ZIF är högimpediv. Förloppet från förkontroll till avslutad verifiering tog 312,9 s. Logg i `private/install-board.log`.

| Steg | SHA-256 |
|---|---|
| Före aktivering, tillägget på plats | `58960a6dc0844fa179eb8f3b0d9a1eb874e51dab5fc26966f9e6cb8adb75b532` |
| Färdigt bygge och fysisk återläsning | `4e848c029e08e45bc7b3b7fd5dd226aaa7515124738275a902c021fe8ef16cf3` |

```sh
cmp private/readback-1798404930502917228.bin private/board-candidate.bin
sha256sum private/readback-1798404930502917228.bin private/original.bin
```

U3:s återläsning skiljer sig från originalet på 2 130 436 byte. De första sex sektorerna, båda ARJ-arkiven och området 3b0000–400000 är identiska med originalet. Varken en framgångsrik omstart eller spelbarhet kan avgöras med enbart flashläsaren.

## Hemnät med DHCP, v2

Önskemålet efter den första programmeringen är att få en egen adress när lådan ansluts till ett vanligt hemnätsuttag. V1 innehåller fortfarande ipOS med egen router och LAN-adress. V2 använder bara den ursprungliga startkedjan fram till spelets startkod. Laddaren packar fortfarande upp ipOS, men fortsätter direkt till egen nätverkskod. [Kretsversion, inkoppling, källor och reproducerbara steg](lan/README.md).

### Underlag för portval

```sh
.local/cross/bin/ubicom32-elf-objdump -D -b binary -m ubicom32dsp -EB \
  --adjust-vma=0x40000000 --stop-address=0x4002efa8 private/fallback.bin >private/recovery.dis
```

Båda apparna konfigurerar GMAC på port F för MII. Reservappens text vid 2f1f9 binder rutinen för PHY 3 till WAN. Kabeln från WAN till hemnätet fungerade efter återmontering. Ethernet genom LAN-porten på kortet fordrar en separat drivrutin. Den finns inte i v2. WAN fungerar i spelprovet. PI10/PI11, 12 MHz-klockan, FIFO-tider och belastning har inte mätts elektriskt.

### Registerkontroll före programmering

I den första DHCP-kandidaten med prefix `702db322` skrevs ett stoppkommando till Ethernetporten före återställning. [IP51xx avsnitt 5.18.3](https://datasheet.octopart.com/IP5170U-Ubicom-datasheet-181463565.pdf#page=129) anger att en läsning från samma blockerande registerområde ska slutföra väntande skrivningar före återställning. Simulatorn fick därför ett test som håller kvar markeringen för en sådan skrivning fram till nästa läsning. Första versionen fastnade i detta test vid återanslutningen efter 100 Mbit/s. Det är en konstaterad avvikelse i registersekvensen. Ingen sådan störning är uppmätt på kortet.

Slutbygget läser MAC Configuration 1 efter konfiguration och avstängning. Det skriver noll till reserverad bit 30 enligt tabell 7-22. Därmed skiljer sig resetvärdet på den biten från ipOS. Vi kontrollerade även maskinkoden. GCC kunde dela upp en konstant i två 16-bitars åtkomster. `mmio_write32` använder nu en 32-bitars instruktion per kommando till de blockerande registren. SID kontrollerar att trådarna är aktiverade med samma prioritet och avbryter vid rapporterade fel för adressjustering eller ogiltiga dataåtkomster.

### Referenskandidat och prov

| Fil | Byte | SHA-256 |
|---|---:|---|
| .local/lan/boot.bin | 460 | `08d22e97fc0a60e8e3a573db14e211ef9d31160cde3dc809f6311fc1ff34a013` |
| .local/lan/network.bin | 84 736 | `f8b803395128c21affc0d9842541d32406a8baeeb767e55bd4df06722bfadffa` |
| .local/lan/port.bin | 1 888 | `185db21d1923bdf4a5f3e51d7c061c287ffdd6b8d3c50f89706fb9a9080de7f2` |
| private/lan-candidate.bin | 4 194 304 | `7a60b754a2b24ba7829a05c22f753dba499babc84b2a729380b89933e93380f9` |

* SID startade efter uppackningen vid 3ffc0098. Efter 9 617 174 instruktionssteg var alla fyra kopierade block, nollställningen och 256 begärda cachetömningar kontrollerade. Tråd 1 körde i OCM.
* Enbart i simuleringen tilldelades adressen 192.0.2.43. Namnet euthertone fanns i DHCP Discover och Request. Tre ARP-kontroller föregick två annonseringar. Svar på ARP och A-fråga för euthertone.local verifierades. Koden skickade från klientport 68. Fristående test av fördröjd router gav ny Discover och senare unicastförnyelse av ett 120-sekunders lån.
* Prov med urkopplad kabel vid start, följt av 100, 10 och 100 Mbit/s. Varje gång gav DHCP, mDNS och HTTP svar. 66 mottagna och 84 skickade paket. Noll registrerade paketbortfall eller sändarunderskott. Modellen markerade från början samma paketslut två gånger och kunde hoppa 125 ms under pågående överföring. Dessa fel i modellen rättades. Testet ger också namnkontrollen tid att avslutas före frågan.
* HTTP svarade på en uppdelad begäran och HEAD. För startsidan kom 12 092 byte och den gamla administrationssidan gav 404. Första ET01-svaret innehöll 70 632 byte och en upprepad begäran gav exakt samma innehåll.
* Firefox mot SID från reset via Playwright och den simulerade TCP-klienten klarade första bild, skott från 50 till 49, förflyttning, sväng, uppmätt ljudtopp 0,25 samt paus och Växeltoast. 13 bilder, 755 TCP-segment från servern, 391 898 332 simulerade instruktionssteg, 375 pixlars vy och inga rapporterade sidfel. Den egna datorns ljudutgång och verklig prestanda har inte bedömts.
* Simulerad NOR med de två riktiga filerna bekräftade oförändrade speldata och 84 615 ändrade byte totalt. Sektor 59 och 60 får 339 sidor tillsammans, följt av 242 sidor i sektor 25 som behöver en radering. Kontrollsumman före aktivering är `32f78fae120ff33b055937d09ba82e35d2b7d192a284a2c1a397eb6019141460`. Återgång till v1 gav exakt samma byte. 15 enhetstester godkända, inklusive avbrott precis före sista sidan och ofullständiga arkivhuvuden.
* Med `python3 lan/test_link.py --move` fick en simulerad klient först ett erbjudande om 192.0.2.42. En annan virtuell enhet svarade på första ARP-kontrollen. Boxen skickade DHCPDECLINE för 192.0.2.42, började om och fick 192.0.2.43. Efter kabelbyte till ett annat simulerat nät med ny router fick den 198.51.100.101 utan omstart. mDNS, ARP och HTTP fungerade på båda näten. 47 mottagna och 61 skickade paket, noll tappade paket och noll sändarunderskott. Dessa adresser gäller enbart testet.

### Utökad körning från reset

Start från 60000000 valde 60060000 och exekverade originalladdarens klock- och DDR-rutiner, kopiering till SRAM, RDID, ARJ-uppackning och hoppet till 60190000. I den första modellen lästes varje DDR-värde korrekt vid alla fördröjningar. Kortets kalibrering sökte då förgäves efter kanten där data börjar bli fel. Modellen ger nu det särskilda testordet vid 40000420 simulerade timinggränser. Den svarar också på OCM-självtest och genererar timeravbrott. Dessa parametrar beskriver testmodellen. En elektrisk kontroll kräver kortet.

Laddaren utförde 550 mönsterläsningar, väcktes tio gånger av timern och lämnade PLL-registret på c0816010. Med 12 MHz referens och familjens avkodning motsvarar detta nominellt 270 MHz. Ingen frekvens är uppmätt. Laddarens 4 102 720 uppackade byte var identiska med 7-Zips resultat efter 150 362 564 instruktionssteg. Första utsända paket kom efter 160 043 764 steg. Separata enbitsfel i spelprogrammet, spelresurserna, nätverkskoden respektive Ethernettråden fick startkontrollen att stanna innan nätverket aktiverades. Inga filer ändrades i dessa felprov.

En andra körning med `lan/test_browser.py --router --reset` använde libslirp 4.9.8 som oberoende DHCP-server, med internetåtkomst avstängd och endast lokal HTTP via 127.0.0.1 på port 5163. Boxkoden annonserade 192.0.2.15 i det virtuella nätet. Firefox hämtade sidorna med sin vanliga HTTP-klient, utan Playwright-omdirigering. Första bilden, ett skott, förflyttning, sväng, ljuddata, paus och Växeltoast fungerade. Vid avläsningen hade 11 bilder visats, ammunitionen gått från 50 till 49 och ljudtoppen nått 0,25. Simulatorn räknade 393 086 214 instruktionssteg, 672 mottagna och 664 skickade paket, noll tappade paket och noll sändarunderskott. Den tillfälliga tjänsten stängdes av efter provet. Nätverkskoden, Ethernettråden, startkoden och hela avbilden blev byteidentiska även efter omkompilering med make -B.

### Fysisk installation av v2 på U3

Ägaren bekräftade samma krets och placering, USB inkopplad och godkände att skriva DHCP-versionen efter testerna. TL866A med OD4, SBIN och PP256 läste JEDEC 20 20 16. Hela v1 stämde före första skrivningen. Sektor 59 fick 256 sidor och sektor 60 fick 83 på tidigare tomma sidor. Efter fullständig läsning och jämförelse raderades enbart sektor 25. Den skrevs med 242 sidor, startsidan sist. Därefter stängdes matningen av och slogs på igen för en oberoende läsning av hela U3 med fem stickprov. Förloppet tog 92,1 s. Slutstatus var VDD och VPP av, alla 40 ZIF-pinnar högimpediva.

| Kontroll av 4 MiB | SHA-256 |
|---|---|
| Före skrivning, v1 | `4e848c029e08e45bc7b3b7fd5dd226aaa7515124738275a902c021fe8ef16cf3` |
| Efter sektor 59 och 60, före aktivering | `32f78fae120ff33b055937d09ba82e35d2b7d192a284a2c1a397eb6019141460` |
| Slutlig återläsning, v2 | `7a60b754a2b24ba7829a05c22f753dba499babc84b2a729380b89933e93380f9` |

```sh
cmp private/readback-1798408115889865056.bin private/lan-candidate.bin
cmp private/readback-1798408115889865056.bin private/candidate-7a60b754a2b24ba7829a05c22f753dba499babc84b2a729380b89933e93380f9.bin
sha256sum private/readback-1798408115889865056.bin private/install-lan.log
```

Båda filjämförelserna godkändes. Återläsningen är skrivskyddad med läge 0400. Mot v1 ändrades 441 byte i sektor 25, 63 415 i sektor 59 och 20 759 i sektor 60, totalt 84 615 byte. Båda originalarkiven och området före 060000 är byteidentiska med originalet. Originalkopian på den andra disken jämfördes igen. Loggens SHA-256 är `5ccb1408d8e64d80b198a540bf0dec7435f699f9fcd38fb22dc5bf55e98e6d95`.

## Spel på fysisk NPA201E

Den 27 december 2026 återmonterade ägaren U3 och anslöt boxen till hemnätet. Den blå indikatorn lyste men datorn fick först inget svar på namnet. Efter byte till uttaget märkt **WAN** fick boxen en lokal IPv4-adress. Ägaren bekräftade portbytet. V2 är byggd med DHCP som enda adresskälla. Datorns grannpost för den aktuella adressen hade den inbyggda, lokalt administrerade MAC-adressen `02:45:54:51:00:0c`. Avahi och systemets namnuppslag gav samma adress för `euthertone.local`. Ingen statisk adress behövdes. Vi läste inte routerns tilldelningslogg.

Vid 22.08 UTC kontrollerade [check_device.py](lan/check_device.py) boxen i en separat Firefox-instans med JavaScript avstängt. Varje sökväg testades både genom mDNS-namnet och direkt via den tilldelade adressen på port 80. Alla fyra hämtningar gav HTTP 200. Jämförelseunderlaget kommer direkt från U3:s fysiska återläsning.

| Sökväg | Flashoffset | Byte | SHA-256 för svarskroppen |
|---|---|---:|---|
| `/tone.txt` | 1e6854 | 65 | `c3707a9e6e093c2479d3ee4c9ecb843b6ae69c615931115ca3308af9db7a8a00` |
| `/` | 1e3914 | 12 092 | `0191257c1623e042fcd7f9e570fd7cfc5ceaa50bf8826ef7f635654bc0d3b5e5` |

Ägaren spelade samtidigt på den fysiska enheten och bekräftade **bild, styrning och ljud**. Två skärmbilder visar E1M1 i olika riktningar med 50 respektive 36 patroner kvar. Båda visar signaturen och länken till Växeltoast. Kontrollprogrammet skickade inga spelkommandon. Receptdialogen har provats separat i simulatorn. Vi mätte varken bildfrekvens, ljudfördröjning, tid till adress eller nätverkets förhandlade hastighet på kortet.

Den tidsstämplade HTTP-kontrollen och den tilldelade adressen finns lokalt i `private/physical-20261227.log`. Loggens SHA-256 är `34f68fca519f248d93eb7e7ec5c965c1c9ce4fedb14d758d742fcc846e4ee5de`. [Prova en ny inkoppling](lan/README.md#första-inkoppling) med namnet eller adressen från den aktuella DHCP-listan.
