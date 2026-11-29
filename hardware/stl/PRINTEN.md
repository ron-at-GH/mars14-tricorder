# M.A.R.S. 14 – behuizing printen

*Versie 1.1, 26-11-2026 (v1.0 + verbeteringen na de eerste proefprint). Bron: [`../enclosure/enclosure.scad`](../enclosure/enclosure.scad). Renders: [`../../docs/images/v10/`](../../docs/images/v10/).*

Alle onderdelen zijn binnen en nagemeten. De behuizing is een **kuip** (voorkant, alles zit erin) met een **deksel** (achterkant). Er loopt geen draad over de deling.

- **Maat:** 148 × 70 × 28 mm.
- **Ten opzichte van v0.9b** is hij 6 mm langer. Zo hebben de staande sensorprintjes in de sensorkamer ruimte voor hun STEMMA QT-stekker.

Alle maten zijn gemeten, ook het SCD40-printje: **13,4 × 21,8 mm** (24-11).

## Wat er in v1.1 veranderd is (proefprint 26-11)

| Probleem in v1.0 | Oplossing in v1.1 |
|---|---|
| PWR-stiftje en bord zaten elkaar in de weg: het stiftje kon er niet in als het bord erin zat, en andersom | Het stiftje gaat er nu **van buitenaf** in, **ná** het bord. De kop valt in een verzonken gaatje (Ø 6), en een gespleten **weerhaakje** klikt achter de wand. Het stiftje wordt **liggend** geprint, zodat de veertjes langs de lagen buigen en niet afbreken. |
| Het laserprintje ging de gleuf niet in, omdat de laserchip dikker is | De gleuven staan **2 mm van de eindwand af**, zodat de chip ruimte heeft. Het venster is groter (10 × 7 mm). |
| Het dunne staafje van de IR-camerageleider brak af | De geleiders zijn **veel dikker**: lippen van 2,4 mm, 3 mm buiten de print. |
| Het LEDje van de AS7341 zat tegen de voorplaat | Een eigen **gaatje Ø 3,2** op 7,5 mm van de lichtsensor, naar de bordkant. De diffuser-verdieping is nu 10,4 mm, met een wandje tussen LED en sensor. De diffuser wordt dus ± 10 × 10 mm. |
| De STEMMA-stekker van de SHT45 en DPS310 liep tegen de gleufrand | De stekkers gaan eraf (draadjes rechtstreeks gesoldeerd); zonder stekker passen ze goed. De gleuven hebben daarom geen venster meer. |
| Kompasprintje (GY-271) zakte niet ver genoeg, de lipjes vielen over de componentjes, en de AS7341 kwam op de kompasgeleiders te liggen | Het kompas zit **0,5 mm dieper**, de lipjes zijn **dunner** (0,8 mm), en de geleiders stoppen **1,5 mm boven het printje** (met een 45°-onderkant, dus zonder support). Daardoor hangt de AS7341 vrij. |
| De kabellipjes op het deksel (dunne vinnetjes van 1,2 mm) braken af | De lipjes zijn **2 mm dik** met een **schuine steunvoet** van 4 mm (nog steeds zonder support). |
| De accu zat los in zijn kuiltje (rand 3 mm) | De rand om het accukuiltje is **7 mm hoog**. Zet de accu daarnaast vast met dubbelzijdig foamtape. |

> Het **v1.0-deksel** past ook op de v1.1-kuip. Het drukblokje onder de laser raakt het laserprintje dan niet meer, maar dat is niet erg: de gleuf houdt het printje vast. Wel zijn de kabellipjes van het v1.0-deksel zwak; het v1.1-deksel heeft stevige.

## Bestanden

| Bestand | Deel | Ligging op het bed |
|---|---|---|
| `MARS14_kuip_v1.1.stl` | kuip: voorplaat, wanden, sensorkamer, alle houders | **voorkant op het bed** (al zo gedraaid) |
| `MARS14_deksel_v1.1.stl` | deksel: bordpaaltjes, accu- en speakerkuiltje, drukblokjes, microfoonschoorsteen, ventilatie | **buitenkant op het bed** |
| `MARS14_PWR-stiftje_v1.1.stl` | los drukstiftje voor de PWR-knop (gaat er van buitenaf in) | **liggend**, al zo gedraaid; print er 3–4 tegelijk |

Alle drie zijn gecontroleerd als één heel, gesloten lichaam ("Simple: yes"): klaar voor de slicer.

## Wat waar zit

- **Bord:** het glas ligt tegen de voorplaat, op een **foamring van 0,8 mm**. Die vangt printtolerantie op en zet geen spanning op het glas. Het bord wordt door het deksel heen vastgeschroefd in zijn messing busjes, met 4 × M2 × 12.
- **Sensorkamer** (rechts, achter de tussenwand):

  | Sensor | Plek en houder |
  |---|---|
  | VL53L1X (laser) | staand tegen de eindwand, in schuifgleuven; venster in de eindwand |
  | MLX90640 (warmtebeeld) | staand, met de lens door een gat in de eindwand (Ø 9,9) |
  | AS7341 (licht) | hangt aan 4 schroefpaaltjes (M2 × 6) onder het lichtvenster |
  | DPS310 (luchtdruk) | staand tegen de onderwand (−y), in gleuven |
  | SHT45 (temperatuur, vocht) | staand tegen de bovenwand (+y), in gleuven |
  | QMC5883P (kompas) | staand op de tussenwand, in gleuven |
  | SCD40 (CO₂) | **in een kokertje** onder drie ventilatiesleuven; het kapje wijst naar de sleuven |

  - **Lichtvenster AS7341:** 7 × 7 mm, met een verdieping van 11,4 × 11,4 × 1,2 mm voor de diffuser.
  - **DPS310 en SHT45:** de gleuf aan de kant van de tussenwand heeft een **venster voor de STEMMA QT-stekker**.
  - **SCD40:** het printje heeft geen gaten. Een paaltje op het deksel drukt het, met een stukje foam van 1 mm, tegen twee aanslagen. Daardoor blijft het kapje 0,8 mm onder de voorplaat. De pinnen wijzen naar de AS7341.
- **Accu en speaker:** in kuiltjes op het deksel. Het speakerrooster zit in het deksel, ver van de microfoon (tegen echo).
- **Microfoon:** een schoorsteen op het deksel met een ringetje foam tegen het kapje, plus een groefje naar de rand. Zo blijft hij vrij als M.A.R.S. op tafel ligt.
- **Ventilatie:** sleuven in het deksel onder de sensorkamer en in de voorplaat (SCD40 en SHT45).

## Bedrading (nieuw in v1.0)

- **Eén kabel per STEMMA-printje**, niet meer van printje naar printje doorgelust.
  - In de krappe kamer is er per printje maar plek voor één stekker.
  - Minder stekkers betekent ook minder kans op een losse verbinding, zoals op 24-11.
  - Maak een klein **verdeelpunt** voor bus A: 3V3, GND, SDA en SCL. Dat kan een soldeersplitsing met krimpkous in de kabelgoot, of een Qwiic-hubje.
- **Bus A** (header pin 26 / 28 / 30 / 32) gaat via het verdeelpunt naar:
  - AS7341;
  - SHT45 (met de QMC5883P aan zijn pinrij);
  - DPS310;
  - MLX90640, met de VL53L1X op dezelfde pads.
- **Bus B** (header pin 21 / 23 / 29 / 31) gaat alleen naar de **SCD40**: 4 draadjes, gesoldeerd aan GND / VDD / SCL / SDA.
- **Route:** de draadjes lopen door de kabelgoot in de wand onder het bord en de kabelsleuf in de tussenwand. Beide zijn open aan de dekselkant; lipjes op het deksel houden de draadjes op hun plek.

## Instellingen (CraftBot 3 · CraftWare)

| Instelling | Waarde |
|---|---|
| Materiaal | PLA zwart (PETG of ASA voor meer hittebestendigheid) |
| Nozzle | 0,4 mm |
| Laaghoogte | 0,2 mm (eerste laag 0,25 mm) |
| Wanden | 3 perimeters (± 1,2 mm) |
| Boven/onder | 5 lagen |
| Infill | 20–25 % gyroid |
| Temperatuur | ± 200–215 °C nozzle, 55–60 °C bed (volgens je rol) |
| Support | **uit** (alle delen) |
| Hechting | brim van 3–5 mm helpt bij de afgeronde hoeken |

**PLA** wordt zacht vanaf ± 55 °C. Laat M.A.R.S. 14 dus niet in de zon achter de autoruit liggen.

### Waarom geen support

- **De kuip** ligt met de voorplaat op het bed. Alles groeit van daaruit omhoog: wanden, gleuven, schroefpaaltjes, het SCD40-kokertje en de aanslagen.
- **De vensters in de gleuven** lopen door tot de dekselkant, dus er hangt niets in de lucht.
- **De ronde gaten in de wanden** zijn klein: USB-C, PWR, speldgaatjes en lens.
- **Het deksel** ligt plat met de buitenkant op het bed; de paaltjes en randjes groeien omhoog.
- **De verzinkingen** van de schroefkoppen zijn kegelvormig.

## In elkaar zetten

1. **Inzetmoeren:** druk 4 × **M3**-kartelinzetmoeren (Ø 4,3 × 5,8) met de soldeerbout (± 190–200 °C bij PLA) in de bussen van de kuip. Houd ze recht en laat ze afkoelen.
2. **Foamring** van 0,8 mm rond het schermvenster, aan de binnenkant van de voorplaat.
3. **Bord** met het glas op de foamring, USB-C aan de linker eindwand. Druk daarna het **PWR-stiftje van buitenaf** in het gat in de onderrand: met de punt eerst, de spleet loodrecht op de rand, tot het weerhaakje achter de wand klikt. De kop valt dan in de verzinking.
4. **Diffuser:** een stukje wit PTFE of melkwit acryl van ± 10 × 10 × 1 mm in de verdieping van het lichtvenster, met een druppel lijm.
5. **Sensoren:**
   1. Schroef de **AS7341** vast met 4 × M2 × 6.
   2. Schuif de **staande printjes** in hun gleuven: laser, warmtebeeld, DPS310, SHT45 en kompas.
   3. Leg de **SCD40** in zijn kokertje, met het kapje naar de sleuven.
6. **Bedrading** volgens hierboven. Daarna de **accu** en de **speaker** inpluggen; die gaan in hun kuiltjes op het deksel.
7. **Foam:** een stukje van 1 mm op het **SCD40-paaltje** en een ringetje op de **microfoonschoorsteen** van het deksel.
8. **Sluiten:**
   1. Zet het deksel erop.
   2. Schroef het bord vast met 4 × **M2 × 12** door het deksel in de messing busjes.
   3. Schroef het deksel vast met 4 × **M3 × 8 verzonken**. Rond het kompas liefst RVS of messing.

## Na het inbouwen

- **Kompas kalibreren** (4.12 → KALIBREREN): pas nu, in de behuizing, want het metaal en de stroom in de kast beïnvloeden het.
- **Lux en kelvin ijken** met de diffuser erop (4.13 → IJK − / +).
- **Laser:** de afstand telt vanaf de sensor, die ± 1,6 mm achter de eindwand zit. Daarvoor komt later een correctie.
- **SCD40:** zet hem af en toe een paar minuten in buitenlucht, voor de zelfkalibratie.

## Opnieuw exporteren

| Deel | Opdracht |
|---|---|
| kuip | `openscad -D part=1 -o MARS14_kuip_v1.1.stl enclosure.scad` |
| deksel | dezelfde opdracht met `-D part=2` |
| drukstiftje | dezelfde opdracht met `-D part=3` |

## Later: meerkleurige versie

Voor een professionele print in kleur komen de LCARS-accenten als opgezette delen, per kleur een aparte STL (oranje, perzik, lila, blauw, rood).
