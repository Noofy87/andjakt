# Vingslag

**Andjakt i vassen, för Meta Quest 3.** Änder lyfter ur vassen, du har tre skott och ont om tid, och hunden Skvätt spårar, skrämmer
upp och hämtar. En fristående app: inget internet, inget konto, ingen reklam.

![Menyn i gryningen](bilder/meny.jpg)

| | |
|---|---|
| ![Skvätt kommer med en gräsand](bilder/skvatt.jpg) | ![Bockbössan en höstdag](bilder/hagel.jpg) |
| ![En gräsand mot solnedgången](bilder/and.jpg) | ![Väggen öppnas mot våtmarken](bilder/rum.jpg) |
| ![Skvätt blir klappad](bilder/klapp.jpg) | ![De fem vapnen i menyn](bilder/vapen.jpg) |

Bilderna kommer från spelets egen motor på en dator, inte från headsetet. Rummet runt den öppna väggen är påhittat: i spelet är det ditt.

## Installera

1. Ladda ner `Vingslag-1.1.1.apk` från [Releases](https://github.com/Noofy87/andjakt/releases/latest).
2. Slå på utvecklarläget för headsetet i Meta Horizon-appen i telefonen (kräver ett utvecklarkonto hos Meta).
3. Koppla headsetet till datorn med USB, godkänn datorn i headsetet och installera filen med SideQuest, Meta Quest Developer
   Hub eller `adb install Vingslag-1.1.1.apk`.
4. Appen ligger under **Okända källor** i headsetets applista.

## Så spelar du

Handkontrollen är vapnet. Lägg kornet mitt i skåran och tryck av. I menyn väljer du genom att skjuta på skyltarna.

| | |
|---|---|
| Avtryckaren | Skjuter. Det finns en tydlig vägg precis före brytpunkten |
| Vicka pipan nedåt och upp igen | Bryter vapnet, tomhylsorna flyger ut och nya patroner glider in. Halvautomaten laddas med en vickning |
| **A** eller **X** | Laddar om direkt |
| **B** eller **Y** | Paus och meny |
| Den fria handen vid framstocken | Håller geväret med två händer. Ta undan handen, så hålls det i en igen |
| Greppet på den fria handen, vid höften | Hämtar patroner, om du valt att ladda för hand |
| Den fria handen på Skvätt | Klappar honom. Det går mellan rundorna och i menyn, men behövs aldrig |

**Klassiskt:** tio änder per runda, tre skott per släpp, en eller två änder åt gången. Kravet och farten ökar.
Mellan rundorna går du vidare med ett skott på skylten eller med en knapp. Annars börjar nästa runda av sig själv efter tolv sekunder.
**Lerduvor:** två åt gången, ut och bort från dig.
**Fri jakt:** ingen klocka och inga krav. Skvätt hämtar det du träffar.
**Träning:** sikte på 5, 15 och 30 meter, en tavla som rör sig och framförhållning. Du ser var skottet hamnade.

### Vapnen

Skjut på **Vapen** i menyn och sedan på det vapen du vill ha.

| | |
|---|---|
| **Pistol** | Tre pipor, en kula i taget. Träffar direkt längs siktlinjen |
| **Drilling** | Tre hagelpipor, två under och en över |
| **Bockbössa** | Två pipor över varandra. Den undre går först, den övre är trängre |
| **Sida vid sida** | Två pipor i bredd. Slår hårdast av dem alla |
| **Halvautomat** | Tre snabba skott utan att vapnet öppnas, med mjuk rekyl. Hylsan flyger ut åt höger |

Varje släpp har tre skott. Har vapnet två pipor ligger den tredje patronen i fickan, och du får ladda om medan änderna flyger.

Gevären skickar i väg 160 hagel med spridning och flygtid, så du måste hålla framför anden: ungefär en andlängd på 17 meter.

Du kan stå eller sitta, vara höger- eller vänsterhänt, ställa in greppvinkeln och välja mellan gryning, dag, solnedgång och höst.
Under **Plats** kan du byta till ditt eget rum: en vägg öppnas mot våtmarken, änderna kan flyga in och Skvätt går på ditt golv.

## Så är spelet gjort

Godot 4.8 med OpenXR. Allt som avgör skottkänslan ligger i en egen C++-del, **jaktkärnan**, som arbetar vid sidan av bildritningen:

| Del | Vad den gör |
|---|---|
| `kod/src/xr.cpp` | Läser händerna 500 gånger per sekund i en egen tråd och slår upp vapnets läge i just det ögonblick då avtryckaren går av |
| `kod/src/vapen.cpp` | Avtryckarens brytpunkt, rekylen, omladdningen och siktlinjen |
| `kod/src/varld.cpp` | Kulan, hagelsvärmen, ändernas flykt och fall, lerduvorna och tavlorna |
| `kod/src/hund.cpp` | Skvätts skelett, gångarter och miner |
| `kod/src/ljud.cpp` | Mixern: ljud från rätt håll (HRTF), eko från skogsbrynet, avstånd och luft |
| `kod/src/ljudut.cpp` | AAudio i lågfördröjningsläge, med mätning av den verkliga fördröjningen |
| `kod/bygge/` | Räknar fram modellerna, landskapet och ljussättningen. Skvätts päls läggs hårstrå för hårstrå i `skvatt.cpp`, ändernas dräkter fjäder för fjäder i `anderna.cpp` och vapnen formas i `modeller.cpp` och `jaktvapen.h` |
| `spel/skript/`, `spel/shader/` | Själva spelet och allt ljus |

Skottet jämförs med var änderna var när avtryckaren gick av, inte med nästa bild. Hur det är provat står i
[PROVAT.md](PROVAT.md).

### Bygga

Verktygen ligger utanför repot i `~/.andjakt/verktyg` (kan ändras med `ANDJAKT_VERKTYG`). Ingen Gradle och inget Android Studio behövs.

| Verktyg | Version |
|---|---|
| Godot, med exportmall för Android | 4.8 stable |
| Godot OpenXR Vendors | 5.2.1 |
| godot-cpp | 10.0.0 |
| Android NDK, build-tools, android.jar | r30, 36.1, 34 |
| Zig (kompilator för proven på Windows) | 0.17.1 |
| OpenXR-huvudfiler och laddare | 1.1.63 |
| JRE | 17 |
| Python med numpy, soundfile, pillow, psutil | 3.12 eller nyare |

```
python verktyg/bygg_kod.py android          jaktkärnan för headsetet
python verktyg/bygg_apk.py                  export, paketering, signering och kontroll
```

Allt innehåll ligger färdigt i `spel/data` och `spel/ljud`. Det går också att räkna fram på nytt med `bygg_modeller.py`,
`bygg_landskap.py`, `bygg_varld.py`, `bygg_bilder.py`, `bygg_ljud.py` och `bygg_musik.py`. Källorna står i [LICENSES.md](LICENSES.md).

Signeringsnyckeln ligger utanför repot, i `~/.andjakt/nyckel`. Saknas den skapas en ny.

### Prova utan headset

```
python verktyg/prov_kod.py                                   kärnan för sig, utan Godot
python verktyg/prov_spel.py import                           första gången
python verktyg/prov_spel.py vad=meny,texter,klassiskt,duvor,fri,ovningar
python verktyg/prov_spel.py bild=gryning-meny+dag-hund-sitt+host-spel-rum
python verktyg/prov_spel.py ogon=dag-fram+dag-meny-rum       båda ögonen i ett svep, som headsetet ritar
python verktyg/prov_spel.py headset                          hela appen mot ett låtsasheadset
python verktyg/prov_spel.py headset vad=gevar                menyerna med gevären, i en hand och i två
python verktyg/prov_spel.py apk                              samma prov med innehållet i den färdiga APK:n
```

`kod/prov/headset.cpp` är en liten OpenXR-körmiljö som låtsas vara ett Quest 3. Två låtsashänder siktar, skjuter, laddar om, trycker
på knappar och tar av och på headsetet, och allt appen skickar tillbaka jämförs med facit. Bilden visas en stund efter att den
räknats, precis som i ett riktigt headset.

## Licenser

Koden, figurerna, modellerna, musiken och texterna är gjorda för spelet. Naturbilder, himlar och ljudinspelningar är CC0. Allt står i
[LICENSES.md](LICENSES.md).
