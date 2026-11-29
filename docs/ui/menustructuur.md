# M.A.R.S. 14 – menustructuur v0.4 (ontwerp)

*Werkdocument. v0.1 op 13-11-2026; v0.2 met menu 1 en 3 en een capaciteitsanalyse; v0.3 met menu 4 (meetinstrumenten); v0.4 (15-11) met de AS7341-spectraalsensor (licht, kleurtemperatuur, flikker, spectrum). Open punten krijgen gaandeweg het project hun invulling. De schermschetsen staan in [`mockups.html`](mockups.html) en [`../images/ui-mockups.png`](../images/ui-mockups.png).*

> **Wat er nu echt in de firmware zit**, met per scherm de knoppen en of het echt meet: zie de automatisch bijgehouden handleiding [`menuboom.md`](menuboom.md).

## De naam: M.A.R.S. 14

**M**ultiple **A**tmospheric & **R**adiometric **S**ensors · **14 zintuigen** (vastgelegd 16-11-2026). De 14 staat voor het huisnummer van het schip én voor de veertien grootheden die M.A.R.S. rechtstreeks waarneemt: temperatuur, luchtvochtigheid, CO₂, luchtdruk, warmtestraling, afstand, magnetisch veld, lichtsterkte, lichtkleur, lichtflikker, versnelling, rotatie, geluid en aanraking. De volledige tabel met sensoren staat in de [README](../../README.nl.md#de-14-zintuigen).

## Algemeen

- **Scherm:** 3,5", liggend, 480 × 320 px, met LCARS-opbouw: een elleboog links/boven, een titelbalk bovenaan en knoppen als "pillen".
- **Wakker worden:** door oppakken (bewegingssensor), door het scherm aan te raken of met de PWR-knop. M.A.R.S. opent dan altijd in het **hoofdmenu**.
  - Uitzondering: loopt er een registratie of een geluidsopname, dan staat bovenaan het hoofdmenu een balk met **● REG 02:13 / 24:00**. Tik je daarop, dan ga je er direct naartoe.
- **Statusbalk** op elk scherm: tijd (van de klok op het bord, dus ook zonder wifi), accu-% met laadsymbool, wifi en een REG-indicator.
- **Terug:** linksonder staat altijd **TERUG**. Lang drukken op de titelbalk brengt je naar het hoofdmenu.
- **Slapen:** na een instelbare tijd zonder aanraking gaat het scherm uit. Dat gebeurt niet in weergaven die live meten, tenzij je dat zo instelt.
- **Eén "app" tegelijk:** er draait steeds één zware functie tegelijk (bijvoorbeeld warmtebeeld, streaming, analyser of opname). Dat houdt geheugen en rekenkracht beheersbaar (zie *Capaciteit*). Een registratie op de achtergrond mag wel doorlopen.

## Hoofdmenu

| Knop | Naam | Inhoud |
|---|---|---|
| 1 | **HUISSYSTEMEN** | Home Assistant: bediening, gebruikersdata, technische systemen |
| 2 | **SENSORSCAN** | De tricorderfunctie: alle eigen sensoren inzetten |
| 3 | **MEDIA** | Recorder, toongenerator, audio-analyser, streaming |
| 4 | **MEETINSTRUMENTEN** | M.A.R.S. als gereedschap: waterpas, laserafstand, IR-thermometer, enz. |
| klein | **INSTELLINGEN** | Schermtijd, helderheid, eenheden, kalibratie, volume, wifi- en accu-info |
| klein | **SLAAP** | Scherm direct uit |

## Menu 1 – HUISSYSTEMEN (HA)

Een submenu met drie onderdelen:

| | Onderdeel | Voorbeelden | Soort |
|---|---|---|---|
| 1.1 | **BEDIENING** | licht (per ruimte), alarm, scènes | schakelen (tegels) |
| 1.2 | **GEBRUIKERSDATA** | temperaturen (binnen, buiten, kelder, vloer), luchtvochtigheid, vermogens (verbruik, CV) | uitlezen |
| 1.3 | **TECHNIEK** | updates, back-ups, systeembewaking, zomer/winter-regeling, vakantieregeling, onderhoudsrooster | status + regelingen aan/uit |

- **Meldingen:** heeft 1.3 iets te melden (een mislukte back-up, beschikbare updates of achterstallig onderhoud), dan verschijnt er een rode meldingsbalk in het submenu en een rood puntje op knop 1 in het hoofdmenu.
- **Alarm uitschakelen:** dat vraagt om een **pincode** op M.A.R.S. Het apparaat is draagbaar en kan dus ook in andere handen terechtkomen. Inschakelen kan zonder pincode.
- **Vaste lijst:** in ESPHome wordt elke HA-entiteit vooraf in de configuratie vastgelegd. Een tegel toevoegen betekent dus de configuratie aanpassen en opnieuw flashen. Dat gaat via wifi (OTA) en duurt een paar minuten.
- **Mini-grafiekjes** bij gebruikersdata bouwt M.A.R.S. zelf op uit de waarden die het binnenkrijgt. De HA-geschiedenis ophalen kan ESPHome niet direct.

## Menu 2 – SENSORSCAN

*(ongewijzigd ten opzichte van v0.1; de precieze uitwerking volgt)*

### 2.1 Parameterkeuze (meerdere tegelijk)

| Parameter | Sensor | Snelste interval* | Opmerking |
|---|---|---|---|
| Temperatuur | SHT45 | 1 s | nauwkeurigste temperatuur |
| Luchtvochtigheid | SHT45 | 1 s | |
| Dauwpunt | berekend | 1 s | uit temperatuur + luchtvochtigheid |
| CO₂ | SCD40 | **5 s** (zuinig: ~30 s) | de SCD40 meet periodiek; losse metingen op verzoek kunnen alleen met de SCD41 |
| Luchtdruk | BMP390 | 1 s | geeft ook hoogte en weertrend |
| Afstand | VL53L1X | 0,1 s | |
| Warmtebeeld | MLX90640 | ~0,5 s | in een grafiek: min / max / gemiddeld / midden; als beeld: alleen *Actueel* |
| *Geluidsniveau* (voorstel) | microfoon | 0,1 s | indicatie in dB, niet geijkt |
| *Beweging/trilling* (voorstel) | QMI8658 | 0,1 s | handig om een trillende pomp of machine te meten |
| Licht | AS7341 | 0,1–1 s | lux; optioneel ook kleurtemperatuur (K) en flikker (Hz) als extra waarden |

\* Het interval in 2.3 kan nooit korter zijn dan de traagste gekozen sensor.

### 2.2 Weergave

1. **ACTUEEL:** grote getallen in LCARS-stijl. Bij Warmtebeeld het beeld zelf, met een richtkruis en min/max.
2. **GRAFIEK (live):** een lopende grafiek van de laatste periode (5 / 15 / 60 min), die alleen in het geheugen wordt bewaard.
3. **REGISTRATIE:** langdurig meten met een instelbare **duur** en een instelbaar **interval** → 2.3.

### 2.3 Registratie instellen

- **Duur:** 10 min … 7 dagen. **Interval:** 1 s … 1 uur. M.A.R.S. rekent het aantal metingen, de opslag en **benodigde tijd versus beschikbare accutijd** uit.
- **Accucontrole:** is de duur langer dan de accu aankan en zit er geen USB-voeding in, dan verschijnt **"SLUIT M.A.R.S. 14 AAN OP EEN VASTE VOEDING"** en kan START pas als de USB-voeding er is. De lader (AXP2101) herkent die voeding zelf. Valt de voeding tijdens de meting weg en is de accu niet genoeg, dan volgen een alarm en een melding (ook naar HA); de gegevens tot dat moment blijven bewaard.
- **Stroomprofielen** (schattingen, meten we later):

  | Profiel | Ongeveer | 2000 mAh ≈ |
  |---|---|---|
  | scherm aan + wifi | 150–250 mA | 7–11 u |
  | scherm uit, wifi aan (live naar HA) | 80–120 mA | 14–21 u |
  | scherm uit, wifi uit, slapen tussen metingen | 10–25 mA | 3–7 dagen |

### 2.4 Tijdens en na de registratie

Bij wakker worden zie je de voortgang en een STOP-knop. Daarna kun je de grafiek bekijken (in- en uitzoomen), de min/max/gemiddelde zien en de CSV exporteren. Live naar HA kan optioneel.

## Menu 3 – MEDIA

| | Functie | Inhoud |
|---|---|---|
| 3.1 | **RECORDER** | Geluidsopname met een instelbare **duur** (net als bij de registratie) en **kwaliteit** (16 kHz spraak / 44,1 kHz muziek). Met **6 geheugenblokken M1–M6**: tik = afspelen, lang drukken = opnemen of wissen. Langere opnames gaan als WAV op de micro-SD. Ook hier een accucontrole bij lange opnames. |
| 3.2 | **TOONGENERATOR** | Sinus, blok, driehoek, ruis en sweep. Frequentie en volume instelbaar, met snelkeuzes (50 Hz, 440 Hz, 1 kHz). |
| 3.3 | **AUDIO-ANALYSER** | Live spectrum (FFT) met 64–128 balken en de LCARS-kleuren, de **piekfrequentie** in Hz, het niveau in dB, piek vasthouden, en een log- of lin-schaal. |
| 3.4 | **STREAMING** | **6 vaste zenders** (internetradio, MP3), vooraf in de configuratie ingesteld. Optioneel: M.A.R.S. als mediaspeler in HA / Music Assistant. |

**Leuke combinatie:** de toongenerator en de analyser samen vormen een **akoestische test**. M.A.R.S. speelt een sweep af en meet die terug, bijvoorbeeld om te zien hoe een ruimte of luidspreker klinkt. Of de audiochip tegelijk kan afspelen en opnemen ("full duplex"), testen we op het echte bord.

## Menu 4 – MEETINSTRUMENTEN

**Verschil met SENSORSCAN:** SENSORSCAN meet omgevingswaarden over langere tijd, met grafiek en registratie. MEETINSTRUMENTEN zijn gereedschappen voor **één taak op dat moment**, elk met een eigen scherm en handige knoppen als **NUL** (nulpunt zetten), **HOUD** (waarde vasthouden), **MIN/MAX** en **REKEN** (rekenfunctie).

| | Instrument | Sensor | Wat het doet | Haalbaarheid* |
|---|---|---|---|---|
| 4.1 | **WATERPAS** | QMI8658 (versnelling) | Libel in 1D (op de lange of korte kant) of 2D ("dooslibel"), hoek in ° en helling in % / mm per m. Piept bij 0,0°. | Na kalibratie (omkeermethode) ±0,1–0,2°, zonder kalibratie ±0,5–1° |
| 4.2 | **HOEKMETER** | QMI8658 | Hoek tussen twee vlakken: leg op vlak A en druk op NUL, leg op vlak B en lees de hoek af. Handig voor verstek, dakhelling of een schuine kast. | Als waterpas |
| 4.3 | **LASERAFSTAND** | VL53L1X | Afstand met HOUD en MIN/MAX. REKEN: **oppervlakte** (2 metingen → m²) en **inhoud** (3 metingen → m³). Optie: meten vanaf de achterkant van de behuizing in plaats van de voorkant. | Binnen tot ±4 m (in het donker het verst); in sterk (zon)licht veel minder; nauwkeurigheid enkele mm tot cm |
| 4.4 | **IR-THERMOMETER** | MLX90640 | Puntmeting met een richtkruis (middelste pixels) en een instelbare **emissiviteit** (mat ↔ glanzend). Ook MIN/MAX in beeld. | ±1–1,5 °C; glanzende of metalen oppervlakken vragen een andere emissiviteit |
| 4.5 | **CONDENSATIECHECK** | MLX90640 + SHT45 | Vergelijkt de **oppervlaktetemperatuur** van een muur of leiding met het **dauwpunt** van de lucht. Uitslag: *GEEN / LET OP / CONDENSATIE*. Ideaal voor de kelder, kozijnen en koudebruggen. | Combinatie van bestaande metingen, ±1–2 °C marge |
| 4.6 | **GELUIDSMETER** | microfoon | dB met MIN/MAX/HOUD en een staafgrafiek. | Relatief; met een eenmalige ijking tegen een referentie ±2–3 dB |
| 4.7 | **STEMAPPARAAT** | microfoon (FFT) | Toon, octaaf en afwijking in **cent**, met een wijzer. A4 = 440 Hz instelbaar. | Goed haalbaar (±1–2 cent) |
| 4.8 | **TRILLINGSMETER** | QMI8658 (FFT) | Trillingssterkte (g) en **dominante frequentie** (Hz) van een pomp, wasmachine of ventilator. | Tot ~200–400 Hz, afhankelijk van de meetsnelheid |
| 4.9 | **HOOGTEVERSCHIL** | BMP390 | NUL zetten op punt A, dan het hoogteverschil naar punt B aflezen (trap, verdieping). Ook barometer en weertrend. | Relatief ±0,1–0,3 m bij een korte meting |
| 4.10 | **STOPWATCH / TIMER** | klokchip | Stopwatch met rondetijden, aftelwekker met een toon via de speaker. | Eenvoudig |
| 4.11 | **LINIAAL** | scherm | Liniaal van ±74 mm op het scherm zelf (480 px ≈ 74 mm). | Na ijking ±0,5 mm |
| 4.12 | **KOMPAS** | QMC5883P + QMI8658 | Kompasroos met graden en windrichting, **gecompenseerd voor scheef houden** (de bewegingssensor corrigeert de hoek). Instelbare **declinatie** voor het geografische noorden (NL ca. +2 à 3°). Kalibreren door M.A.R.S. een paar keer in een 8-beweging rond te draaien. | Na kalibratie ±1–3°; staal, magneten en stroomkabels in de buurt verstoren de meting |
| 4.13 | **LICHT & SPECTRUM** | AS7341 | Vier weergaven: **lux** (lichtmeter), **kleurtemperatuur** in K (warm- of koelwit), **flikker** (knippert een LED-lamp onzichtbaar?) en het **spectrum** in 8 kleurbanden (415–680 nm) + nabij-infrarood. Met het LEDje op het bordje ook de **kleur van een oppervlak** meten. Kijkt omhoog door het venster in de voorkant, met een diffuser voor een gelijkmatige lichtinval. | Relatief; lux en kleurtemperatuur na een eenmalige ijking tegen een referentie (bv. een luxmeter-app) ±10 %; geen officieel ESPHome-component → eigen component |

\* Schattingen; we controleren ze op het echte bord.

**Kan (nog) niet:**
- ~~Kompas~~ → is nu **4.12**, met een extra QMC5883L-kompasje (GY-271, €3–8) aan de I²C-keten. Het bordje komt op de tussenwand van de sensorkamer, ±80 mm van de speakermagneet. Gebruik daar messing of RVS-A4-schroefjes (ook de messing inzetmoeren zijn prima). Let bij aankoop op de chipopdruk: onder dezelfde naam GY-271 worden ook andere chips geleverd (HMC5883L, adres 0x1E, andere software).
- ~~Luxmeter / kleurmeter~~ → is nu **4.13**, met de AS7341 (Adafruit, STEMMA QT) achter een venster met diffuser in het blauwe paneel. Daarvoor vervallen 2 van de 8 ventilatiesleuven in de voorkant.

## Capaciteit van het bord

| Bron | Beschikbaar | Gevolg |
|---|---|---|
| **Processor** | ESP32-S3, 2 kernen × 240 MHz, met DSP-instructies | De FFT voor de analyser (1024 punten, tientallen keren per seconde), MP3 decoderen en de sensoren gaan elk prima, maar **niet allemaal tegelijk**. Vandaar *één app tegelijk*. |
| **Werkgeheugen** | 512 kB intern + **8 MB PSRAM** | De schermbuffers, wifi, audiobuffers en grafiekbuffers passen. Audio-opname in het geheugen: ±2 MB/min bij 16 kHz, dus alleen korte memo's; langere opnames gaan naar de SD. |
| **Flash** | 16 MB | De firmware met alle functies is naar schatting 3–5 MB, ×2 voor OTA-updates. Er blijft ruimte over voor de **6 geheugenblokken** (bijvoorbeeld 6 × ±40 s bij 16 kHz) en voor instellingen en geluidjes. |
| **micro-SD** | *(kaart nog niet besteld!)* | Voor registraties (CSV) en lange opnames (WAV). Bij 44,1 kHz mono is dat ±320 MB per uur; een kaart van 8 GB ≈ 25 uur. |
| **Audio** | ES8311 = **mono**, 8–96 kHz, 1 microfoon + 1 luidspreker | Mono opnemen en afspelen. Het luidsprekertje geeft grofweg 300 Hz–15 kHz weer, dus lage tonen van de toongenerator hoor je nauwelijks (de analyser meet ze wel). Een koptelefoonaansluiting heeft het bord niet. |
| **Streaming** | wifi; de mediaspeler in ESPHome speelt URL's af | MP3 met een gewone bitrate werkt goed met PSRAM. AAC en hoge bitrates zijn een bekend risico (herstarts). Bluetooth-audio kan niet: de ESP32-S3 heeft alleen BLE. |

**Conclusie:** alles wat je noemt past op het bord, mits er één zware functie tegelijk draait en er een micro-SD-kaart in zit. Uitbreiden kan later nog, bijvoorbeeld met de camera-aansluiting.

## Techniek

- **Basis: ESPHome + LVGL.** Daarmee krijg je HA (menu 1), de spraakassistent, OTA-updates en de mediaspeler/streaming (3.4) zonder extra werk.
- **Eigen ESPHome-componenten (C++)** voor wat ESPHome niet standaard heeft: de registratie en grafieken (2.3/2.4), de recorder met geheugenblokken (3.1), de toongenerator (3.2) en de FFT-analyser (3.3, met de esp-dsp-bibliotheek van Espressif). Dat zijn nette, herbruikbare modules, geen losse stukjes code in de YAML.
- **Microfoon delen:** wekwoord-herkenning, recorder, analyser en het geluidsniveau gebruiken dezelfde microfoon. In de media-apps wordt de wekwoord-herkenning daarom even gepauzeerd.

## Open punten

- [ ] 1.1/1.2/1.3: de precieze lijst met HA-entiteiten.
- [ ] Pincode voor het uitschakelen van het alarm: ja of nee?
- [ ] 2.x: de precieze uitwerking (volgt).
- [ ] 3.4: welke 6 zenders?
- [ ] Moet een registratie of opname zonder wifi achteraf naar HA worden geüpload?
- [ ] **micro-SD-kaart** aanschaffen (8–32 GB, FAT32).
- [ ] Op het echte bord testen: full duplex (gelijk afspelen en opnemen), stroomprofielen, MP3-streaming.
