# CrossWatch

**Smart traffic signal with camera watch:** an ESP32-CAM watches the road (accidents,
ambulances, number plates) and an ESP8266 drives the signal head (red/green) plus an
OLED display and buzzer. All AI/OCR runs in the operator's browser against the camera's
web dashboard — no cloud, no extra hardware.

Author: **Vaibhav**

## Official places this code is available

1. GitHub (primary, most up-to-date): https://github.com/thisisforlearn/crosswatch
2. GitLab: https://gitlab.com/neko-meow/crosswatch
3. Email requests / patches (in priority order):
   - nekomeowpurr@proton.me
   - nekosite@proton.me (backup)

## How it works

- **ESP32-CAM** (`firmware/esp32_cam/`) — hosts the `CrossWatch` Wi-Fi AP (and optionally
  joins a venue Wi-Fi as a station), serves the dashboard, streams JPEG frames, keeps the
  plate lists and settings in NVS, and answers the controller's polls with accident /
  ambulance / stolen-vehicle state and dynamic green/red durations.
- **ESP8266 controller** (`firmware/controller/`) — connects to the CrossWatch AP, drives
  the red and green relays (push-pull, active-low by default; open-drain is opt-in
  and needs pull-ups on the relay board), the buzzer and the SSD1306/SH1106
  OLED. It cycles autonomously if the camera link drops; an accident hold stays latched
  until the camera confirms "clear" three polls in a row.
- **Browser dashboard** (served from `firmware/esp32_cam/page.h`) — shows the live camera,
  runs the AI detector (pre-trained COCO-SSD + MobileNet, or your own Teachable Machine
  model) and the Tesseract number-plate reader, reports traffic demand for dynamic
  timings, and requires the admin PIN (sent as an `X-Pin` header) for viewing data and
  making changes.

This build drives a **red/green-only** signal head — there is intentionally no yellow
phase. The spare yellow relay channel, if wired, is never driven.

At the junction, at the end, request a demo using the Test accident / Test ambulance
buttons in the dashboard to see the full loop without real traffic.

## Setup

1. Install Arduino IDE (or arduino-cli) with the **ESP32** and **ESP8266** cores, plus the
   `Adafruit GFX Library`, `Adafruit SH110X` and `Adafruit SSD1306` libraries.
2. For the ESP32-CAM board: select **AI Thinker ESP32-CAM** and enable **PSRAM**
   (Tools → PSRAM). Wiring is unchanged from the original build.
3. Copy `config.h.example` to `config.h` in each firmware folder and fill in your own
   values. `CW_AP_SSID`/`CW_AP_PASS` and `CW_CTL_TOKEN` must match on both boards.
   `config.h` is git-ignored — never commit filled configs or secrets.
4. Flash `firmware/esp32_cam/esp32_cam.ino` to the ESP32-CAM and
   `firmware/controller/controller.ino` to the ESP8266.
5. Join Wi-Fi `CrossWatch`, open http://192.168.4.1 (or http://crosswatch.local when on
   your venue Wi-Fi), and enter the admin PIN once.

## Checks

`python tools/test_crosswatch.py` runs the dashboard syntax check and cross-file
invariants locally. GitHub Actions (`.github/workflows/compile.yml`) runs the same check
plus full firmware compiles for both boards on every push.

## License

GNU General Public License v3.0 — see [LICENSE](LICENSE) or
https://www.gnu.org/licenses/gpl-3.0.en.html

Copyright © 2026 Vaibhav (CrossWatch)
