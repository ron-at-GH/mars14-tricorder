# Gastmodus testen (stap 1: programma B)

M.A.R.S. 14 kan een ander programma van de micro-SD starten en daarna weer terugkomen.
Het flashgeheugen heeft twee programmavakken (`app0` en `app1`, elk 7,75 MB). M.A.R.S. draait
uit het ene vak (thuis), het andere vak is het gastvak.

## 1. Programma B op de kaart zetten

Bouwen (PowerShell, in `firmware\gast`):

```powershell
$env:ESPHOME_ESP_IDF_PREFIX='D:\esphome\idf'; $env:PYTHONIOENCODING='utf-8'; & "$env:LOCALAPPDATA\esphome-venv\Scripts\python.exe" -m esphome compile programma-b.yaml
```

Het bestand is `.esphome\build\mars-gast-b\build\firmware.ota.bin`.
Zet het op de kaart als **`/APPS/PROGB.BIN`**:

- via wifi: open `http://192.168.2.37/sd`, onderaan bij PROGRAMMA'S · GASTMODUS het bestand kiezen,
  naam `PROGB`, UPLOADEN; of
- met de kaart in de pc: map `APPS` maken (als die er nog niet is) en het bestand erin zetten.

Namen: hoogstens 8 tekens + `.BIN` (de kaart kent geen lange namen). Altijd de **.ota.bin**,
niet `firmware.factory.bin` (die wordt geweigerd).

## 2. Starten

1. HOOFDMENU → INSTELLINGEN → **SOFTWARE**.
2. Bovenaan: uit welk vak M.A.R.S. draait en wat er in het gastvak staat.
3. Tik **PROGB.BIN** aan (oranje rand) en dan **START**.
4. De eerste keer schrijft M.A.R.S. het programma in het gastvak (groene balk, ongeveer 10–20 s,
   niet uitzetten). Daarna herstart hij en verschijnt **PROGRAMMA B** in lila.

## 3. Terug

- **TERUG NAAR M.A.R.S.** → M.A.R.S. start weer (niets wordt opnieuw geflasht) en komt terug op het
  SOFTWARE-scherm met "TERUG VAN PROGB.BIN · WELKOM TERUG IN M.A.R.S.". Instellingen (helderheid,
  volume, kompaskalibratie, …) zijn ongewijzigd.
- Tweede keer START: PROGB.BIN staat nu groen met "IN GASTVAK" → start direct, zonder schrijven.

## 4. Vangnet testen

- In programma B **uit- en weer aanzetten** (PWR ± 6 s, dan kort) → M.A.R.S. start, met de melding
  "PROGB.BIN STOPTE ZONDER TERUG-KNOP". Dat is de rollback van de bootloader: een gastprogramma
  bevestigt zichzelf nooit, dus elke herstart in de gast valt terug op M.A.R.S.
- Lukt het ooit helemaal niet meer: USB-kabel + COM4 flashen werkt altijd.

## Goed om te weten

- Een gewone OTA-update van M.A.R.S. komt ook in het vrije vak terecht; daarna draait M.A.R.S. uit
  dat vak en is het andere vak het gastvak. Programma B wordt dan de volgende keer gewoon opnieuw
  geschreven.
- Gastprogramma's delen de instellingenopslag (NVS) met M.A.R.S.; bouw ze met dezelfde ESPHome-versie.

---

# Stap 2: SPELLETJESBOX (`spelbox.yaml` → `/APPS/SPEL.BIN`)

Vier eigen spelletjes in lila/blauwe LCARS-stijl, met keuzemenu:

| Spel | Bediening | Doel | Score |
|---|---|---|---|
| **SONDE** | kantelen | rol de sonde naar de oplichtende meetpunten, ontwijk de rode storingen (botsing = −5 s) | meetpunten in 60 s |
| **STROOMKANAAL** | kantelen (links/rechts) | blijf in het kronkelende kanaal, dat smaller en sneller wordt | afstand in m |
| **REACTORBALANS** | kantelen (links/rechts) | houd de drijvende naald in het groene veld; in het rode veld loopt de LAST op, vol = NOODSTOP | seconden in het groen |
| **SIGNAALJACHT** | aanraken | tik de rode signalen weg voordat ze de kern raken (3 schilden) | weggetikte signalen |

- **START**: aftellen 3-2-1. Bij de kantelspellen telt de houding tijdens het aftellen als "recht": houd
  M.A.R.S. zoals je wilt spelen. Tijdens het spel heet de knop **STOP** (terug naar het beginscherm).
- **GELUID AAN / STIL** (menu en spel): piepjes aan of uit; wordt onthouden.
- **MENU**: ander spel kiezen. Records staan in het menu en worden onthouden (eigen NVS-namespace
  `mars_spel`, los van de M.A.R.S.-instellingen).
- **TERUG NAAR M.A.R.S.** (menu): zoals bij programma B.

Bouwen en uploaden (PowerShell, in `firmware\gast`):

```powershell
$env:ESPHOME_ESP_IDF_PREFIX='D:\esphome\idf'; $env:PYTHONIOENCODING='utf-8'; & "$env:LOCALAPPDATA\esphome-venv\Scripts\python.exe" -m esphome compile spelbox.yaml
```

```powershell
curl.exe -H "Content-Type: application/octet-stream" --data-binary "@.esphome\build\mars-spel\build\firmware.ota.bin" "http://192.168.2.37/sd/app?f=SPEL.BIN"
```
