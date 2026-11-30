# Firmware (ESPHome + LVGL)

| File | What |
|---|---|
| `mars14-demo.yaml` | The full firmware (name kept from its demo days). **Generated** by [`tools/gen_demo.py`](../../tools/gen_demo.py) and not in git: run the generator first. |
| [`mars14-test.yaml`](mars14-test.yaml) | Bring-up test without Wi-Fi: display, colour order, touch and an I²C scan. Instructions (Dutch): [`TESTEN.md`](TESTEN.md). |
| `mars_teken.h`, `mars_teken2.h`, `mars_teken3.h` | Canvas drawing of the instrument screens (namespace `mt`): background cache in PSRAM, lines, arcs, text. |
| `mars_wfa.h`, `mars_wifi.h`, `mars_bewaking.h` | Wi-Fi analyser, Wi-Fi page (incl. open networks, internet test), the watch screen (BEWAKING). |
| [`components/`](components/) | Local ESPHome components, see below. |
| [`secrets.yaml.example`](secrets.yaml.example) | Copy to `secrets.yaml` (in `.gitignore`). |

## Build

```text
copy secrets.yaml.example secrets.yaml                         (Wi-Fi name + password; generate the API key, OTA and hotspot passwords)
copy ..\..\tools\ha_entiteiten_voorbeeld.py ..\..\tools\ha_entiteiten.py   (your own Home Assistant entity ids)
python ..\..\tools\gen_demo.py                                  (with the Python of your ESPHome environment)
esphome run mars14-demo.yaml
```

The generator also writes the manual [`docs/ui/menuboom.md`](../../docs/ui/menuboom.md) (Dutch) and the menu tree, read from the real screens. On Windows set `PYTHONIOENCODING=utf-8` before `esphome` (the YAML contains characters like `≈`). After the first USB flash, updates go over Wi-Fi (OTA).

Without the private `tools/ha_entiteiten.py` the generator uses the made-up entity ids of the example file: the firmware builds and runs, only menu 1 shows no data.

## Local components

| Component | What it adds |
|---|---|
| `mlx90640` | Thermal camera: the official Melexis API (vendored, Apache-2.0) for calibration, plus a frame reader that fetches the image in small chunks across loop passes so the screen never stalls; "iron" image, min/max/centre, BMP + CSV snapshot on the SD. |
| `vl53l1x` | Laser ToF: distance mode and timing budget on the fly, region of interest (narrow / wide beam), signal threshold, ambient light, glitch recovery, soft reset at start-up, two-point calibration (`scale`, `offset`). |
| `qmc5883p` | Compass (ESPHome only ships the QMC5883L): on-device hard/soft-iron calibration over the six sides (motion sensor), configurable mounting axes (`forward`, `up`) and tilt compensation with the IMU. |
| `mars_audio` | ES8311 microphone and speaker: recorder, tone generator, spectrum analyser, sound level, tuner, internet radio, siren. |
| `mars_files` | File page for the micro-SD at `http://<device>/sd` (list with date and time, newest first; download, delete; upload programs for the guest mode into `/APPS`). |
| `mars_gast` | Guest mode: start another program from the micro-SD and come back (see below). |

## Guest mode (SOFTWARE)

The 16 MB flash has two OTA app slots of 7.75 MB (`app0` at 0x10000, `app1` at 0x7D0000; M.A.R.S. itself is ~2.1 MB).
The slot M.A.R.S. runs from is *home*, the other one is the *guest slot*.

- **INSTELLINGEN > SOFTWARE** lists `/APPS/*.BIN` on the micro-SD (names of at most 8 characters, so guests without long file names see them too).
  Pick one and press START: when exactly that build (ELF sha256 in the app descriptor) is not yet in the guest slot,
  it is written there with `esp_ota_begin/write/end` (progress bar), then `esp_ota_set_boot_partition` and a restart.
  When it is already there, the restart is immediate.
- A guest program built with ESPHome adds `mars_gast: {rol: gast}` and calls `id(gast)->terug_naar_mars()` from a button:
  that only selects the home slot again and restarts. Settings of M.A.R.S. (NVS) are untouched; M.A.R.S. comes back on
  the SOFTWARE page.
- Safety net: the guest never confirms itself to the bootloader (app rollback, `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`),
  so any reset, crash or power cycle in the guest rolls back to M.A.R.S. USB flashing always works.
- An ordinary ESPHome OTA update of M.A.R.S. also lands in the free slot; M.A.R.S. then runs from there and the old slot
  becomes the guest slot. Because the check is on the build itself, a guest is simply written again next time.
- Programs onto the card: `http://<device>/sd` > UPLOADEN (or the card in a PC). Use `firmware.ota.bin` from the build,
  **not** `firmware.factory.bin` (refused: it starts with the bootloader). Guests should be built with the same ESPHome /
  ESP-IDF version (they share the NVS partition).
- Test guest: [`../gast/programma-b.yaml`](../gast/programma-b.yaml) ("Hallo, ik ben programma B" + TERUG).

## Saved files

Measurements saved to the micro-SD (`/MARS14`) carry the date and time in their name, e.g. `IR_2026-11-30_14-32-05.BMP`,
`REG_…`, `GRAF_…`, `SPEC_…` (long file names are on, `mars_audio`), and every CSV starts with a line
`# opgeslagen 2026-11-30 14:32:05`. The clock comes from Home Assistant or, without Wi-Fi, from the PCF85063 RTC (read at
boot). While the clock is not set, files get the old numbered names (`IR001.BMP`). Recordings keep their slot names `M1.WAV`…`M6.WAV`.

## Wi-Fi and Home Assistant

- Wi-Fi, encrypted Home Assistant API, OTA and time sync into the RTC. Without Wi-Fi it simply keeps working; it never reboots for lack of Wi-Fi or HA (`reboot_timeout: 0s`).
- After two minutes without Wi-Fi it opens the hotspot **MARS14-INSTELLEN** with a captive portal. Open networks can also be joined from the Wi-Fi page.
- In Home Assistant, enable **"Allow the device to perform Home Assistant actions"** for the device; otherwise the buttons in menu 1 are silently ignored.
- Events for automations: `esphome.mars14_alarm` (BEWAKING limit crossed) and `esphome.mars14_meting` (each logged measurement when NAAR HA is on).
- Sensors in HA include every measured value plus `Accu` (%) and `Voeding` (USB · LAADT / USB / ACCU).
