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
| `mars_files` | File page for the micro-SD at `http://<device>/sd` (list, download, delete). |

## Wi-Fi and Home Assistant

- Wi-Fi, encrypted Home Assistant API, OTA and time sync into the RTC. Without Wi-Fi it simply keeps working; it never reboots for lack of Wi-Fi or HA (`reboot_timeout: 0s`).
- After two minutes without Wi-Fi it opens the hotspot **MARS14-INSTELLEN** with a captive portal. Open networks can also be joined from the Wi-Fi page.
- In Home Assistant, enable **"Allow the device to perform Home Assistant actions"** for the device; otherwise the buttons in menu 1 are silently ignored.
- Events for automations: `esphome.mars14_alarm` (BEWAKING limit crossed) and `esphome.mars14_meting` (each logged measurement when NAAR HA is on).
- Sensors in HA include every measured value plus `Accu` (%) and `Voeding` (USB · LAADT / USB / ACCU).
