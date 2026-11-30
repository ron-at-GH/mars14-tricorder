# M.A.R.S. 14 – bedrading v0.3

*13-11-2026, bijgewerkt 15-11 (AS7341) en 16-11 (pinout van de header). Het schema staat in [`bedrading.html`](bedrading.html) en [`../images/bedrading.png`](../images/bedrading.png). De GPIO-nummers van het bord komen uit de [Waveshare-voorbeeldcode](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5). De pinnummers van de 2,54 mm-header komen uit de pinout-afbeelding van Waveshare; nakijken op het echte bord.*

![Bedradingsschema](../images/bedrading.png)

## Op het bord (niets te bedraden)

| Functie | GPIO | Chips |
|---|---|---|
| I²C-bus A | SDA **8** · SCL **7** | FT6336 touch 0x38 · QMI8658 IMU 0x6B · PCF85063 RTC 0x51 · AXP2101 PMU 0x34 · ES8311 0x18 · TCA9554 IO-expander 0x20–27 |
| I²S (ES8311) | MCLK 12 · BCLK 13 · WS 15 · DOUT 16 · DIN 14 | microfoon + versterker → SPK |
| micro-SD (1-bit SDMMC) | CLK 11 · CMD 10 · D0 9 | |

## Verbindingen

| # | Van | Naar | Kabel | Opmerking |
|---|---|---|---|---|
| 1 | LiPo (EEMB LP103454) | **BAT** (MX1.25) | eigen draad, JST-PH → MX1.25 omsolderen | rood = +, zwart = −; **polariteit meten** |
| 2 | Speaker (meegeleverd kastluidsprekertje) | **SPK** (MX1.25, het meegeleverde stekkertje past) | – | versterker NS4150B gaat aan via **EXIO7 = PA_CTRL** (zie hieronder); ⚠️ BAT- en SPK-stekker niet verwisselen |
| 3 | USB-C | lader / pc | USB-C | laden + flashen |
| 4 | Header pin 32 (3V3) · 30 (GND) · 28 (SDA, GPIO 8) · 26 (SCL, GPIO 7) | **BMP390** (Qwiic in) | Qwiic → dupont-bus, 20 cm (in de behuizing korter) | begin bus A |
| 5 | BMP390 (Qwiic uit) | **SHT45** (Qwiic in) | Qwiic, 11 cm | |
| 6 | SHT45 (Qwiic uit) | **AS7341** (Qwiic in) | Qwiic, 11 cm | onder het lichtvenster, chip omhoog |
| 7 | AS7341 (Qwiic uit) | **MLX90640** (Waveshare-bordje: **één** 4-pins aansluiting, géén Qwiic) | Qwiic-kabel van 11 cm, aan de MLX-kant afknippen en solderen op de pads SCL · SDA · GND · VCC achterop (of de meegeleverde 4-pins kabel gebruiken) | bordje heeft eigen pull-ups van 4,7 kΩ |
| 8 | MLX90640 (dezelfde 4 pads) | **VL53L1X** (pinnen) | 4 draadjes, aan beide kanten gesoldeerd | MLX en VL53 zitten allebei op de eindwand; XSHUT en GPIO1 open laten; einde bus A |
| 9 | SHT45 (pinrij VIN/GND/SCL/SDA) | **QMC5883P** (GY-271 / HW-246, pinnen VCC GND SCL SDA DRDY) | 4 draadjes, aan beide kanten gesoldeerd; DRDY open | aftakking van bus A; adres 0x2C (opdruk "HP 5883", met I²C-scan bevestigen) |
| 10 | Header pin 31 (3V3) · 29 (GND) · 21 (SDA-B, GPIO 47) · 23 (SCL-B, GPIO 48) | **SCD40** (Qwiic) | Qwiic → dupont-bus, 20 cm | **bus B**, 100 kHz |
| 11 | micro-SD-kaart | TF-slot | – | 8–32 GB, FAT32 |
| 12 | (optioneel) RTC-batterij | RTC-BAT (SH1.0) | – | houdt de klok gaande als de hoofdaccu leeg is |

**Draadkleuren (Qwiic):** rood 3V3 · zwart GND · blauw SDA · geel SCL.

## Waarom twee I²C-bussen?

- De **SCD40** ondersteunt maximaal **100 kHz** (I²C standard mode); zie de [Sensirion-datasheet](https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf) en [SparkFun](https://docs.sparkfun.com/SparkFun_Qwiic_CO2_Sensor_SCD4X/hardware_overview/).
- De **MLX90640** heeft juist een snelle bus nodig (400 kHz of meer) om meerdere warmtebeelden per seconde te halen.
- De ESP32-S3 heeft twee I²C-controllers. Bus A draait daarom op 400 kHz (bordchips + BMP390, SHT45, AS7341, MLX90640, VL53L1X, QMC5883P) en bus B op 100 kHz (alleen de SCD40). In ESPHome zijn dat simpelweg twee `i2c:`-blokken.

## Aandachtspunten

- **Alles op 3,3 V**, nooit op 5 V.
- **SCD40-pieken** tot ±200 mA: geeft dat storingen, plaats dan een elco van 47 µF dicht bij de SCD40 tussen 3V3 en GND.
- **Pull-ups:** elk bordje heeft eigen pull-ups, en die staan parallel. Meet spanningsloos de weerstand tussen SDA en 3V3: die moet groter zijn dan 1 kΩ. Is hij lager, kras dan de pull-up-jumpers van één of twee bordjes door. Let vooral op het **kompasbordje (GY-271 / HW-246)** en het **MLX-bordje (4,7 kΩ)**: dat heeft vrij sterke pull-ups van 2,2 kΩ (opdruk "222") en een niveau-omzetter ("72K"). Zakt de weerstand onder 1 kΩ, haal dan daar als eerste de twee 2,2 kΩ-weerstandjes aan de kant van de pinnen weg, of kras de jumpers van een Adafruit-bordje door.
- **Assen van het kompas:** volgens de opdruk ligt Z loodrecht op het bordje. Op de tussenwand staat het bordje rechtop, dus de assen moeten in de software worden omgezet naar die van de behuizing. De kantelcompensatie met de QMI8658 doet de rest.
- **Kabellengte** op bus A in totaal korter dan 50 cm; gebruik in de behuizing de kabels van 11 cm.
- **Kompas:** gebruik messing- of RVS-schroeven rond het kompas en houd het uit de buurt van de speakermagneet en van stroomdraden (accu, USB).

## Header (2 × 16, 2,54 mm)

| Pin | Functie | Pin | Functie |
|---|---|---|---|
| 1 | **BAT** (accuspanning!) | 2 | **5V** |
| 3 | GND | 4 | GND |
| 5 | GPIO 21 | 6 | GPIO 19 (USB D−) |
| 7 | GPIO 38 | 8 | GPIO 20 (USB D+) |
| 9 | GPIO 39 | 10 | GPIO 11 (SD CLK) |
| 11 | GPIO 40 | 12 | GPIO 10 (SD CMD) |
| 13 | GPIO 41 | 14 | GPIO 9 (SD D0) |
| 15 | GPIO 42 | 16 | GPIO 17 |
| 17 | GPIO 45 (opstartpin) | 18 | GPIO 18 |
| 19 | GPIO 46 (opstartpin) | 20 | BOOT (GPIO 0) |
| 21 | **GPIO 47 → SDA-B** | 22 | RST |
| 23 | **GPIO 48 → SCL-B** | 24 | PWR |
| 25 | TXD (GPIO 43) | 26 | **SCL (GPIO 7) → bus A** |
| 27 | RXD (GPIO 44) | 28 | **SDA (GPIO 8) → bus A** |
| 29 | GND | 30 | GND |
| 31 | 3V3 | 32 | 3V3 |

- **Vrij te gebruiken:** GPIO 17, 18, 21, 38–42, 47, 48 (bijvoorbeeld later voor XSHUT/interrupt van de VL53L1X).
- **Niet gebruiken:** GPIO 9–11 (micro-SD), 19/20 (USB), 0/45/46 (opstartpinnen), 43/44 (seriële log).
- **Pas op:** pin 1 is de accuspanning en pin 2 is 5 V. Sensoren altijd op pin 31/32 (3V3).

## IO-expander TCA9554 (0x20), volgens het schema Rev2.0

| Pin | Net | Functie |
|---|---|---|
| EXIO0 | CAM_PWDN | camera aan/uit |
| EXIO1 | LCD_RST | reset van het scherm (ESPHome: `reset_pin`) |
| EXIO2 | TP_INT | interrupt van de touch – **niet** als chip-select gebruiken (een forumconfiguratie deed dat) |
| EXIO3 | SD_CD / IMU_INT1 | micro-SD aanwezig, interrupt van de bewegingssensor |
| EXIO4 | RTC_INT | klok |
| EXIO5 | AXP_IRQ | voedingschip |
| EXIO6 | SYS_OUT | |
| EXIO7 | **PA_CTRL** | versterker NS4150B van de speaker; heeft 10 kΩ naar massa, dus **uit tot je hem hoog zet** |

## Audio (ES8311) – wat werkt

- **I²S:** MCLK 12 · BCLK 13 · LRCK 15 · DOUT 16 (naar de speaker) · DIN 14 (van de microfoon), 48 kHz, 16 bit. Microfoon en speaker delen één bus: tijdens het afspelen staat de microfoon uit. Dat voorkomt meteen echo.
- **De microfoon is analoog:** zet in ESPHome `use_microphone: false` bij de `es8311`. `true` betekent een *digitale* PDM-microfoon, en dan komt er alleen stilte binnen. Versterking 42 dB.
- **Microfoon stereo lezen:** dezelfde microfoon staat op links én rechts.
- **Speaker stereo aansturen:** monogeluid wordt verdubbeld naar links en rechts, net als in Waveshares fabrieksfirmware.
- **Versterker:** EXIO7 hoog tijdens het afspelen, daarna weer laag.
- **micro-SD:** SDMMC 1-bit (CLK 11 · CMD 10 · D0 9), FAT32. ESPHome bouwt standaard zonder FAT-, SD- en mapondersteuning. Het eigen component `mars_audio` zet `fatfs`/`sdmmc` en `CONFIG_VFS_SUPPORT_DIR` en lange bestandsnamen aan. Bestanden staan in `/MARS14/`: `M1.WAV`–`M6.WAV` en de opgeslagen metingen met datum en tijd in de naam, zoals `REG_2026-11-30_14-32-05.CSV`, `SPEC_…`, `GRAF_…` en `IR_…`.
