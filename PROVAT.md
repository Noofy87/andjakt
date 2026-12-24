# Provat och oprovat

Version 1.1.1, 24 december 2026. Allt nedan är kört på en vanlig dator som inte har haft något headset anslutet. Version 1.0.0 och 1.1.0
är spelade i ett Quest 3. Provet av 1.1.0 visade att menyerna inte gick att använda med gevär. **Rättningarna i 1.1.1 är inte provade i
headsetet än.**

### Varför proven missade geväret i menyn

Ett headset räknar bilden ungefär 20 till 50 ms innan den visas, och spelets värld går efter den tiden. Haglen började följas vid förra
bildens visningstid, alltså när de redan var förbi allt närmare än ungefär åtta meter. Pistolen träffar direkt och påverkades inte.
Proven på datorn hade ingen sådan framförhållning, eller så långsamma bilder att felet inte syntes. Nu har alla spelprov det. Med kärnan
från 1.1.0 misslyckas då varje skylt med varje gevär, precis som i headsetet. Med 1.1.1 räcker ett skott.

## Det som bara headsetet kan visa

| | Så tar du reda på det |
|---|---|
| Bilder per sekund (målet är 90) | Inställningar → Mätvärden visar bilder per sekund, tappade bilder och den längsta bilden |
| Tiden från avtryckare till ljud | Skjut några skott och titta på samma sida. Appen räknar från avtryckarens brytpunkt till den stund då ljudkretsen säger att första ljudprovet lämnar högtalaren |
| Vibrationen, greppvinkeln och hur tungt vapnet känns | Känn efter. Greppvinkeln ställs in under Inställningar → Greppvinkel |
| Genomsikten: ljuset på hunden och vapnet i ditt rum | Plats → Ditt rum |
| Kantutjämningen när båda ögonen ritas i ett svep. Datorns grafikkort klarar inte de två tillsammans | Titta på vasstrån och gevärspipor: kanterna ska vara lena |
| Hur ljuden och musiken låter | Lyssna på vart och ett av vapnen. Skotten gjordes om i 1.1.0, som är spelad i headsetet utan anmärkning på ljuden |

Räcker inte grafikkraften sänker appen själv detaljerna stegvis: först växterna längst bort och skärpan i utkanten av synfältet, sedan
upplösningen och sist gräset närmast. Samma värden skrivs i loggen var tionde sekund: `adb logcat -s godot | findstr VINGSLAG`.

## Skotten

Kärnan för sig (`prov_kod.py vapen tid lead`):

| Prov | Resultat |
|---|---|
| Träffpunkt mot siktlinje, 5 / 15 / 30 m, pistolen | 0,003 / 0,010 / 0,021 mm fel |
| Samma, de fyra gevären. Svärmens mitt | som mest 0,002 / 0,004 / 0,007 mm fel |
| Alla fem vapnen mot tavlor på 5, 15 och 30 meter | 60 av 60 träffar på varje avstånd, 0,00 mm fel |
| Ett tryck ger ett skott | 4 000 av 4 000 |
| Tidpunkten då avtryckaren går av | medelfel under 0,05 ms, som mest 0,47 ms |
| Svep i 420 grader per sekund | 0,00 grader fel. Hade läget lästs vid nästa bild hade felet blivit 7,2 grader |
| Bilden hackar 33, 66 och 100 ms under trycket | 0,00 ms fel |
| Headsetets klocka hoppar 0,4 sekunder eller två timmar, framåt eller bakåt, och rättas | 300 av 300 änder träffade, även med skottet som går i samma stund |
| Omladdning med vick, för hand, automatiskt och med knapp | fungerar med alla fem, 1,0 till 1,9 sekunder |
| Tre skott per släpp, också med två pipor | alla fem |
| Bilden visas 0 till 60 ms efter skottet, vid 45 till 120 bilder per sekund, och bilder som hackar till i upp till 400 ms. Skyltar, rörliga tavlor, änder och lerduvor på 2 till 30 meter, alla fem vapnen | 21 840 av 21 840 träffar |
| Två händer på geväret: det håller i svep och när man vickar till, släpper när handen går och tar tag igen | alla fyra gevären, 180 av 180 |
| Tvärflygande and med hagelgevär | 0 procent träff rakt på, 100 procent en meter framför, på 12, 20 och 28 meter |

Innehållet i den färdiga APK:n mot låtsasheadsetet (`prov_spel.py apk`), som vet exakt var handen var:

| Prov | Resultat |
|---|---|
| 33 skott jämförda med headsetets eget facit | 0,000 ms och 0,000 grader fel, inget skott saknas. 4 till räknas inte, eftersom datorn stannade just under trycket |
| Tavlorna på 5, 15 och 30 meter | mitt i, 0,00 cm |
| Avläsning av handkontrollen | 613 gånger per sekund (målet är 500) |
| Headsetets klocka hoppar en timme mitt i en runda | rättas direkt, och änderna träffas som förut |

Skotten är siktade av ett program. De visar att spelet räknar rätt, inte hur lätt det är att träffa för hand.

## Ljudet

Mixern för sig (`prov_kod.py ljud`):

| Prov | Resultat |
|---|---|
| Från avlossat skott till ljud i mixern | första ljudprovet i nästa hämtning, alltså inget eget tillägg |
| Tystnad i början av skottljuden | som mest 0,23 ms |
| Riktning | 12,6 dB och 0,63 ms skillnad mellan öronen för ett ljud rakt från sidan |
| Eko från skogsbrynet | sex studsar, 0,26 till 1,08 sekunder efter skottet, från olika håll |
| Klick när man vrider huvudet snabbt | under −69 dB |
| 50 ljud samtidigt | ingen överstyrning, 26 till 33 procent av en långsam bärbar dators ena kärna |

Utgången mot en låtsad ljudkrets, där det går att räkna ut när varje ljudprov hörs (`prov_kod.py utgang`):

| Prov | Resultat |
|---|---|
| Appens egen siffra från avtryckare till ljud mot facit, tre olika kretsar | som mest 0,17 ms fel |
| Den snabba ljudvägen är upptagen | appen tar den delade i stället |
| Datorn hackar | bufferten växer tills den räcker, och krymper igen när det lugnat sig (26,7 till 18,1 ms) |
| Hörlurar i eller ur | ljudet kommer tillbaka och mätningen följer med |

Det visar att mätvärdet i headsetet går att lita på. Hur stort det blir vet bara headsetet.

## Spelet

| Prov | Resultat |
|---|---|
| Hela menyn med vart och ett av de fem vapnen, i en hand och i två: alla sidor, vapen och inställningar, sparas och läses tillbaka | 179 prov, 0 fel. Ett skott räcker för varje skylt, 170 av 170 |
| Alla texter får plats på sina skyltar | 32 prov, 0 fel |
| Klassiskt: två hela rundor med vart och ett av de fem vapnen, en och två änder, paus, förlust, topplista | 22 prov, 0 fel |
| Mellan rundorna: vänta, klappa Skvätt hela tiden, skjuta på skylten, trycka på A eller B, stå med öppet vapen | nästa runda börjar alltid, senast efter 12 sekunder |
| Lerduvor: två hela rundor med vart och ett av de fem vapnen | 5 prov, 0 fel |
| Fri jakt, i våtmarken och i eget rum. Skvätt spårar, hämtar, kommer tomhänt och klappas. Inga skratt finns kvar. Änderna flyger in och ut genom öppningen, aldrig genom väggen | 10 prov, 0 fel |
| Träning: tavlorna på 5, 15 och 30 meter och den rörliga tavlan med vart och ett av de fem vapnen, och framförhållning | 26 prov, 0 fel |
| En apa som trycker, skjuter och pausar på måfå | 14 minuter spelad tid, 66 pauser, spelet låser sig aldrig |
| Innehållet i den färdiga APK:n genom OpenXR: meny, paus, systemmeny, headset av och på, vapenbyte, eget rum, träning | 19 prov, 0 fel |
| Innehållet i den färdiga APK:n genom OpenXR: menyerna med alla fyra gevären, i en hand och i två (`prov_spel.py apk vad=gevar`) | 41 prov, 0 fel. Ett skott per skylt |

## Bilden

| Prov | Resultat |
|---|---|
| Båda ögonen i ett svep, samma väg genom ritmotorn som i headsetet: natur, meny, vapen, änder, Skvätt, rök, lerduvor, eget rum (`prov_spel.py ogon=…`) | 16 vyer, 0 fel |
| Båda ögonen genom OpenXR i alla fem detaljnivåerna, i våtmarken och i eget rum (`prov_spel.py headset vad=ogon`) | 10 av 10 |

Räknat på datorn med samma innehåll som i headsetet, per öga:

| Vy | Ritanrop | Trianglar |
|---|---|---|
| Våtmarken rakt fram | 50 | 142 000 |
| Under spel, med vart och ett av de fem vapnen | 67 till 69 | 275 000 till 282 000 |
| Menyn | 91 till 93 | 360 000 till 364 000 |
| Vapensidan i menyn, med alla fem vapnen | 87 till 89 | 486 000 till 489 000 |
| Skvätt på nära håll | 66 till 72 | 427 000 till 467 000 |

Växterna är genomskinliga kort, och det är de som kostar mest. De ritas i medeltal 2,4 gånger per bildpunkt rakt fram och som mest 30
gånger där vassen är som tätast. Strån som aldrig syns från bryggan är borträknade i förväg (`verktyg/gallra.py`), annars hade siffrorna
varit 3,8 och 88.

Bilder per sekund på datorn säger inget om headsetet och redovisas därför inte.

## Paketet

| | |
|---|---|
| Fil | `Vingslag-1.1.1.apk`, 82 MB |
| Paketnamn | `io.github.noofy87.andjakt.quest` |
| Signatur | v2 och v3, läst tillbaka med Androids eget verktyg |
| Behörigheter | OpenXR och att dölja spelgränsen i eget rum. Ingen internetbehörighet |
| Bibliotek | Alla fem är för arm64, och allt de behöver finns i Android 10 och senare |
| Innehåll | Varje datafil i paketet är jämförd byte för byte med originalet |
