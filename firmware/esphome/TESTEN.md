# M.A.R.S. 14 – eerste test van het bord (ESPHome)

*18-11-2026. Programma: [`mars14-test.yaml`](mars14-test.yaml).*

Dit testprogramma controleert het bord zonder wifi en zonder sensoren. Alles gaat via de USB-C-kabel.

| Wat | Hoe je ziet dat het werkt |
|---|---|
| Scherm en achtergrondverlichting | LCARS-kader in oranje, lila en blauw met "M.A.R.S. 14 TEST" |
| Kleuren | de drie blokjes zijn **rood, groen en blauw**, in die volgorde |
| I²C-bus | lijstje met gevonden chips op het scherm (en elke 30 s in het log) |
| Touch | een blauw rondje waar je drukt, met de x/y en een teller |

**Verwachte I²C-adressen op het kale bord:**

| Adres | Chip |
|---|---|
| 0x18 | ES8311 (audio) |
| 0x20 | TCA9554 (IO-expander) |
| 0x34 | AXP2101 (voeding) |
| 0x38 | FT6336 (touch) |
| 0x51 | PCF85063 (klok) |
| 0x6B | QMI8658 (beweging) |

Mist er één, of staat er een onbekend adres, meld het dan.

**Resultaat 18-11-2026 (Rev2.0):**
- Gecompileerd met ESPHome 2026.10.2 en geflasht via COM4.
- Alle 6 chips antwoorden, en de touch geeft coördinaten.
- RAM 17,6 %, flash 3,9 %.
- Eerste keer waren de kleuren negatief (zwart werd lichtgrijs, rood werd turquoise). Opgelost met `invert_colors: true`; de kleurvolgorde BGR klopt.
- Touch gekalibreerd met 4 hoektikken (vinger): de oriëntatie klopt (`swap_xy` + `mirror_y` bij `rotation: 90`). Afwijking horizontaal ± 10 px, verticaal ± 15–20 px (2–3 mm) naar de rand. Dat is normaal voor een vinger; kalibreren is niet nodig.
- Een metalen aanwijzer geeft onbetrouwbare posities: gebruik een vinger of een touchpen met rubberen dop.

Let op: het flashen wist de fabriekstest van Waveshare (kleuren doorlopen). Die staat op hun GitHub, als je hem ooit terug wilt.

## Voorbereiden

- Leg het bord op iets dat niet geleidt, met het glas op iets zachts.
- Sluit nog geen accu en geen sensoren aan.
- Gebruik een USB-C-kabel die ook **data** doet.

## Eenmalig: ESPHome op de laptop

ESPHome vertaalt de YAML naar een programma voor de ESP32 en zet het erop.

1. Installeer Python 3.12: `winget install Python.Python.3.12`
2. Installeer ESPHome: `pip install esphome`

Op deze laptop staat ESPHome in een eigen omgeving: `%LOCALAPPDATA%\esphome-venv`. Start het daar met `%LOCALAPPDATA%\esphome-venv\Scripts\esphome.exe` in plaats van `esphome`.

De eerste keer compileren duurt 10–20 minuten. ESPHome downloadt dan de ESP32-gereedschappen, ± 1–2 GB. Daarna gaat het veel sneller.

## Flashen en kijken

1. Ga naar deze map: `cd D:\claude\code\esp32-padd\firmware\esphome`
2. Start: `esphome run mars14-test.yaml`
3. Kies de COM-poort van het bord.
   - Zie je hem niet: houd **BOOT** ingedrukt, druk kort op **RESET** en laat BOOT los.
   - Probeer daarna opnieuw.
4. Na het flashen start het bord opnieuw op en zie je het log.
   - Stoppen met kijken: `Ctrl+C`
   - Later alleen het log bekijken: `esphome logs mars14-test.yaml`

## Als iets niet klopt

| Wat je ziet | Oplossing in `mars14-test.yaml` |
|---|---|
| Scherm blijft zwart, maar de verlichting brandt | Het scherm krijgt geen reset. Meld het; dan kijken we naar de TCA9554. |
| Kleuren negatief (zwart is wit) | `invert_colors: true` aanzetten (haal het `#` weg) |
| Rood en blauw zijn omgewisseld | `color_order: RGB` in plaats van `BGR` |
| Rondje verschijnt gespiegeld of op de verkeerde plek | `mirror_x`, `mirror_y` of `swap_xy` bij `touchscreen` aanpassen |
| Beeld staat op z'n kop | `rotation: 270` in plaats van `90` |

In de behuizing ligt het bord straks 180° gedraaid. Dan gaat `rotation` naar 270 en de touch mee.
