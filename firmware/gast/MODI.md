# M.A.R.S. 14 – MODI

M.A.R.S. kan een ander programma van de micro-SD starten (gastmodus) en daarna weer terugkomen. Alle extra's
zitten samen in **één** programma: **M.A.R.S. MODI** (`MODI.BIN`). Daardoor wissel je direct tussen de vier
modi, zonder wachttijd. De wekker en de timer van WACHTPOST blijven doorlopen terwijl je speelt.

- In M.A.R.S.: **HOOFDMENU › rij 5 · M.A.R.S. 14**: één tik start MODI direct (andere programma's: INSTELLINGEN › SOFTWARE, tegel aantikken). De
  eerste keer, en na een nieuwe versie, schrijft M.A.R.S. het programma eerst weg (10–20 s).
- In MODI: de startpagina toont **MODUS 1 SPELLETJESBOX · MODUS 2 WACHTPOST · MODUS 3 WACHTER · MODUS 4 LAB**.
  Linksboven op elk scherm staat de **MODI**-hoek: tik erop en je bent terug bij de keuze. (Een ingeschakelde
  WACHTER kun je alleen met de pincode verlaten.)
- **TERUG NAAR M.A.R.S.** op de MODI-pagina (of in de menu's van de modi). Uit/aan of een reset brengt je
  ook altijd terug.
- **GELUID AAN/STIL** geldt voor alle modi. Wekker, timer en de sirene van de WACHTER klinken altijd.
- De warmtecamera en de laser staan stil zolang de actieve modus ze niet gebruikt. Dat houdt de spellen vlot.

Een eigen programma krijgt in M.A.R.S. een tegel met de bestandsnaam. Wil je een mooie titel, zet dan een
`NAAM.TXT` naast de `.BIN`, met regel 1 de titel, regel 2 een korte uitleg en regel 3 een kleur (bijvoorbeeld
`CC99CC`).

Instellingen staan per modus in een **eigen** NVS-namespace (`mars_spel`, `mars_wacht`, `mars_wachter`,
`mars_lab`, gedeeld geluid `mars_modi`), dus nooit in die van M.A.R.S.

De losse `SPEL.BIN`, `WACHT.BIN`, `WACHTER.BIN`, `LAB.BIN` en `PROGB.BIN` zijn op 30-11 van de kaart gewist.

## MODUS 1 · SPELLETJESBOX

**Menu 1 · KANTELEN + AANRAKEN** (de houding tijdens 3-2-1 telt als "recht"; de kantelgevoeligheid loopt op
naarmate je verder komt)

- **SONDE**: rol naar de meetpunten en ontwijk de storingen (−5 s). Je hebt 60 s.
- **STROOMKANAAL**: blijf in het kanaal. Het wordt smaller en sneller.
- **REACTORBALANS**: houd de naald in het groen. Rood laat de LAST oplopen tot een NOODSTOP.
- **SIGNAALJACHT**: tik de signalen weg voor ze de kern raken (3 schilden).

**Menu 2 · SCHUDDEN + ZINTUIGEN** (via MEER SPELLEN)

- **DOBBELBAK**: schud of tik WERP. Er rollen 1–6 stenen (kies het aantal onderaan). Tik een steen aan om
  hem vast te houden. Allemaal gelijk of een straat geeft een fanfare.
- **ORAKEL**: stel hardop een ja/nee-vraag en schud (of tik VRAAG).
- **ZWEEFSONDE**: blaas in de microfoon (linksonder) om de sonde in het bewegende lila venster te houden.
  Eerst 3 tellen stil, dan meet ik de achtergrond. Tijdens dit spel zijn er geen piepjes (microfoon en
  luidspreker delen de bus).
- **DUEL**: twee spelers, elk een kant van het scherm. Tik pas als het scherm oplicht. Wie eerst 5 heeft,
  wint. Het record is de snelste reactie in ms.
- **WARMTEJACHT**: de verstopper richt op iets warms en tikt VASTLEGGEN. De zoeker ziet alleen de meter en
  hoort de piepjes. Het record is de snelste vondst.
- **TOONTREFFER**: M.A.R.S. speelt een toon en jij zingt hem na (een octaaf hoger of lager mag). Er zijn
  5 rondes, met punten voor de tijd binnen ±30 cent. De toonherkenning werkt met YIN (sinds 30-11 avond).
  START begint, HERHAAL laat de toon opnieuw horen.

## MODUS 2 · WACHTPOST

- **KLOK**: grote LCARS-klok met secondebalk, datum en maanfase. Verder binnen (SHT45, gecorrigeerd),
  CO₂ met kleur (vanaf 1200 ppm elke 30 min een herinnering), luchtdruk + eigen verwachting uit de
  3-uurstrend, en zon op/onder voor Geleen.
- **TIMER (kubustimer)**: met KUBUS AAN geldt linkerzijkant omlaag = 5 min, rechterzijkant = 10 min,
  op zijn kop = 25 min, weer rechtop = pauze. Of je gebruikt +1/−1 MIN en START.
- **WEKKER**: tik boven of onder de cijfers om de tijd te zetten. Kies ELKE DAG of MA-VR. Bij afgaan:
  STOP, of schudden = 5 min sluimeren. De wekker klinkt ook als de piepjes op stil staan.
- **WEER**: grafieken van luchtdruk en CO₂ over 6, 12 of 24 uur. Elke 5 minuten komt er een meting bij in
  `/MARS14/WACHT.CSV` op de kaart, zodat de geschiedenis een uitstapje naar M.A.R.S. overleeft.
- **INSTELLINGEN**: helderheid, nachtstand (23–7 uur gedimd rood, scherm omlaag = scherm uit), uurslag,
  piepjes, TERUG NAAR M.A.R.S.

De tijd komt uit de RTC, die M.A.R.S. via Home Assistant gelijkzet.

## MODUS 3 · WACHTER

Kies wat bewaakt wordt:
- **LASERSTRAAL**: UIT / ALARM / TELLER. Leg M.A.R.S. zo neer dat de laser over een doorgang wijst.
  TELLER telt passanten.
- **BEWEGING**: iemand verplaatst M.A.R.S. (op je tas of laptop).
- **WARMTE**: een warm lichaam komt in beeld van de warmtecamera.

Kies daarnaast het **GELUID** (STIL / PIEP / SIRENE) en tik **INSCHAKELEN**. Je hebt dan 10 s om weg te
lopen, daarna leert hij 3 s de rustsituatie. Het scherm wordt bijna donker. Elke gebeurtenis komt met tijd
in de lijst (LOGBOEK) en in `/MARS14/WACHTER.CSV`. **ONTGRENDELEN** gaat met de pincode: standaard
**1414**, te wijzigen via PIN WIJZIGEN.

## MODUS 4 · LAB

- **DRAAIMETER**: draaisnelheid in °/s en RPM, het maximum en het aantal omwentelingen (bureaustoel,
  draaitafel). NUL = opnieuw.
- **SLINGER**: hang M.A.R.S. aan een koord en stel de lengte in (ophangpunt tot midden). Je krijgt de
  slingertijd T en g = 4π²·L/T².
- **KLAPMETER**: niveau in dB (ongekalibreerd, dezelfde schaal als 4.6), piek, klappenteller en record.
- **WARMTEPORTRET**: het warmtebeeld in 5 paletten (IJZER, REGENBOOG, LCARS, NACHTZICHT, GRIJS).
  Tik = bevriezen, BEWAAR = `/MARS14/KUNSTnnn.BMP`.

## Bouwen en op de kaart zetten

De modi zijn losse bestanden (`spelbox.yaml`/`spel.h`, `wachtpost.yaml`/`wacht.h`, `wachter.yaml`/`wachter.h`,
`lab.yaml`/`lab.h`). Pas die aan, niet `modi.yaml`. `maak_modi.py` voegt ze samen tot `modi.yaml`, met
`modi.h` als regelaar (wisselen, helderheid, sensoren pauzeren). In PowerShell, in `firmware\gast`:

```powershell
& "$env:LOCALAPPDATA\esphome-venv\Scripts\python.exe" maak_modi.py
```

```powershell
.\bouw.ps1 modi.yaml MODI.BIN
```

Een losse modus testen kan ook, bijvoorbeeld `.\bouw.ps1 spelbox.yaml SPEL.BIN`.

Gedeelde onderdelen:
- `basis.yaml`: scherm, touch, IMU met gyroscoop, speaker + microfoon, mars_gast.
- `gast.h`: tekenen, geluid, microfoon, houding en schudden, NVS, BMP.
- Component `mars_sd`: de micro-SD in een gast.

Altijd ESPHome 2026.10.2 gebruiken, dezelfde versie als M.A.R.S.
