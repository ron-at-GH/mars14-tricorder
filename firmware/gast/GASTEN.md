# M.A.R.S. 14 – gastprogramma's

M.A.R.S. kan een ander programma van de micro-SD starten (gastmodus) en daarna weer terugkomen. Je kiest
een gast via **HOOFDMENU › GASTEN** of **INSTELLINGEN › GASTEN**. Daar staan gekleurde tegels. Tik een tegel
aan en dan **START**. Is de gast nog niet in het gastvak, dan schrijft M.A.R.S. hem eerst weg (balk,
10–20 s). **TERUG NAAR M.A.R.S.** in de gast, uit/aan of een reset brengt je altijd terug.

| Gast | Bestand | Wat |
|---|---|---|
| **GAST 1 · SPELLETJESBOX** | `SPEL.BIN` | 9 eigen spellen (zie onder) |
| **GAST 2 · WACHTPOST** | `WACHT.BIN` | bureau-/nachtkastklok: klok, kubustimer, wekker, weer & lucht |
| **GAST 3 · WACHTER** | `WACHTER.BIN` | bewaking: laserstraal (alarm of teller), beweging, warmte |
| **GAST 4 · LAB** | `LAB.BIN` | proefjes: draaimeter, slinger, toontreffer, klapmeter, warmteportret |
| (test) | `PROGB.BIN` | programma B uit stap 1 |

Een eigen programma krijgt een tegel met de bestandsnaam. Wil je een mooie titel, zet dan een `NAAM.TXT`
naast de `.BIN` (zelfde naam), met regel 1 de titel, regel 2 een korte uitleg en regel 3 een kleur
(bijvoorbeeld `CC99CC`).

Alle gasten bewaren hun instellingen in een **eigen** NVS-namespace (`mars_spel`, `mars_wacht`,
`mars_wachter`, `mars_lab`), dus nooit in die van M.A.R.S.

## GAST 1 · SPELLETJESBOX

**Menu 1 · KANTELEN + AANRAKEN** (de houding tijdens 3-2-1 telt als "recht"; de kantelgevoeligheid loopt op
naarmate je verder komt)

- **SONDE**: rol naar de meetpunten en ontwijk de storingen (−5 s). Je hebt 60 s.
- **STROOMKANAAL**: blijf in het kanaal. Het wordt smaller en sneller.
- **REACTORBALANS**: houd de naald in het groen. Rood laat de LAST oplopen tot een NOODSTOP.
- **SIGNAALJACHT**: tik de signalen weg voor ze de kern raken (3 schilden).

**Menu 2 · SCHUDDEN + ZINTUIGEN** (via MEER SPELLEN)

- **DOBBELBAK**: schud of tik WERP. Er rollen 1–5 stenen (kies het aantal onderaan). Tik een steen aan om
  hem vast te houden. Allemaal gelijk of een straat geeft een fanfare.
- **ORAKEL**: stel hardop een ja/nee-vraag en schud (of tik VRAAG).
- **ZWEEFSONDE**: blaas in de microfoon (linksonder) om de sonde in het bewegende lila venster te houden.
  Eerst 3 tellen stil, dan meet ik de achtergrond. Tijdens dit spel zijn er geen piepjes (microfoon en
  luidspreker delen de bus).
- **DUEL**: twee spelers, elk een kant van het scherm. Tik pas als het scherm oplicht. Wie eerst 5 heeft,
  wint. Het record is de snelste reactie in ms.
- **WARMTEJACHT**: de verstopper richt op iets warms en tikt VASTLEGGEN. De zoeker ziet alleen de meter en
  hoort de piepjes. Het record is de snelste vondst.

GELUID AAN/STIL wordt onthouden.

## GAST 2 · WACHTPOST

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

## GAST 3 · WACHTER

Kies wat bewaakt wordt:
- **LASERSTRAAL**: UIT / ALARM / TELLER. Leg M.A.R.S. zo neer dat de laser over een doorgang wijst.
  TELLER telt passanten.
- **BEWEGING**: iemand verplaatst M.A.R.S. (op je tas of laptop).
- **WARMTE**: een warm lichaam komt in beeld van de warmtecamera.

Kies daarnaast het **GELUID** (STIL / PIEP / SIRENE) en tik **INSCHAKELEN**. Je hebt dan 10 s om weg te
lopen, daarna leert hij 3 s de rustsituatie. Het scherm wordt bijna donker. Elke gebeurtenis komt met tijd
in de lijst (LOGBOEK) en in `/MARS14/WACHTER.CSV`. **ONTGRENDELEN** gaat met de pincode: standaard
**1414**, te wijzigen via PIN WIJZIGEN.

## GAST 4 · LAB

- **DRAAIMETER**: draaisnelheid in °/s en RPM, het maximum en het aantal omwentelingen (bureaustoel,
  draaitafel). NUL = opnieuw.
- **SLINGER**: hang M.A.R.S. aan een koord en stel de lengte in (ophangpunt tot midden). Je krijgt de
  slingertijd T en g = 4π²·L/T².
- **TOONTREFFER**: M.A.R.S. speelt een toon en jij zingt hem na (een octaaf hoger of lager mag). Er zijn
  5 rondes, met punten voor de tijd binnen ±30 cent.
- **KLAPMETER**: niveau in dB (ongekalibreerd, dezelfde schaal als 4.6), piek, klappenteller en record.
- **WARMTEPORTRET**: het warmtebeeld in 5 paletten (IJZER, REGENBOOG, LCARS, NACHTZICHT, GRIJS).
  Tik = bevriezen, BEWAAR = `/MARS14/KUNSTnnn.BMP`.

## Bouwen en op de kaart zetten

In PowerShell, in `firmware\gast` (compileren en uploaden naar 192.168.2.37 in één keer):

```powershell
.\bouw.ps1 spelbox.yaml SPEL.BIN
```

```powershell
.\bouw.ps1 wachtpost.yaml WACHT.BIN
```

```powershell
.\bouw.ps1 wachter.yaml WACHTER.BIN
```

```powershell
.\bouw.ps1 lab.yaml LAB.BIN
```

Gedeelde onderdelen:
- `basis.yaml`: scherm, touch, IMU met gyroscoop, speaker + microfoon, mars_gast.
- `gast.h`: tekenen, geluid, microfoon, houding en schudden, NVS, BMP.
- Component `mars_sd`: de micro-SD in een gast.

Altijd ESPHome 2026.10.2 gebruiken, dezelfde versie als M.A.R.S.
