# Provat och oprovat

Version 1.1.0, 24 december 2026. Allt nedan är kört på en vanlig dator. Version 1.0.0 är spelad i ett Quest 3. Det gav tre ändringar:
nya vapenljud, en väg vidare mellan rundorna som inte går att fastna i, och en hund som inte skrattar. **Ändringarna i 1.1.0 är inte
provade i headsetet än**, och datorn som byggde appen hade inget headset anslutet. Varför bilden stannade i 1.0.0 är därför inte bevisat:
de två troliga orsakerna är borttagna, en skylt som bad spelaren klappa hunden och ett byte av upplösning mitt i spelet.

## Det som bara headsetet kan visa

| | Så tar du reda på det |
|---|---|
| Bilder per sekund (målet är 90) | Inställningar → Mätvärden visar bilder per sekund, tappade bilder och den längsta bilden |
| Tiden från avtryckare till ljud | Skjut några skott och titta på samma sida. Appen räknar från avtryckarens brytpunkt till den stund då ljudkretsen säger att första ljudprovet lämnar högtalaren |
| Vibrationen, greppvinkeln och hur tungt vapnet känns | Känn efter. Greppvinkeln ställs in under Inställningar → Greppvinkel |
| Genomsikten: ljuset på hunden och vapnet i ditt rum | Plats → Ditt rum |
| Kantutjämningen när båda ögonen ritas i ett svep. Datorns grafikkort klarar inte de två tillsammans | Titta på vasstrån och gevärspipor: kanterna ska vara lena |
| Hur ljuden och musiken låter | Ljuden i 1.0.0 lät inte verkliga i headsetet. De nya skotten är mätta men inte avlyssnade av en människa |

Räcker inte grafikkraften sänker appen själv detaljerna stegvis: först växterna längst bort och skärpan i utkanten av synfältet, sedan
upplösningen och sist gräset närmast. Samma värden skrivs i loggen var tionde sekund: `adb logcat -s godot | findstr VINGSLAG`.

## Skotten

Kärnan för sig (`prov_kod.py vapen lead`):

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
| Tvärflygande and med hagelgevär | 0 procent träff rakt på, 100 procent en meter framför, på 12, 20 och 28 meter |

Innehållet i den färdiga APK:n mot låtsasheadsetet (`prov_spel.py apk`), som vet exakt var handen var:

| Prov | Resultat |
|---|---|
| 57 skott jämförda med headsetets eget facit | 0,000 ms och 0,000 grader fel, inget skott saknas |
| Tavlorna på 5, 15 och 30 meter | mitt i, 0,00 cm |
| Avläsning av handkontrollen | 617 gånger per sekund (målet är 500) |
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
| Menyn skjuts på: alla sidor, vapen och inställningar, sparas och läses tillbaka. Alla texter får plats | 66 prov, 0 fel |
| Klassiskt: två hela rundor med vart och ett av de fem vapnen, en och två änder, paus, förlust, topplista | 22 prov, 0 fel |
| Mellan rundorna: vänta, klappa Skvätt hela tiden, skjuta på skylten, trycka på A eller B, stå med öppet vapen | nästa runda börjar alltid, senast efter 12 sekunder |
| Lerduvor: två hela rundor med vart och ett av de fem vapnen | 5 prov, 0 fel |
| Fri jakt, i våtmarken och i eget rum. Skvätt spårar, hämtar, kommer tomhänt och klappas. Inga skratt finns kvar. Änderna flyger in och ut genom öppningen, aldrig genom väggen | 10 prov, 0 fel |
| Träning: alla tre övningarna | 6 prov, 0 fel |
| En apa som trycker, skjuter och pausar på måfå | 14 minuter spelad tid, 62 pauser, spelet låser sig aldrig |
| Innehållet i den färdiga APK:n genom OpenXR: meny, paus, systemmeny, headset av och på, vapenbyte, eget rum, träning | 19 prov, 0 fel |

## Bilden

| Prov | Resultat |
|---|---|
| Båda ögonen i ett svep, samma väg genom ritmotorn som i headsetet: natur, meny, vapen, änder, Skvätt, rök, lerduvor, eget rum (`prov_spel.py ogon=…`) | 16 vyer, 0 fel |
| Båda ögonen genom OpenXR i alla fem detaljnivåerna, i våtmarken och i eget rum (`prov_spel.py headset vad=ogon`) | 10 av 10 |

Räknat på datorn med samma innehåll som i headsetet, per öga:

| Vy | Ritanrop | Trianglar |
|---|---|---|
| Våtmarken rakt fram | 50 | 142 000 |
| Under spel, med vart och ett av de fem vapnen | 66 till 68 | 275 000 till 281 000 |
| Menyn | 91 till 93 | 361 000 till 365 000 |
| Vapensidan i menyn, med alla fem vapnen | 87 till 89 | 487 000 till 491 000 |
| Skvätt på nära håll | 63 till 72 | 410 000 till 468 000 |

Växterna är genomskinliga kort, och det är de som kostar mest. De ritas i medeltal 2,4 gånger per bildpunkt rakt fram och som mest 30
gånger där vassen är som tätast. Strån som aldrig syns från bryggan är borträknade i förväg (`verktyg/gallra.py`), annars hade siffrorna
varit 3,8 och 88.

Bilder per sekund på datorn säger inget om headsetet och redovisas därför inte.

## Paketet

| | |
|---|---|
| Fil | `Vingslag-1.1.0.apk`, 82 MB |
| Paketnamn | `io.github.noofy87.andjakt.quest` |
| Signatur | v2 och v3, läst tillbaka med Androids eget verktyg |
| Behörigheter | OpenXR och att dölja spelgränsen i eget rum. Ingen internetbehörighet |
| Bibliotek | Alla fem är för arm64, och allt de behöver finns i Android 10 och senare |
| Innehåll | Varje datafil i paketet är jämförd byte för byte med originalet |
