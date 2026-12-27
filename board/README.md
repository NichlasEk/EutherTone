# Kortbygge v1 för NPA201E 0C

För automatisk adress på hemnätet, fortsätt med [fristående DHCP-bygge v2](../lan/README.md). De två versionerna använder olika nätverksuttag.

Detta är ett lokalt experiment för den identifierade avbilden och ägarens befintliga speldata. [Första inkoppling](../README.md) och [mätresultat](../EXPERIMENT.md) hålls åtskilda från bygginstruktionerna. Undvik att distribuera avbilderna. De innehåller enhetens privata konfiguration och delar av ägarens spel.

## Bygg från projektroten

GCC och G++, GNU make, Git, patch, flex, bison, GMP, MPFR, zlib, liblz4, Python 3, 7-Zip med ARJ, pyserial och websockets används lokalt. Firefox-testerna använder Playwright. Lokala SDK-filer från EutherTV krävs i `sdk/doom`. Kontrollera att `private/original.bin`, `private/main.bin` och de två avläsningarna finns och stämmer med [experimentloggen](../EXPERIMENT.md).

```sh
umask 077
export EUTHERTV=/run/media/nichlas/Liteon500MB/EutherTV
python3 -m unittest -v
bash build-cross.sh
bash net/check.sh
bash net/sim.sh
bash host/lib.sh
bash host/build.sh
bash target-ip5k/build.sh
python3 target-ip5k/pack.py
bash target-ip5k/run.sh
bash board/build.sh
python3 board/image.py
bash board/sim.sh
python3 flash_board.py plan
```

`host/build.sh` hämtar en låst revision av [DoomGeneric](https://github.com/ozkl/doomgeneric/tree/e257a09527062bfb986b6e5e0780839b6cbd5b71) och läser lokalt från `firmware-kandidater/27-doom-shareware/IC4020.bin`, offset 115000. Bara det befintliga spelmaterialet används. [Ubicom-distributionen](https://github.com/jameshilliard/ubicom32/tree/378f930f9d77a3c37c8043632bde3ad6d8e4b222/ubicom32toolchain) ger binutils 2.19, GCC 4.4.1, newlib och SID. Bygg med `-march=ubicom32v3` och explicit big-endian även för mål-libc. SID-byggskriptet begränsar nollställningen till åtta adressinkrement och undviker att tömma avkodningscachen vid varje oföränderlig instruktion. Koden ändras bara före första exekvering av berörda instruktioner.

`target-ip5k` är ett separat tidigt prov med 8 MiB modellerat RAM och återanrop till testmiljön. `private/emulated-payload.bin` saknar uppstart. `board/image.py` verifierar spelblocken från provet på nytt och bygger sedan den kompletta filen `private/board-candidate.bin`. Referensbyggets SHA-256 är `4e848c029e08e45bc7b3b7fd5dd226aaa7515124738275a902c021fe8ef16cf3`. `plan` kontrollerar arkivet när det finns. Jämför alltid ett nytt bygge separat med `sha256sum private/board-candidate.bin`.

### Lokal körning

Kör en server per terminal. De lyssnar på 127.0.0.1. Starta Firefox först när servern är igång.

```sh
python3 host/play.py
# Alternativt, efter kortsimuleringen
python3 host/board.py
```

För datorbygget används [5161](http://127.0.0.1:5161/). För Ubicom32-koden används [5162](http://127.0.0.1:5162/tone.html). Simulatorn går betydligt långsammare än realtid och kan ge luckor i ljudet. En omstart av servern för 5162 laddar om målbygget. Testet tar över den delade spelomgången på den porten.

```sh
export FIREFOX_BIN="$HOME/.cache/ms-playwright/firefox-1586/firefox/firefox"
.local/ui/bin/python host/browser_test.py
.local/ui/bin/python host/test_board.py
```

## Vad som läggs på kretsen

| Offset | Innehåll |
|---|---|
| 060f44 | Ett ord i den andra laddarens SRAM-kopia anger adressen 60190000 för nästa steg. |
| 190000 | 464 byte startkod i flash, körs efter originalets ARJ-uppackning. |
| 191000 | 414 660 byte Ubicom32-kod, data, gränssnitt, signatur och recept. |
| 200000–3a9e68 | 1 744 488 byte LZ4 med utfyllnad till helt ord. |

Startkoden i [bootstrap.S](bootstrap.S) och [bootstrap.c](bootstrap.c) kontrollerar kända ord i den uppackade applikationen. Den kopierar koden och LZ4-blocken från flash till DDR med en enkel rullande kontrollsumma. Vid avvikelse lämnas applikationen oförändrad. Denna kontroll skyddar inte mot skada på själva startkoden. Hela flashen jämförs separat vid programmering.

[definition.S](definition.S) länkas vid de verkliga instruktionsadresserna. De sex nya orden i RAM avsätter en privat region ovanför ipOS-heapen, anger den nya kodens exekveringsintervall efter uppstart och kopplar in uppslag av spelresurser för direktläsning och öppning. Vanliga sökvägar går vidare till originalets uppslag. De två ARJ-arkiven bevaras byte för byte. Aktiv funktion förutsätter att ipOS har tillräcklig heap kvar och att webbservern accepterar sökvägarna. Varken drivrutiner, WAN, telefoni, J2 eller uppdateringstjänst har funktionstestats på kortet.

| RAM | Användning |
|---|---|
| 40000000–40980000 | ipOS och dess minnespool, som börjar vid 40545c00. |
| 40980000–40a60000 | Kod, konstanter, gränssnitt, BSS och två alternerande bildbuffertar. |
| 40a60000–40ce0000 | Komprimerade resurser fram till första spelstart. Därefter 2,5 MiB heap inklusive spelzon om 2 MiB. |
| 40ce0000–40fd7e28 | E1M1 och gemensamma resurser, 3 112 488 byte. |
| Under 41000000 | Egen stack från 40ffff80 nedåt. |

Kortsidan hämtar `/etSSSSSSSSKKKKKKTT.gif` som ett rått binärt HTTP-svar. Namnets tre fält är sekvens, full knappmask och förfluten tid i hex. Dubbletter av de två senaste filnamnen återanvänder svaren. Klienten håller högst en begäran i gång. Paus stoppar nya hämtningar. Svaret börjar med tio big-endian-ord för ET01, sekvens, episod och bana, speltid, ammunition, x, y, vinkel, knappar och status. Därefter kommer 1 024 byte BGRA-palett, 64 000 indexerade pixlar och högst 4 800 stereosampel i S16LE, 48 kHz. Den verkliga bildfrekvensen beror på CPU, ipOS och HTTP-transporten.

## Programmering och återställning

[Programmerarens instruktioner](../programmer/README.md) gäller den anpassade TL866A. Kontrollera alltid fysisk placering, matning och exakt ID. Vid enbart verifiering används `verify` med kandidatens kontrollsumma. En ny installation förutsätter att kretsen matchar originalet. Kör aldrig dessa kommandon som ett led i ett vanligt bygge.

```sh
python3 flash_board.py plan
python3 flash_board.py install --confirmed straight-top --sha256 4e848c029e08e45bc7b3b7fd5dd226aaa7515124738275a902c021fe8ef16cf3
```

Vid installation läses hela kretsen. Sektorer 25–58 skrivs först. Varje sida är 256 byte och varje sektor 64 KiB. Den första sidan i varje sektor och sedan hela sektorn jämförs. En komplett läsning verifierar allt före aktivering. Endast sektor 6 kräver radering vid första installationen. Dess första sida med startmarkören läggs tillbaka sist. Därefter följer en ny matningscykel, läsning av hela kretsen och bytejämförelse. `PASS` avser programmering och läsverifiering.

Vid ett avbrott kan `resume` med samma argument fortsätta om alla sidor identifieras som original, kandidat eller helt FF i de berörda sektorerna. En okänd sida kräver separat bedömning. För återställning till verifierad originalfil, med samma fysiska koppling, är kommandot nedan avsiktligt destruktivt för spelinstallationen. Återställningen prövas med en mjukvarumodell i `test_programmer.py`.

```sh
python3 flash_board.py restore --confirmed straight-top --sha256 ec41cb3b5dbc9ea3207175c6ac1db67e319b3198860119e01d4cf3ffb838ca91
```

Kortet kan ändra inställningssektorer under drift. I så fall stoppar verktyget vid avvikelse från kända byte. Ta först en ny separat dubbel backup av den aktuella kretsen. Ingen massradering eller ändring av statusregister ingår.
