# M.A.R.S. 14

**M**ultiple **A**tmospheric & **R**adiometric **S**ensors · **14 zintuigen**

*Een LCARS-geïnspireerde handheld voor Home Assistant: een tricorder met touchscreen, warmtebeeldcamera, laserafstandsmeter, klimaat- en lichtsensoren, kompas, microfoon en luidspreker.*

🇬🇧 [English version](README.md) · 🖖 **[Probeer de interactieve webdemo](https://ron-at-gh.github.io/mars14-tricorder/demo/)** – alle schermen en knoppen, met nagebootste sensoren

![M.A.R.S. 14 in zijn koffer](docs/images/foto/koffer.jpg)

> **Status: v1.0 – gebouwd en werkend (november 2026).** Alle 14 zintuigen werken, de geprinte behuizing (v1.1) is in elkaar gezet en de firmware bevat alle schermen hieronder. Zie ook [bekende beperkingen](#bekende-beperkingen).

| | |
|---|---|
| ![Hoofdmenu met accu-indicator](docs/images/foto/hoofdmenu.jpg) | ![Warmtebeeld](docs/images/foto/warmtebeeld.jpg) |
| ![CO₂-meter](docs/images/foto/co2-meter.jpg) | ![Accu-indicator](docs/images/foto/accu-indicator.jpg) |

## Wat het kan

| Menu | Schermen |
|---|---|
| **1 · HUISSYSTEMEN** | 1.1 lampen schakelen, alarm inschakelen, tv aan/uit · 1.2 temperaturen, vermogens, verwarming · 1.3 updates, back-ups, servers · 1.4 afstandsbediening voor tv en tv-ontvanger |
| **2 · SENSORSCAN** | 2.1 grootheden kiezen · 2.3 langdurig registreren naar CSV op de micro-SD · 2.4 grafiek · 2.5 actuele waarden |
| **3 · MEDIA** | 3.1 recorder (WAV) · 3.2 toongenerator · 3.3 spectrumanalyser met gehoormaskers · 3.4 internetradio |
| **4 · MEETINSTRUMENTEN** | 4.1 waterpas · 4.2 hoekmeter · 4.3 laserafstand (oppervlak, inhoud, Pythagoras; vanaf voor- of achterkant) · 4.4 warmtebeeld · 4.5 condensatie · 4.6 geluidsmeter · 4.7 stemapparaat · 4.8 trilling · 4.9 hoogte · 4.10 stopwatch · 4.11 liniaal · 4.12 kompas met kantelcompensatie · 4.13 licht & spectrum · 4.14 CO₂-meter · 4.15 wifi-analyser |
| **Zijknoppen** | instellingen (helderheid, slaaptijd, volume, wifi ook open netwerken), slaap, **BEWAKING** (bewaak een grootheid: sirene, LEDje en een melding naar Home Assistant bij een grens), uitzetten, accu met laadstatus |

Alle meetwaarden staan ook in Home Assistant, en opnames, registraties en warmtebeelden haal je via wifi op op `http://<apparaat>/sd`.

Handleiding met elke knop: [`docs/ui/menuboom.md`](docs/ui/menuboom.md) · [menuboom (PDF)](docs/ui/menuboom.pdf).

## De 14 zintuigen

| # | Zintuig | Sensor | | # | Zintuig | Sensor |
|---|---|---|---|---|---|---|
| 1 | Temperatuur | SHT45 | | 8 | Lichtsterkte | AS7341 |
| 2 | Luchtvochtigheid | SHT45 | | 9 | Lichtkleur (spectrum) | AS7341 |
| 3 | CO₂ | SCD40 | | 10 | Flikker | AS7341 |
| 4 | Luchtdruk | DPS310 | | 11 | Versnelling / zwaartekracht | QMI8658 *(op het bord)* |
| 5 | Warmtestraling | MLX90640 | | 12 | Draaiing | QMI8658 *(op het bord)* |
| 6 | Afstand | VL53L1X | | 13 | Geluid | microfoon *(op het bord)* |
| 7 | Magnetisch veld | QMC5883P | | 14 | Aanraking | touchscreen *(op het bord)* |

## Bouwen

- **Onderdelen, I²C-adressen en firmware-stappen:** zie de [Engelse README](README.md#hardware).
- **Bedrading:** [`docs/hardware/bedrading.md`](docs/hardware/bedrading.md).
- **Behuizing (148 × 70 × 28 mm):** [`hardware/stl/`](hardware/stl/) met printinstellingen en montage in [`PRINTEN.md`](hardware/stl/PRINTEN.md); bron [`enclosure.scad`](hardware/enclosure/enclosure.scad).
- **Firmware:** pas [`tools/gen_demo.py`](tools/gen_demo.py) aan (niet de YAML), kopieer `tools/ha_entiteiten_voorbeeld.py` naar `tools/ha_entiteiten.py` met je eigen Home Assistant-entiteiten en `secrets.yaml.example` naar `secrets.yaml`, draai de generator en daarna `esphome run`.

## Bouwfoto's

| | |
|---|---|
| ![Binnenkant: bord en sensorkamer](docs/images/foto/binnenkant.jpg) | ![Bedrading in de sensorkamer](docs/images/foto/bedrading-sensorkamer.jpg) |
| **Binnenkant, deksel eraf.** Links het Waveshare-bord op zijn messing busjes; rechts achter de tussenwand de sensorkamer met AS7341, kompas, DPS310, SHT45, warmtebeeldcamera en laser. | **Bedrading van de sensorkamer.** Elke sensor eigen draadjes naar een verdeelpunt onder krimpkous (bus A); de SCD40 zit op bus B. |
| ![4.3 laserafstand](docs/images/foto/scherm-laser.jpg) | ![4.12 kompas](docs/images/foto/scherm-kompas.jpg) |
| **4.3 Laserafstand** – zijaanzicht op schaal, hier gemeten vanaf de achterkant (gele pil). | **4.12 Kompas** – gekalibreerd over zes kanten, met kantelcompensatie. |
| ![4.13 licht en spectrum](docs/images/foto/scherm-spectrum.jpg) | ![Bewaking](docs/images/foto/scherm-bewaking.jpg) |
| **4.13 Licht & spectrum** – acht kleurkanalen als regenboogcurve, ≈ lux en ≈ kelvin. | **BEWAKING** – hier geluid met een grens van 60 dB: sirene, LEDje en een melding naar HA. |

## Bekende beperkingen

- Lux en kleurtemperatuur zijn nog niet geijkt (de diffuser komt nog).
- De temperatuurcorrectie voor de eigen warmte (≈ 3,3 °C) is een vaste schatting.
- In de behuizing is het horizontale magneetveld zwak: het kompas kan bij metaal wat onrustig zijn.
- Internetradio via een open (telefoon)hotspot werkt nog niet betrouwbaar.
- De accuduur is een schatting (≈ 8 uur); een echte meting volgt.
- Nog geen spraakassistent.

## Licentie en disclaimer

Hardware, afbeeldingen en foto's: [CC BY-SA 4.0](hardware/LICENSE). Code: [MIT](LICENSE). Dit is een niet-commercieel fanproject, **niet verbonden aan** CBS Studios of Paramount. *Star Trek* en *LCARS* zijn merken van hun eigenaren; er zitten geen officiële afbeeldingen, logo's, lettertypen of geluiden in.

*Ontworpen en gebouwd met hulp van Claude (Anthropic).*
