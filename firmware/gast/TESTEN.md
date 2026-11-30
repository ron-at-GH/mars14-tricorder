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

# Stap 2: vier gastprogramma's

Spelletjesbox, wachtpost, wachter en lab: zie **[MODI.md](MODI.md)** (wat ze doen, bediening, bouwen
met `bouw.ps1`). Sinds 30-11 avond zitten ze samen in één programma MODI.BIN (HOOFDMENU › rij 5 · M.A.R.S. 14).
