# M.A.R.S. 14

**M**ultiple **A**tmospheric & **R**adiometric **S**ensors · **14 senses**

*An LCARS-inspired handheld for Home Assistant: a touchscreen tricorder with a thermal camera, laser rangefinder, climate and light sensors, compass, microphone and speaker.*

🇳🇱 [Nederlandse versie](README.nl.md) · 🖖 **[Try the interactive web demo](https://ron-at-gh.github.io/mars14-tricorder/demo/)** – every screen and button, with simulated sensors

![M.A.R.S. 14 in its carry case](docs/images/foto/koffer.jpg)

> **Status: v1.0 – built and working (November 2026).** All 14 senses are live, the printed enclosure (v1.1) is assembled and the firmware covers every screen below. The user interface is in **Dutch**. See [known limitations](#known-limitations).
>
> **New since v1.0:** **MODI**, a second program on the micro-SD with ten games, a bedside clock, a guard mode and a lab ([guest mode](#guest-mode-and-modi)) · the phone hotspot as a second Wi-Fi network · saved files with date and time in their name · the power button as a sleep button.

| | |
|---|---|
| ![Main menu with battery indicator](docs/images/foto/hoofdmenu.jpg) | ![Thermal camera](docs/images/foto/warmtebeeld.jpg) |
| ![CO₂ meter](docs/images/foto/co2-meter.jpg) | ![Battery indicator](docs/images/foto/accu-indicator.jpg) |

## What it does

Four menus, a fifth row that starts the MODI program, and a few side buttons, all drawn in LVGL in LCARS style (elbows, bars and pills):

![Menu tree](docs/images/menuboom.png)

| Menu | Screens |
|---|---|
| **1 · HUISSYSTEMEN** (Home Assistant) | 1.1 switch lights, arm the alarm, TV on/off · 1.2 temperatures, power, heating · 1.3 updates, back-ups, server status · 1.4 TV / set-top box remote (Android TV Remote) |
| **2 · SENSORSCAN** | 2.1 choose quantities · 2.3 long-term logging to CSV on the micro-SD · 2.4 graph · 2.5 live values |
| **3 · MEDIA** | 3.1 voice recorder (WAV) · 3.2 tone generator · 3.3 audio spectrum analyser with hearing masks · 3.4 internet radio |
| **4 · MEETINSTRUMENTEN** (instruments) | 4.1 spirit level · 4.2 angle gauge · 4.3 laser distance (area, volume, Pythagoras; measure from the front or the back) · 4.4 thermal camera · 4.5 condensation risk · 4.6 sound level · 4.7 tuner · 4.8 vibration · 4.9 altitude · 4.10 stopwatch · 4.11 ruler · 4.12 tilt-compensated compass · 4.13 light & spectrum · 4.14 CO₂ meter · 4.15 Wi-Fi analyser |
| **5 · MODI** (guest program) | one tap starts `MODI.BIN` from the micro-SD: **SPELLETJESBOX** (10 games using tilt, shaking, touch, breath, voice and heat) · **WACHTPOST** (bedside clock, cube timer, alarm clock, weather trend) · **WACHTER** (laser tripwire or people counter, motion and heat alarm with PIN) · **LAB** (rotation meter, pendulum, clap meter, thermal art) · back to M.A.R.S. with one button |
| **Side buttons** | settings (brightness, sleep time, volume, key click; **Wi-Fi**: home network, phone hotspot and open networks; **SOFTWARE**: other programs from the micro-SD), sleep (also: press the power button twice), **BEWAKING** (watch any quantity: siren tone, LED and a Home Assistant event when a limit is crossed), power off (via the AXP2101), battery level with charging state |

Every sensor value also appears in Home Assistant (ESPHome native API). Recordings, logs, graphs, spectra and thermal images are saved on the micro-SD with the date and time in their name (e.g. `IR_2026-11-30_15-12-05.BMP`) and can be downloaded over Wi-Fi from `http://<device>/sd` (newest first).

Full manual with every button (Dutch): [`docs/ui/menuboom.md`](docs/ui/menuboom.md) · [menu tree (PDF)](docs/ui/menuboom.pdf).

## The 14 senses

| # | Sense | Sensor | | # | Sense | Sensor |
|---|---|---|---|---|---|---|
| 1 | Temperature | SHT45 | | 8 | Light intensity | AS7341 |
| 2 | Humidity | SHT45 | | 9 | Light colour (spectrum) | AS7341 |
| 3 | CO₂ | SCD40 | | 10 | Light flicker | AS7341 |
| 4 | Air pressure | DPS310 | | 11 | Acceleration / gravity | QMI8658 *(on board)* |
| 5 | Thermal radiation | MLX90640 | | 12 | Rotation | QMI8658 *(on board)* |
| 6 | Distance | VL53L1X | | 13 | Sound | microphone *(on board)* |
| 7 | Magnetic field | QMC5883P | | 14 | Touch | touchscreen *(on board)* |

Values *calculated* from these (dew point, altitude, tilt, heading, colour temperature) and system readings (battery, Wi-Fi signal) are not counted.

## Hardware

The core is a **Waveshare ESP32-S3-Touch-LCD-3.5** (SKU 30733). That board already has the 3.5" 320×480 capacitive touchscreen, the QMI8658 IMU, the ES8311 audio codec with microphone, the AXP2101 LiPo charger / power management, an RTC and a micro-SD slot.

### Bill of materials (indicative prices, Nov 2026)

| # | Part | Qty | ~Price |
|---|---|---|---|
| 1 | Waveshare ESP32-S3-Touch-LCD-3.5 (SKU 30733; *not* the 3.5B, the Rounded or the -C variant) | 1 | €30–40 |
| 2 | LiPo 3.7 V ~2000 mAh with protection PCB (prototype: EEMB LP103454, 55 × 34 × 10 mm) | 1 | €8–12 |
| 3 | MX1.25 2-pin pigtails (battery and speaker connectors of the board) | 1 set | €2–4 |
| 4 | SCD40 CO₂ sensor breakout (13.4 × 21.8 mm board) | 1 | €25–45 |
| 5 | SHT45 temperature/humidity breakout | 1 | €8–14 |
| 6 | DPS310 pressure sensor (Adafruit 4494) | 1 | €8–12 |
| 7 | MLX90640 thermal camera breakout, **55° FOV** | 1 | €45–70 |
| 8 | VL53L1X ToF distance sensor breakout | 1 | €8–15 |
| 9 | GY-271 compass breakout (QMC5883P, I²C `0x2C`) | 1 | €3–8 |
| 10 | AS7341 spectral sensor (Adafruit STEMMA QT) | 1 | €15–25 |
| 11 | Speaker 8 Ω 1–2 W, 20 × 30 mm cavity type | 1 | €3–6 |
| 12 | micro-SD card 8–32 GB (FAT32) | 1 | €5–8 |
| 13 | 4× M3 heat-set inserts (Ø 4.3 × 5.8), 4× M3×8 countersunk, 4× M2×12, 4× M2×6, 0.8 mm foam tape, thin hook-up wire | 1 set | €6–10 |
| | **Total** | | **≈ €165–270** |

> ⚠️ **Check the battery polarity** with a multimeter before plugging it in. Many LiPo cells ship with reversed connectors.

**Wiring** (Dutch): [`docs/hardware/bedrading.md`](docs/hardware/bedrading.md). Two I²C buses: bus A at 400 kHz (GPIO 8/7) for the board chips and six sensors, bus B at 100 kHz (GPIO 47/48) for the SCD40 alone. In the case every sensor gets its own wires to a splice point (no daisy-chained STEMMA plugs).

| Device | Address | | Device | Address |
|---|---|---|---|---|
| ES8311 audio *(board)* | `0x18` | | FT6336 touch *(board)* | `0x38` |
| PCA9554 IO expander *(board)* | `0x20` | | AS7341 light | `0x39` |
| VL53L1X laser | `0x29` | | SHT45 | `0x44` |
| QMC5883P compass | `0x2C` | | PCF85063 RTC *(board)* | `0x51` |
| MLX90640 | `0x33` | | QMI8658 IMU *(board)* | `0x6B` |
| AXP2101 PMU *(board)* | `0x34` | | DPS310 | `0x77` |
| SCD40 *(bus B)* | `0x62` | | | |

## Enclosure

![Exploded view](docs/images/v10/4-opengewerkt.png)

- **148 × 70 × 28 mm**, a tub (front face on the print bed) and a lid, printed in PLA without supports.
- **Sensor chamber** on the right, behind a partition wall and vented, so the heat of the display and the ESP32 stays out of the climate readings as much as possible. The thermal camera and the laser look out through the short end; the light sensor and the CO₂ sensor look out through the front.
- Every sensor board slides into printed guides (no glue), the board is screwed through the lid into its brass standoffs.
- Source: [`hardware/enclosure/enclosure.scad`](hardware/enclosure/enclosure.scad) (OpenSCAD, parametric).
- **STL files v1.1:** [`hardware/stl/`](hardware/stl/) – tub, lid and the small PWR push pin. Print settings, assembly order and what changed after the first test print (Dutch): [`PRINTEN.md`](hardware/stl/PRINTEN.md).

## Firmware

**ESPHome 2026.10 + LVGL 9**, with a few local components in [`firmware/esphome/components`](firmware/esphome/components) (MLX90640, VL53L1X with ROI/threshold control and two-point calibration, QMC5883P with on-device calibration and tilt compensation, audio, micro-SD file page, guest mode). The LCARS instrument screens are drawn on canvases ([`mars_teken*.h`](firmware/esphome/)).

The YAML is **generated**: edit [`tools/gen_demo.py`](tools/gen_demo.py), not the YAML.

```text
1. copy firmware/esphome/secrets.yaml.example  -> secrets.yaml           (Wi-Fi, phone hotspot, API key, OTA, set-up hotspot)
2. copy tools/ha_entiteiten_voorbeeld.py       -> tools/ha_entiteiten.py (your own Home Assistant entities)
3. python tools/gen_demo.py                    (writes firmware/esphome/mars14-demo.yaml + the manual)
4. esphome run firmware/esphome/mars14-demo.yaml
```

Run the generator with the Python of your ESPHome environment. On Windows set `PYTHONIOENCODING=utf-8` for `esphome` (the YAML contains characters like `≈`). More in [`firmware/esphome/README.md`](firmware/esphome/README.md).

In Home Assistant, enable **"Allow the device to perform Home Assistant actions"** for the device, otherwise the buttons in menu 1 are silently ignored.

### Guest mode and MODI

The 16 MB flash holds two program slots. M.A.R.S. runs from one; **INSTELLINGEN › SOFTWARE** (or row 5 of the main menu for MODI) writes a `.BIN` from `/APPS` on the micro-SD into the other slot and restarts into it. *TERUG NAAR M.A.R.S.*, a reset or a power cycle brings M.A.R.S. back with all its settings (app rollback: the guest never confirms itself). Details: [`firmware/esphome/README.md`](firmware/esphome/README.md#guest-mode-software).

**MODI** (`MODI.BIN`) bundles four modes in one guest program, so switching between them is instant. Sources, build steps and the manual (Dutch): [`firmware/gast/`](firmware/gast/) · [`MODI.md`](firmware/gast/MODI.md). Upload the `.ota.bin` via `http://<device>/sd` › UPLOADEN.

### Calibration in the case

- **Laser:** two-point calibration (`scale`, `offset` in the generator), measured from the front of the case.
- **Compass:** 4.12 → KALIBREREN, then turn the device until all six sides have faced up (the screen shows which are missing). The axes of the standing compass board were fitted against the IMU; the heading is tilt-compensated.
- **Temperature:** the SHT45 sits in the same case as the display, so the firmware subtracts the self-heating (≈ 3.3 °C once warm) and recalculates the humidity at the same dew point.

## Build gallery

| | |
|---|---|
| ![Inside: board and sensor chamber](docs/images/foto/binnenkant.jpg) | ![Wiring in the sensor chamber](docs/images/foto/bedrading-sensorkamer.jpg) |
| **Inside, lid off.** Left the Waveshare board on its brass standoffs (USB-C at the end wall, the PWR push pin through the bottom wall). Right, behind the partition, the sensor chamber: AS7341 on four posts under the light window, the compass standing on the partition, DPS310 and SHT45 in guides along the long walls, the thermal camera and the laser at the end wall. | **Wiring the sensor chamber.** Every sensor gets its own four wires to a splice point under heat-shrink (bus A); the SCD40 has its own bus B. The wires run through the cable channel to the header of the board. |
| ![4.3 laser distance](docs/images/foto/scherm-laser.jpg) | ![4.12 compass](docs/images/foto/scherm-kompas.jpg) |
| **4.3 Laser distance** – side view to scale with the beam and spot size, measured here from the back of the case (yellow pill), with a 10 s graph and min/max. | **4.12 Compass** – rotating card, heading and field strength, calibrated over the six sides and tilt-compensated. |
| ![4.13 light and spectrum](docs/images/foto/scherm-spectrum.jpg) | ![Watch mode](docs/images/foto/scherm-bewaking.jpg) |
| **4.13 Light & spectrum** – the AS7341's eight colour channels drawn as a rainbow curve, with ≈ lux, ≈ kelvin and the light colour. | **BEWAKING (watch)** – here the sound level with a limit of 60 dB: when crossed, a siren tone, the white LED and an event to Home Assistant. |

## Known limitations

- The user interface and the manual are in Dutch.
- Lux and colour temperature are not yet calibrated (waiting for the diffuser).
- The temperature correction is a fixed estimate; it is less accurate in the first minutes after a warm restart and with the screen asleep.
- Inside the case the horizontal magnetic field is weak, so the compass can be a bit restless near metal.
- The phone hotspot as a second network is built but not yet tested on the road (internet radio over a hotspot was unreliable before).
- In the web demo MODI shows an overview of the four modes; the games themselves only run on the device.
- Battery life measured on the prototype: 3 h 50 min of internet radio streaming (screen at 70 %, later 30 %); the firmware now switches off cleanly after about 3.5 h. The battery or its wiring has a high resistance, so a better cell should do more. The percentage is tuned to this battery.
- No voice assistant yet (the microphone is used by the recorder, analyser, sound level meter and tuner).

## Prior art and inspiration

- [Open Source Science Tricorder](https://hackaday.io/project/1395-open-source-science-tricorder) by Peter Jansen
- [Omni-corder](https://hackaday.io/project/205250-omni-corder)
- [ha_deck](https://github.com/ToViNi/ha_deck) and the [ESPHome LVGL docs](https://esphome.io/components/lvgl.html)

## License

- Hardware (enclosure, images, photos): [CC BY-SA 4.0](hardware/LICENSE)
- Code and configuration: [MIT](LICENSE)
- Vendored libraries keep their own licence: Melexis MLX90640 API ([Apache-2.0](firmware/esphome/components/mlx90640/LICENSE.melexis)), ST VL53L1X default configuration ([BSD-3-Clause](firmware/esphome/components/vl53l1x/LICENSE.st)).

## Disclaimer

This is a non-commercial fan project. It is **not affiliated with or endorsed by** CBS Studios or Paramount. *Star Trek* and *LCARS* are trademarks of their respective owners. No official artwork, logos, fonts or sound effects are included; the screens use the free Antonio font (SIL OFL) from Google Fonts.

*Designed and built with the help of Claude (Anthropic).*
