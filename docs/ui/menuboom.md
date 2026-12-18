# M.A.R.S. 14 – menuboom (handleiding)

*Wordt automatisch gemaakt door [`tools/gen_demo.py`](../../tools/gen_demo.py) uit de demo-firmware: niet met de hand bewerken. Het ontwerp met alle plannen staat in [`menustructuur.md`](menustructuur.md).*

**Om te printen:** dezelfde boom als één A4-plaat: [`menuboom.pdf`](menuboom.pdf) (bron [`menuboom.html`](menuboom.html), voorbeeld [`../images/menuboom.png`](../images/menuboom.png)).

Legenda: **•** werkt echt (eigen sensor of functie) · **○** demo (voorbeeldwaarden) · **▸** menu · **… volgt** = opent nu 'DIT SCHERM VOLGT' · **→** = verwijst naar een scherm dat elders in de boom staat.

**TERUG** (linksonder, rood) gaat altijd precies één stap terug.

## Boom

```text
HOOFDMENU
├─ INSTELLINGEN  •
│  ├─ WIFI  •
│  └─ SOFTWARE  •
├─ BEWAKING  •
├─ 1 · HUISSYSTEMEN  •
│  ├─ 1.3 · TECHNIEK  •
│  ├─ 1.1 · BEDIENING  •
│  │  └─ 1.4 · AFSTANDSBEDIENING  •
│  ├─ 1.2 · GEBRUIKERSDATA  •
│  └─ → 1.4 · AFSTANDSBEDIENING
├─ 2.1 · PARAMETERS  •
│  └─ 2.2 · WEERGAVE  ▸
│     ├─ 2.5 · ACTUEEL  •
│     │  └─ → 2.1 · PARAMETERS
│     ├─ 2.4 · GRAFIEK  •
│     ├─ 2.3 · REGISTRATIE  •
│     └─ → 2.1 · PARAMETERS
├─ 3 · MEDIA  ▸
│  ├─ 3.1 · RECORDER  •
│  ├─ 3.2 · TOONGENERATOR  •
│  ├─ 3.3 · ANALYSER  •
│  │  └─ → 3.2 · TOONGENERATOR
│  └─ 3.4 · STREAMING  •
├─ 4 · MEETINSTRUMENTEN  ▸
│  ├─ 4.12 · KOMPAS  •
│  ├─ 4.1 · WATERPAS  •
│  ├─ 4.2 · HOEKMETER  •
│  ├─ 4.3 · LASERAFSTAND  •
│  ├─ 4.4 · WARMTEBEELD  •
│  ├─ 4.5 · CONDENSATIE  •
│  │  └─ → 4.4 · WARMTEBEELD
│  ├─ 4.6 · GELUIDSMETER  •
│  ├─ 4.7 · STEMAPPARAAT  •
│  ├─ 4.8 · TRILLING  •
│  ├─ 4.9 · HOOGTE  •
│  ├─ 4.10 · STOPWATCH  •
│  ├─ 4.11 · LINIAAL  •
│  ├─ 4.13 · LICHT & SPECTRUM  •
│  ├─ 4.14 · CO2-METER  •
│  └─ 4.15 · WIFI-ANALYSE  •
└─ → SOFTWARE
```

## De schermen

### HOOFDMENU  ▸ menu

Startscherm. Vier hoofdgroepen plus rij 5 MODI: één tik start het programma MODI (spellen, wachtpost, wachter, lab) van de micro-SD; de balk bovenaan toont een lopende registratie, rechtsboven de gekozen parameters. Zijbalk: INSTELLINGEN, SLAAP (scherm uit; tik = terug waar je was; meten en registreren gaan door; ook 2x snel op de AAN/UIT-knop drukken, 1x drukken = wakker), BEWAKING, UITZETTEN (vraagt om bevestiging en schakelt M.A.R.S. 14 dan echt uit via de energiechip AXP2101; weer aan met de PWR-knop kort indrukken; met de hand: PWR ± 6 s ingedrukt houden). Accubeveiliging: de accu laadt alleen als het in het kastje tussen 0 en 45 °C is en de laadchip onder 60 °C blijft (anders staat bij de accu LADEN UIT met de reden); zakt de gemiddelde accuspanning een minuut lang onder 3,44 V, dan verschijnt ACCU LEEG en gaat M.A.R.S. na 30 s uit, tenzij de USB-kabel erin gaat.

- Gaat naar: INSTELLINGEN, BEWAKING, 1 · HUISSYSTEMEN, 2.1 · PARAMETERS, 3 · MEDIA, 4 · MEETINSTRUMENTEN, SOFTWARE
- Knoppen: SLAAP, UIT-ZETTEN, JA, UIT, ANNULEER

### INSTELLINGEN  • echt

Instellingen, bewaard na herstart: HELDERHEID (10–100 %), SLAAPTIJD (scherm uit na 1–30 min zonder aanraken, of NOOIT), VOLUME (1–4) en TIKGELUID (aan/uit). Onderaan wifi-adres, signaal en hoe lang M.A.R.S. aan staat. Zijbalk: WIFI en SOFTWARE (gastmodus).

- Gaat naar: WIFI, SOFTWARE
- Knoppen: -, +

### WIFI  • echt

Wifi: M.A.R.S. kent twee netwerken: thuis (gaat altijd voor) en de hotspot van de telefoon (onderweg; HA is dan niet bereikbaar, streaming en internet werken wel). Bovenaan het netwerk waarop hij nu zit (THUIS, HOTSPOT TELEFOON of OPEN); in de elleboog staat dan WIFI, TEL of OPEN met het signaal. Op de hotspot kijkt hij elke 3 minuten of het thuisnetwerk er is en schakelt dan vanzelf terug (een spelende radio stopt dan even). ZOEKEN toont de 6 sterkste netwerken met signaal en BEKEND, OPEN of SLOT. Tik een BEKEND netwerk om ernaar over te schakelen. Tik een OPEN netwerk om er meteen mee te verbinden (wifi-energiebesparing gaat dan uit; bijvoorbeeld onderweg); dat geldt tot de volgende herstart. Is dat netwerk 30 s weg, dan herstart M.A.R.S. vanzelf naar het thuisnetwerk. THUIS herstart naar het thuisnetwerk. INTERNET TEST controleert of het internet bereikbaar is: naam opzoeken (DNS), verbinding met 1.1.1.1 en met de Qmusic-server, met de tijd in ms. Een beveiligd netwerk kies je via het hotspot MARS14-INSTELLEN (opent na 2 minuten zonder wifi).

- Knoppen: ZOEKEN, INTERNETTEST, THUIS

### SOFTWARE  • echt

Software (gastmodus; via INSTELLINGEN > SOFTWARE): start een ander programma van de micro-SD en kom daarna terug. Het gewone programma, MODI (MODI.BIN: SPELLEN, WACHTPOST, WACHTER en LAB, onderling direct wisselen), start je met rij 5 in het HOOFDMENU; dit scherm toont dan de voortgang. De tegels tonen de .BIN-bestanden in de map /APPS op de kaart; onbekende programma's krijgen hun bestandsnaam, of titel/uitleg/kleur uit een NAAM.TXT ernaast. KLAAR = staat al in het gastvak. Eén tik op een tegel start hem: staat hij nog niet in het gastvak, dan schrijft M.A.R.S. hem eerst naar het andere programmavak van het flashgeheugen (balk; niet uitzetten), daarna herstart hij in het gastprogramma. Met TERUG in het gastprogramma (of gewoon uit- en aanzetten of een reset) start M.A.R.S. weer, met alle instellingen, in het hoofdmenu. Programma's zet je op de kaart via http://<adres>/sd (UPLOADEN) of met de kaart in de pc; gebruik de .ota.bin uit de ESPHome-build en een naam van hoogstens 8 tekens.

- Knoppen: VER-NIEUWEN

### BEWAKING  • echt

Bewaking (zijknop BEWAKING in het hoofdmenu; die toont ook UIT, AAN of ALARM): kies met SENSOR een grootheid (temperatuur, vocht, dauwpunt, CO2, luchtdruk, afstand, warmtebeeld, geluid, beweging of licht), zet met − / + de grens en met RICHTING of het alarm BOVEN of ONDER die grens afgaat. WAPENEN zet de bewaking aan; ze werkt op elk scherm, ook als het scherm slaapt. Bij alarm springt M.A.R.S. naar dit scherm, knippert het rood en klinkt een sirene (TOON) en / of knippert het witte LEDje van de lichtsensor (LICHT); NAAR HA stuurt het event esphome.mars14_alarm naar Home Assistant (bijv. voor een Signal-melding). STOP ALARM zet hem stil; pas als de waarde weer veilig is, kan hij opnieuw afgaan. TEST 3 S laat toon en licht 3 seconden horen en zien. VAST / VOLGT: bij VAST blijft het alarm tot je STOP tikt, bij VOLGT loopt het alleen zolang de waarde over de grens is.

- Knoppen: WAPENEN, SENSOR, TEST3 S, TOON, LICHT, NAAR HA, −, +, BOVEN, VAST

### 1 · HUISSYSTEMEN  • echt

Home Assistant via wifi. De balk bovenaan vat de meldingen samen (groen = alles nominaal, oranje = updates of een back-upstoring, rood = rook/CO/water-alarm, grijs = geen verbinding); tik erop voor TECHNIEK. Een rood puntje op knop 1 (hoofdmenu) en 1.3 = er is iets te melden.

- Gaat naar: 1.3 · TECHNIEK, 1.1 · BEDIENING, 1.2 · GEBRUIKERSDATA, 1.4 · AFSTANDSBEDIENING

### 1.1 · BEDIENING  • echt

Bediening via Home Assistant. Tegels: WOONKAMER, EXTRA, TUIN en HAL · NACHT (tik = aan / uit), ALARM (alleen inschakelen; uitschakelen kan niet vanaf M.A.R.S.), ALLES UIT (de vier lampen), TV + ITV (beide samen aan of uit; DEELS = één van de twee staat aan), ALLEEN TV, en AFSTANDSBEDIENING (naar 1.4). Onderin het vermogen van de verlichting.

- Gaat naar: 1.4 · AFSTANDSBEDIENING
- Knoppen: WOONKAMER --, EXTRA --, TUIN --, HAL · NACHT --, ALARM --, ALLES UIT --, TV + ITV --, ALLEEN TV --

### 1.2 · GEBRUIKERSDATA  • echt

Waarden uit Home Assistant: woonkamer (+ doel), buiten (+ dauwpunt), kelder (+ RV), vloeraanvoer (+ pomp), verbruik nu (+ verlichting), CV-aanvoer (+ modulatie), gas vandaag (+ branderstarts) en dauwpunt kelder (+ ventilatierichting). TEMPS en VERMOGEN (zijbalk) tonen alleen de temperaturen of alleen het energieverbruik, groter; nog eens tikken = alles.

- Knoppen: TEMPS, VERMOGEN

### 1.3 · TECHNIEK  • echt

Status uit Home Assistant, met kleur (groen goed, oranje let op, rood fout): aantal updates, back-ups (storingen + laatste goede), bewaking van RPIH/RPIN/HA, veiligheid (rook, CO, water), vakantieschema en het aantal open punten in Klussen en tests.


### 1.4 · AFSTANDSBEDIENING  • echt

Afstandsbediening voor de TV en de KPN ITV-box (Android TV Remote in Home Assistant). Kies in de zijbalk TV of ITV (bewaard); AAN / UIT schakelt het gekozen apparaat. Pijltjes + OK, VOL + / − en STIL (altijd de TV), ZENDER + / −, PLAY / PAUZE, HOME, BACK, MENU en de cijfers 0–9 voor een zendernummer.

- Knoppen: TV, ITV, AAN /UIT, OK, VOL +, STIL, VOL −, ZENDER +, PLAY / PAUZE, ZENDER −, HOME, BACK, MENU, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9

### 2.1 · PARAMETERS  • echt

Kies welke grootheden je wilt meten (tik = aan/uit). De eerste drie komen in de GRAFIEK, alle gekozen in de REGISTRATIE. ALLES UIT wist de keuze, KLIMAAT-SET kiest temperatuur, RV, dauwpunt, CO2 en luchtdruk. De keuze blijft bewaard; het hoofdmenu toont hem rechtsboven. VERDER gaat naar de weergave.

- Gaat naar: 2.2 · WEERGAVE
- Knoppen: ALLESUIT, KLIMAAT-SET

### 2.2 · WEERGAVE  ▸ menu

Kies hoe je meet: live in grote getallen, als lopende grafiek of als registratie op de SD-kaart. SENSOR-SCAN (zijbalk) gaat naar 2.1 PARAMETERS.

- Gaat naar: 2.1 · PARAMETERS, 2.5 · ACTUEEL, 2.4 · GRAFIEK, 2.3 · REGISTRATIE

### 2.3 · REGISTRATIE  • echt

Langdurig meten naar de micro-SD. Stel DUUR en INTERVAL in met - en +, tik START. Elke meting wordt een regel in REG_<datum>_<tijd>.CSV met de kolommen van de keuze in 2.1 (vastgelegd bij START); stopt vanzelf na de gekozen duur. De rode balk in het hoofdmenu toont een lopende registratie. ACCU toont USB of de geschatte accuduur; is de duur langer dan de accu en zit er geen USB in, dan weigert START met SLUIT M.A.R.S. 14 AAN OP EEN VASTE VOEDING (tijdens een registratie volgt een waarschuwing). NAAR HA (aan/uit): elke meting gaat dan ook naar Home Assistant (event esphome.mars14_meting, bijvoorbeeld voor een automatisering of het logboek). ZUINIG (aan/uit): de sensoren meten minder vaak (klimaat elke 10 s, camera 1x per seconde, laser 1x per seconde), zodat de accu langer meegaat.

- Knoppen: NAAR HA, ZUINIG, -, +, START

### 2.4 · GRAFIEK  • echt

Lopende grafiek van de eerste drie gekozen grootheden (2.1), elk met een eigen schaal. Elke 5 s wordt alles in het geheugen bewaard (het laatste uur, ook als dit scherm dicht is). 5 / 15 / 60 MIN kiest het venster, PAUZE stopt het bijhouden, MIN/MAX toont het bereik in de pillen, EXPORT schrijft het venster als GRAF_<datum>_<tijd>.CSV naar de micro-SD.

- Knoppen: MIN/MAX, EXPORT, 5 MIN, 15 MIN, 60 MIN, PAUZE

### 2.5 · ACTUEEL  • echt

Live in grote getallen: precies de grootheden gekozen in 2.1 PARAMETERS (1–3: volle breedte, 4–6: twee kolommen, 7–10: kleiner). Onderaan het klimaatoordeel (DROOG onder 30 % RV, VOCHTIG boven 65 %). PARAMETERS (zijbalk) gaat direct naar de keuze.

- Gaat naar: 2.1 · PARAMETERS

### 3 · MEDIA  ▸ menu

Geluid: opnemen, toon maken, analyseren en (later) streaming. VOLUME (zijbalk) stapt rond door 1 t/m 4 (−18 / −9 / 0 / +9 dB) voor afspelen én knoptikjes; blijft bewaard. Zijbalk: VOLUME en de vrije ruimte op de micro-SD.

- Gaat naar: 3.1 · RECORDER, 3.2 · TOONGENERATOR, 3.3 · ANALYSER, 3.4 · STREAMING
- Knoppen: VOL +, VOL −

### 3.1 · RECORDER  • echt

Geluidsrecorder met zes geheugenblokken M1 t/m M6. Kies een blok, tik de rode knop om op te nemen of te stoppen, AFSPELEN via het luidsprekertje, WIS BLOK maakt het blok leeg, VOLUME (zijbalk) 1 t/m 4. DUUR (zijbalk) zet de maximale opnameduur per blok op 1, 5 of 15 minuten.

- Knoppen: DUUR, VOL +, VOL −, OPNEMEN, M1, M2, M3, M4, M5, M6, AFSPELEN, WIS BLOK

### 3.2 · TOONGENERATOR  • echt

Toongenerator via het luidsprekertje: SINUS, BLOK, RUIS of SWEEP (100 Hz → 10 kHz in 10 s). De frequentie stel je per cijfer in met de pijltjes erboven en eronder (20 Hz – 20 kHz), of met de snelkeuzes 440 HZ en 1 KHZ; rechts de noot en hoeveel cent ernaast. Het venster eronder toont de golfvorm (twee periodes met hun duur). START / STOP; VOL + / VOL − in de zijbalk. Stopt vanzelf als je het scherm verlaat.

- Knoppen: VOL +, VOL −, SINUS, BLOK, RUIS, SWEEP, 440 HZ, 1 KHZ, START

### 3.3 · ANALYSER  • echt

Live geluidsspectrum (48 banden) met piekfrequentie en niveau. PAUZE zet het beeld stil, OPSLAAN schrijft het spectrum naar SPEC_<datum>_<tijd>.CSV. PIEK VAST laat per band een wit streepje op de hoogste waarde staan (zakt langzaam terug), LOG / LIN wisselt de schaal (dB of lineair). NAAR TOON opent de toongenerator op de gemeten piekfrequentie. GEHOOR-MASKER tekent de gehoordrempel (wit: zachter hoor je niet) en de maskeerdrempel (oranje: een harde toon verbergt zachtere tonen ernaast); balkjes daaronder worden grijs = wel aanwezig, maar onhoorbaar (alleen in LOG).

- Gaat naar: 3.2 · TOONGENERATOR
- Knoppen: PIEKVAST, LOG /LIN, GEHOOR-MASKER, PAUZE, OPSLAAN

### 3.4 · STREAMING  • echt

Internetradio via wifi: QMUSIC LIMBURG, L1 RADIO, QMUSIC, NPO RADIO 2, NPO 3FM en RADIO 538 (MP3-streams). Tik een zender (tik een andere om te wisselen), STOP zet hem uit; de gekozen zender licht op, onderaan de status. De radio speelt door op andere schermen; tikjes, toongenerator en opnemen zijn stil zolang hij speelt. VOLUME in de zijbalk.

- Knoppen: VOL +, VOL −, QMUSIC LIMBURG, L1 RADIO, QMUSIC, NPO RADIO 2, NPO 3FM, RADIO 538, STOP

### 4 · MEETINSTRUMENTEN  ▸ menu

M.A.R.S. als gereedschap. Knoppen zonder eigen scherm openen 'DIT SCHERM VOLGT'. PIEP AAN / PIEP UIT zet het tikje van alle knoppen aan of uit (blijft bewaard na herstart; tijdens een geluidsopname piept hij nooit). KALIBRATIE gaat naar het kompas om het te kalibreren.

- Gaat naar: 4.12 · KOMPAS, 4.1 · WATERPAS, 4.2 · HOEKMETER, 4.3 · LASERAFSTAND, 4.4 · WARMTEBEELD, 4.5 · CONDENSATIE, 4.6 · GELUIDSMETER, 4.7 · STEMAPPARAAT, 4.8 · TRILLING, 4.9 · HOOGTE, 4.10 · STOPWATCH, 4.11 · LINIAAL, 4.13 · LICHT & SPECTRUM, 4.14 · CO2-METER, 4.15 · WIFI-ANALYSE
- Knoppen: PIEPAAN

### 4.1 · WATERPAS  • echt

Waterpas. 2D (BEL): een ronde libel met ringen voor 1°, 2°, 5° en 10° (fijn in het midden, grof aan de rand); de bel gaat naar de hoge kant en trekt een kort spoor. Rechts de totale helling, mm/m en per as (X lengte, Y breedte) een mini-waterpas; onderaan WATERPAS (binnen 0,5°). 1D (BUIS): een buislibel met de waarde, mm/m en 1 : n, en daaronder een zijaanzicht waarin een plank 10× overdreven meekantelt. NUL meet relatief vanaf de huidige stand, HOUD zet het stil.

- Knoppen: NUL, HOUD, 1D / 2D

### 4.2 · HOEKMETER  • echt

Hoekmeter (gradenboog) met de bewegingssensor. Plat neergelegd: de helling in de lengte; rechtop op de onderrand: de hoek van die rand. De balk kantelt mee, de gekleurde sector toont de hoek, de bolletjes op 0°, 45° en 90° worden groen als je er precies op zit (waterpas, verstek, haaks). Onder de hoek de HELLING in % en de VERHOUDING 1 : n (afschot, bijv. 1 : 100 voor een afvoer). NUL meet vanaf de huidige stand, ABSOLUUT weer t.o.v. waterpas, VASTHOUDEN zet de waarde stil.

- Knoppen: NUL, ABSO-LUUT, VAST-HOUDEN

### 4.3 · LASERAFSTAND  • echt

Laserafstandmeter (VL53L1X, tot ±4 m). Bovenaan een zijaanzicht op schaal: M.A.R.S., de pulserende laserstraal, de meetkegel (27°) en het doel met de grootte van de meetvlek. Groot de afstand in m, mm en cm, rechts of het doel NADERT, VERWIJDERT of STIL staat (m/s) en of de meting geldig is. MODUS wisselt: AFSTAND (grafiek van 10 s, MIN/MAX; MEET zet vast), OPPERVLAK (lengte × breedte = m²), INHOUD (× hoogte = m³ of liter) en PYTHAGORAS (schuin naar een punt en recht vooruit = de hoogte ertussen). MEET legt de volgende maat vast, WIS begint opnieuw, PRECIES wisselt SNEL (50 ms) → PRECIES (200 ms: rustiger en verder) → GEMIDDELD (gemiddelde van de laatste 25 geldige metingen, met de spreiding; MEET legt dan het gemiddelde vast). BUNDEL wisselt BREED (27°) en SMAL (± 15°, accepteert ook een zwakker signaal): smal mikt preciezer en heeft minder last van lampen en randen. Tik op het zijaanzicht (pil VANAF) om het nulpunt te kiezen: VOOR = de voorkant met het lasergat (geijkt op 0,5 en 1 m), ACHTER = de achterkant van M.A.R.S. (+ 148 mm), om tegen een muur te zetten en een binnenmaat te meten; het streepje en de pil in het zijaanzicht tonen het nulpunt: rood = VOOR, geel = ACHTER (bewaard). Rechts staan SIGNAAL en OMGEVING (licht): een zwak signaal of veel omgevingslicht geeft geen geldige meting.

- Knoppen: MODUS, MEET, WIS, SNEL, BUNDEL BREED

### 4.4 · WARMTEBEELD  • echt

Warmtebeeld van de MLX90640 (32 × 24 punten, vloeiend vergroot). Kruisje = MIDDEN-waarde; rechts de kleurenschaal met hoogste en laagste temperatuur. SPIEGEL en OMDRAAIEN zetten het beeld de goede kant op; OPSLAAN bewaart IR_<datum>_<tijd>.BMP (plaatje) en .CSV (alle temperaturen).

- Knoppen: SPIEGEL, OMDRAAIEN, OPSLAAN

### 4.5 · CONDENSATIE  • echt

Condensatiecheck: het warmtebeeld vergeleken met het dauwpunt van de lucht (SHT45). Blauw = kouder dan het dauwpunt (daar slaat vocht neer), geel/oranje = minder dan 3 °C erboven, grijs = veilig. Rechts dauwpunt, luchtwaarden en de koudste plek; onderaan het oordeel.

- Gaat naar: 4.4 · WARMTEBEELD

### 4.6 · GELUIDSMETER  • echt

Geluidsmeter als wijzermeter van 30 tot 110 dB met zones (groen tot 70, oranje tot 85, rood daarboven = bij langdurig luisteren schadelijk) en de woorden STIL, PRATEN, DRUK, HARD. Het rode driehoekje is het maximum; onderin MAX en het gemiddelde van 10 s, en de laatste minuut als grafiek met de 85 dB-lijn. MAX HOUD toont groot het maximum, SNEL / LANGZAAM wisselt de reactiesnelheid, RESET MAX begint opnieuw. Nog niet gekalibreerd: schatting.

- Knoppen: MAXHOUD, SNEL, RESETMAX

### 4.7 · STEMAPPARAAT  • echt

Stemapparaat met wijzermeter: de wijzer staat op hoeveel cent je naast de noot zit (groen = binnen 5 cent, oranje = tot 20, rood = verder). In het midden de noot met octaaf, links en rechts de buurnoten (te laag / te hoog). De stroboscoopband staat stil als je zuiver bent en loopt naar rechts (te hoog) of links (te laag). Onderin de 12 noten, of bij GITAAR de 6 open snaren, met de huidige oplichtend. A4 (zijbalk) wisselt de stemtoon 440 / 442 / 432 Hz.

- Knoppen: A4440, GITAAR

### 4.8 · TRILLING  • echt

Trillingsmeter in drie richtingen: per as (X, Y, Z) een lopende lijn van de laatste 5 s (afwijking van de zwaartekracht, schaal past zich aan), met RMS en een schatting van de frequentie. Rechts een 3D-doos: hoe groter in een richting, hoe sterker de trilling daar (logaritmisch); daaronder totaal, oordeel (STIL, LICHT, MERKBAAR, STERK), de sterkste richting en de piek. WIS PIEK zet de piek op nul. 50 metingen/s: tot ongeveer 25 Hz.

- Knoppen: WISPIEK

### 4.9 · HOOGTE  • echt

Hoogtemeter met de DPS310. Links een hoogteband zoals in een vliegtuig: het hoogteverschil t.o.v. NUL (tik NUL op de begane grond), nauwkeurig tot ±0,1 m. In het midden een huis in doorsnede (verdiepingen van 2,7 m) met een poppetje op jouw hoogte en de verdieping. Rechts de luchtdruk, een schatting van de hoogte boven zee (t.o.v. 1013 hPa) en de luchtdruk van het laatste uur als grafiek met trendpijl: STIJGT (beter weer), STABIEL of DAALT (slechter weer).

- Knoppen: NUL

### 4.10 · STOPWATCH  • echt

Stopwatch als analoge klok: de secondewijzer loopt vloeiend rond, het kleine wijzertje telt minuten (tot 30). Rechts de tijd tot op 1/100 s en de rondetijden (nieuwste bovenaan, tot 6) met balkjes: de snelste groen, de traagste rood. START/STOP (en DOORGAAN), RONDE bewaart een tussentijd, RESET wist alles als hij stilstaat. Loopt door als je het scherm verlaat.

- Knoppen: START, RONDE, RESET

### 4.11 · LINIAAL  • echt

Liniaal op ware grootte langs de onder- en rechterrand, in CM (streep per mm) of INCH (streep per 1/16"); de knop wisselt (bewaard). Met de schuifmaat: leg een voorwerp op het scherm en sleep de twee bekken (oranje en paars) naar de randen; bovenaan de afstand groot, met de omrekening naar de andere eenheid. Meet vanaf de rand van het beeld, niet van de behuizing.

- Knoppen: CM

### 4.12 · KOMPAS  • echt

Kompas (QMC5883P): draaiende kompasroos met graden (cijfers ×10), N O Z W en tussenstreken, rode noordpijl; de oranje streep bovenaan is de richting waarin je wijst. Rechts koers in graden, windrichting (16 streken) en veldsterkte (aarde in NL ±49 µT). DOEL VAST onthoudt de huidige koers als doel: een blauwe markering op de roos en hoeveel graden LINKS of RECHTS je moet draaien (OP KOERS binnen 3°); nog een tik wist het doel. Eerst KALIBREREN: tik, draai langzaam in alle richtingen (achtjes) tot 100 %, tik opnieuw. Plat houden.

- Knoppen: KALI-BREREN, DOELVAST

### 4.13 · LICHT & SPECTRUM  • echt

Licht en spectrum van de AS7341: het spectrum als regenboogcurve van 400 tot 700 nm door de 8 kleurkanalen, met de piekkleur; rechts apart het nabij-infrarood (NIR). Bovenaan ≈ LUX, ≈ KELVIN (kleurtemperatuur) en een rondje in de kleur van het licht; onderaan de kelvinschaal van warm naar koel met een pijltje, en licht-%, IR-% en flikker. LED zet het witte lampje aan (kleur van voorwerpen), FLIKKER meet 100 / 120 Hz, IJK − / IJK + stellen de luxfactor bij (bewaard).

- Knoppen: LEDUIT, FLIK-KER, LUX IJK −, LUX IJK +

### 4.14 · CO2-METER  • echt

CO2-meter (SCD40, elke 5 s, gecorrigeerd met de luchtdruk van de DPS310). Een ringmeter van 400 tot 2400 ppm: groen FRIS (< 800), geel MATIG, oranje SLECHT (vanaf 1200: ventileren) en rood ZEER SLECHT (> 2000). Rechts het advies, hoe snel het stijgt of daalt (ppm per minuut, over 10 minuten) met de tijd tot 1200 of 800 ppm, en het laatste uur als grafiek. De sensor ijkt zichzelf (rekent erop dat hij af en toe buitenlucht van ±420 ppm ziet).


### 4.15 · WIFI-ANALYSE  • echt

Wifi-analyser met de radio van de ESP32-S3 (2,4 GHz, kanaal 1–13; 5 GHz ziet hij niet). Scant alleen zolang dit scherm open is. WEERGAVE wisselt: KANALEN (elk netwerk als heuvel over zijn kanalen, hoe hoger hoe sterker; onderin de drukte op kanaal 1, 6 en 11 en het advies), RADAR (draaiende straal, sterke zenders dichter bij het midden, mesh-netwerken met meerdere zenders), LIJST (de 9 sterkste met kanaal, signaal, beveiliging en wifi-standaard; tik er een) en ZOEKEN (grote signaalmeter voor één zender, WARMER / KOUDER, afstandsschatting; scant dan alleen dat kanaal, dus snel). GEIGER laat bij ZOEKEN tikken: sneller en hoger naarmate je dichterbij komt. PAUZE zet de scan stil.

- Knoppen: WEER-GAVE, GEIGER, PAUZE

## Sensoren en schermen

Welke sensor welk scherm voedt. • aangesloten · ◐ ligt klaar · ○ onderweg.

| Sensor | Adres | Meet | Nu op | Later ook op |
|---|---|---|---|---|
| • **SHT45** | 0x44 | temperatuur · luchtvochtigheid · dauwpunt | 2.5 ACTUEEL, 4.5 CONDENSATIE, 2.4 GRAFIEK, 2.3 REGISTRATIE | – |
| • **AS7341** | 0x39 | licht · kleurspectrum · infrarood | 4.13 LICHT & SPECTRUM, 2.5 ACTUEEL, 2.4 GRAFIEK, 2.3 REGISTRATIE | – |
| • **MLX90640** | 0x33 | warmtestraling (32 × 24) | 4.4 WARMTEBEELD, 4.5 CONDENSATIE, 2.5 ACTUEEL, 2.4 GRAFIEK, 2.3 REGISTRATIE | – |
| • **QMI8658** | op bord | versnelling · draaiing | 4.1 WATERPAS, 4.2 HOEKMETER, 4.8 TRILLING, 2.4 GRAFIEK, 2.3 REGISTRATIE | 4.12 KOMPAS |
| • **MICROFOON** | op bord | geluid (via ES8311) | 3.1 RECORDER, 3.3 ANALYSER, 4.6 GELUIDSMETER, 4.7 STEMAPPARAAT, 2.5 ACTUEEL, 2.4 GRAFIEK, 2.3 REGISTRATIE | – |
| • **LUIDSPREKER** | op bord | geluid afspelen (uitgang) | 3.1 RECORDER, 3.2 TOONGENERATOR, 3.4 STREAMING | – |
| • **TOUCH** | op bord | aanraking (FT6336) | alle schermen | – |
| • **VL53L1X** | 0x29 | afstand (laser, tot ±4 m) | 4.3 LASERAFSTAND, 2.5 ACTUEEL, 2.4 GRAFIEK, 2.3 REGISTRATIE | – |
| • **QMC5883P** | 0x2C | magnetisch veld (kompas) | 4.12 KOMPAS | – |
| • **SCD40** | bus B | CO₂ (met ventilatieadvies) | 4.14 CO2-METER, 2.5 ACTUEEL, 2.4 GRAFIEK, 2.3 REGISTRATIE | – |
| • **DPS310** | 0x77 | luchtdruk · hoogte | 4.9 HOOGTE, 2.5 ACTUEEL, 2.4 GRAFIEK, 2.3 REGISTRATIE | – |

## Bestanden op de micro-SD (map `MARS14`)

| Bestand | Komt van | Inhoud |
|---|---|---|
| `REG_<datum>_<tijd>.CSV` | 2.3 REGISTRATIE | één regel per interval: tijd + de grootheden gekozen in 2.1 |
| `GRAF_<datum>_<tijd>.CSV` | 2.4 GRAFIEK → EXPORT | het getoonde venster (5/15/60 min), één regel per 5 s |
| `SPEC_<datum>_<tijd>.CSV` | 3.3 ANALYSER → OPSLAAN | 48 frequentiebanden met niveau, piek en dB |
| `M1.WAV` … `M6.WAV` | 3.1 RECORDER | geluidsopnames per geheugenblok (vaste namen) |
| `IR_<datum>_<tijd>.BMP` | 4.4 WARMTEBEELD → OPSLAAN | het warmtebeeld als plaatje (320 × 240 + kleurenschaal) |
| `IR_<datum>_<tijd>.CSV` | 4.4 WARMTEBEELD → OPSLAAN | alle 768 temperaturen (24 regels × 32), met min/max/midden |

Datum en tijd in de naam zien eruit als `IR_2026-11-30_14-32-05.BMP`; elk CSV-bestand begint met een regel `# opgeslagen 2026-11-30 14:32:05` (registratie: `# gestart …`). Is de klok nog niet gelijkgezet (geen wifi en een lege klokbatterij), dan krijgt een bestand het oude volgnummer, zoals `IR001.BMP`.

Ophalen via wifi: `http://<apparaat>/sd` toont alle bestanden met datum en tijd, nieuwste bovenaan, met DOWNLOAD en WIS.
