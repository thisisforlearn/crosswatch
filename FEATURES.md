# CrossWatch — Features & Code Report

Author: **Vaibhav** · License: GNU GPL v3.0 (`LICENSE`)
Primary repo: https://github.com/thisisforlearn/crosswatch
Mirror: https://gitlab.com/neko-meow/crosswatch

This file is the end-of-build report: every feature in the system, every fix applied
across the three audit loops, what you (Vaibhav) specified, what was verified, and what
is honestly still unresolved. No physical wiring was changed at any point — same boards,
same pins, same relays, same OLED, same camera. Everything below is firmware, browser
code, protocol, or configuration.

---

## 1. What the system is

| Part | Hardware | Role |
|---|---|---|
| Camera / server | ESP32-CAM (`firmware/esp32_cam/`) | Live JPEG stream, dashboard web server, plate lists + settings in NVS, accident/ambulance state, dynamic timing decisions |
| Signal controller | ESP8266 (`firmware/controller/`) | Red/green relays (open-drain, active-low), buzzer, SH1106/SSD1306 OLED. Cycles autonomously if the camera link drops |
| Dashboard + AI | Browser (`firmware/esp32_cam/page.h`) | Operator UI, COCO-SSD + MobileNet or a custom Teachable Machine model, Tesseract plate OCR, traffic-demand reporting |

Signal head on this build is **red/green only — there is no yellow phase, lamp, or relay
logic anywhere in the code** (your instruction, see §3). The spare yellow relay channel,
if wired, is simply never driven.

## 2. Repository layout

```
firmware/esp32_cam/esp32_cam.ino   ESP32-CAM firmware
firmware/esp32_cam/page.h          dashboard (HTML/CSS/JS, served from flash)
firmware/esp32_cam/config.h        LOCAL secrets (git-ignored, never committed)
firmware/esp32_cam/config.h.example
firmware/controller/controller.ino ESP8266 controller firmware
firmware/controller/config.h(.example)
tools/test_crosswatch.py           local smoke/invariant tests (25 checks)
tools/make_preview.py              generates preview_grid.html from page.h
tools/check_preview_scripts.py      syntax-checks every inline preview script
tools/extract_page.py              extracts the dashboard HTML for linting
preview_grid.html                  Grid dashboard preview with a simulated junction
preview_styles.html                14 small UI style samples
docs/images/grid-dashboard.png     screenshot used in the pull requests
.github/workflows/compile.yml      GitHub Actions: JS check + both board compiles
README.md / LICENSE / FEATURES.md
```

## 3. Features specified by Vaibhav (added on your instruction)

1. **Project renamed to CrossWatch** everywhere (dashboard, OLED boot screen, AP SSID,
   mDNS name, repos). Author credited as Vaibhav; GPL-3.0 LICENSE; README carries
   GitHub-primary + GitLab links and the contact emails.
2. **Yellow light dropped entirely** — you said the physical signal has no yellow lamp.
   Cycle is now direct green ↔ red. Dashboard shows two lamps; OLED shows GREEN/RED.
3. **Dynamic, traffic-based timings** (your request instead of fixed 15/15): the browser
   AI reports demand (vehicles seen / moving / stopped / longest wait) to the ESP32-CAM,
   which returns adaptive green/red lengths to the controller. Green extends while a
   platoon is moving; red halves when a queue is waiting (floor applied); base 15 s/15 s
   fallback when no demand data. Adjustable base timings from the dashboard, persisted.
4. **Full number plates** instead of last-4 digits. After the audits there is one
   policy everywhere: exact-token matching for the stolen, registered and PUC lists.
   Legacy 4-char entries are kept in storage and logged, but no longer match a full
   plate (the suffix shortcut let any plate sharing 4 digits inherit another
   vehicle's flags).
5. **Safer security option chosen by you** (header PIN, protected endpoints) — full
   report in §7. Confirmed: **no wiring change, no extra component**, only reflashed
   firmware + browser code.
6. **Accident beats ambulance** priority; **accident latch until 3 clear polls** from the
   camera (with a 120 s dead-camera escape added in audit so a dead camera cannot park
   the junction on red forever — see §6).
7. **Colour camera.** The ladder is native JPEG VGA, native JPEG QVGA, grayscale QVGA,
   then RGB565 QVGA. The browser feeds colour to the detector and classifier and keeps
   grayscale only for OCR/photo saving.
8. **Testing via GitHub Actions, nothing downloaded on this machine** — CI compiles both
   firmwares and runs the script checks on every push.
9. **This report file** (`FEATURES.md`), as you requested.
10. **UI redesign: both the old UI and the first redesign mock were rejected by you.**
    The shipped dashboard therefore keeps the current layout (all bugs fixed). A set of
    14 small style samples is delivered in `preview_styles.html` for you to pick a
    direction from before any further UI work.

## 4. Bugs fixed — P0 (from the original review)

- **Truncated map line killed the whole dashboard.** `page.h` had
  `$('locMap').src='https:` — a JS syntax error, so no polling/AI/OCR/buttons ran at all.
  Completed as a proper OpenStreetMap embed URL. `node --check` now passes and is enforced
  by `tools/test_crosswatch.py` + CI.
- **Centralized configuration.** Both boards now have a `config.h` (timings, SSID, host,
  PIN/token, NTP timezone, hostname). Filled configs are git-ignored; templates with
  placeholders are committed. (One deliberate exception: each board still needs its own
  copy with matching AP/token values — that is inherent to two sketches.)
- **ESP8266 phase drift fixed.** Phase advance accumulates (`phStart += phaseLen`)
  instead of resetting the clock after every blocking poll/OLED draw; the 15/3/15… now
  15/15 cycle stays honest over hours. New server timings are "pending" and commit only
  at phase boundaries so a mid-phase change can never skip/flip phases.
- **Plate confirmation fixed.** Server now requires **2 reads** (`CONFIRM_READS=2`,
  matching the browser's 2-frame vote), counts only per exact-string sightings after a
  ≥400 ms gap, and stamps the cooldown timestamp **only when an alert actually raised**
  (previously a clean vehicle was "flagged" internally for 30 s and could miss a later
  stolen-list addition).
- **`sendJpeg()` buffer cap.** Oversize/null frames are refused before any `memcpy`
  (previously a partial-allocation failure could write from a null/uninitialised buffer
  under a `200` header).
- **Relay outputs are edge-driven.** `setLight()` only touches pins on state change,
  turns the outgoing lamp off before the incoming on, with a 10 ms break-before-make
  dead time for mechanical relay release.

## 5. Bugs fixed — P1 reliability, safety, performance

**Controller (ESP8266)**
- CSV parser rewritten: empty fields preserved (an empty IP field previously shifted
  every later field — mute/timings/camera state silently corrupted), exact `0`/`1` flags,
  whole-payload validation before any state commits, CRLF-tolerant, `accId` advisory so
  a blank counter can never kill polling.
- Manual `WiFiClient` poll with one real deadline (connect + headers + body, sliced
  reads, Content-Length/EOF bounded, 512-byte cap). The previous `HTTPClient` path had
  no total bound and would freeze lamps/buzzer during a slow-drip response.
- Accident latch: steady red (was blinking dark half the time while the OLED claimed
  "HOLD RED"); releases only after 3 consecutive camera-live clear polls; **120 s
  dead-camera escape** to the fail-safe cycle (audit-added safety valve).
- Ambulance corridor is **cumulative-capped** (60 s window surviving flicker, link loss
  and accident pre-emption; blocked state needs 3 clear polls to release; ESP32-CAM adds
  its own 45 s corridor cap + `ambclear` re-arm).
- `rCam=0` (dead camera, live ESP32) now gates accident/ambulance/stolen handling and
  the escape timer measures camera-live time, not just poll success. Stale mute is
  cleared on link loss so it cannot silence a latched accident alarm.
- Post-poll phase re-advance (no stale OLED/lamp after a boundary crossed mid-poll);
  OLED cache includes camera/stolen state; `t=0` reported outside NORMAL; 3 s red dwell
  after any accident exit before ambulance-green can engage.

**ESP32-CAM**
- Fixed a compile-breaking `#include <"page.h">` (angle-bracket quoted include).
- Camera ladder: native JPEG VGA → JPEG QVGA → RGB565 → grayscale, sensor null-checked;
  software re-encode path retries at lower quality instead of dropping oversize frames;
  native-JPEG oversize steps sensor quality down at runtime.
- Honest staleness: frame age/state `stale` flag, `fps` decays to 0 when frames stop,
  `/capture` refuses frames older than 10 s instead of presenting a freeze as live.
- Evidence integrity: `accLen` reset unconditionally before each new accident copy,
  copy only from frames ≤5 s old, accident published only after the copy.
- Graceful degradation: camera/PSRAM failure no longer restart-loops forever — the AP
  and signal API keep running and the dashboard reports camera offline/stale.
- Late-joining venue Wi-Fi now starts NTP + mDNS whenever it (re)connects; AP-only mode
  skips the station connect wait entirely.
- Proper JSON escaping (`appendEscaped`) in `/api/state`; `isfinite` location validation
  (a `lat=nan` value previously poisoned the state JSON permanently); wrap-safe deadline
  helper everywhere (incl. the 24.8-day `millis()` sentinel trap); persisted counters,
  alert IDs, mute and settings in NVS; per-type `/api/resolve?type=acc|stl|vio` so
  dismissing a violation can never clear an accident hold.

**Browser dashboard**
- Every fetch is timeout-bounded (poll timer now spans the body; capture abort spans
  body decode; bounded `admin`/evidence/demand calls) with a serialised admin queue and
  single-flight demand reporting, so a stalled ESP32 cannot exhaust the connection pool.
- PIN flow rebuilt (see §7): no boot prompt, background AI/OCR/demand calls never prompt,
  stale 401s cannot wipe a freshly entered PIN.
- Frame pipeline: atomic `{bitmap, frameId}` snapshots gate AI/OCR to **new** frames only
  (no classifying a frozen image forever); capture fetch gated on a successful state poll.
- Tracking: true IoU + global greedy assignment with velocity prediction; velocities in
  px/sec from real timestamps (time-normalised `moved` decay, `ageSec`, still-time).
- Accident evidence requires overlap **and** IoU **and** closing centres — the previous
  min-area overlap fired on normal crossing traffic; overturn flip heuristic tightened
  (ratio 0.5, speed <10 px/s, 8 frames).
- Ambulance scoring decays and expires by timestamp; crop classification round-robins
  with the cursor advancing by the crops actually completed; full-frame classify runs on alternate iterations.
- OCR: Tesseract word-confidence filtering (≥40, null rejected), strict plate shape
  (`^(?:[A-Z]{2}\d{1,2}[A-Z]{1,3}\d{3,4}|\d{2}BH\d{4}[A-Z]{1,2})$` after O/0, I/1, S/5, B/8 correction), token-combination candidates with containment
  suppression, votes counted by distinct camera frames, PSM assigned only after a
  successful parameter change, exponential backoff + stop after repeated fatal errors,
  sane 10 s resend throttle.
- Canvas reuse (detect/crop/prep persistent, inversion in place on ImageData, prep pixel cap), settings dirty-flag
  protection, per-type resolve buttons, evidence retry-until-success with superseded-fetch
  abort and stale-photo clearing, clip bitmap lifetime fixes + hidden-tab pause, CSV log
  export, evidence download, health pills, location clear button.

## 6. Behaviour changes to know about

- Accident hold is **steady red** now (buzzer/OLED still alert). It releases after 3
  clear camera polls, or after 120 s with a dead camera (fail-safe cycle).
- Ambulance green is **capped** on both devices (45 s server corridor, 60 s cumulative
  controller window) — a false positive can no longer hold green forever.
- Timings in the poll response are **pending**: new base/dynamic lengths apply from the
  next phase boundary, never mid-phase.
- Dismissing a stolen/violation banner no longer resolves an accident (per-type resolve).
- `CONFIRM_READS=2`: a plate must be read twice before any stolen/violation alert
  raises. The dashboard sends each trusted OCR plate twice, 450 ms apart (the device
  counts a second read only ≥400 ms after the first), and "Simulate sighting" does the same.

## 7. Security report (the safer option you picked)

**Your condition was: no wiring change, no extra component. Confirmed and delivered.**
Header-PIN is pure software: the browser sends an `X-Pin` header on its `fetch()` calls,
the ESP8266 sends an `X-Token` header on its polls, and both firmwares are simply
reflashed. Nothing physical changed.

What changed:

- The PIN no longer travels in URLs (`?pin=` is gone everywhere — URLs leak into logs,
  history and shoulder-surfing). Mutations, `/api/state`, `/capture` and
  `/evidence.jpg` all require the PIN header; the controller's `/api/s` requires the
  separate token header (token-only, no PIN fallthrough).
- Secret quality is **enforced at boot**, not just warned: PIN ≥ 6 chars, token ≥ 16,
  AP password 8–63 chars, and empty/example-placeholder values are refused (the
  ESP32 rejects any case of `CHANGE_ME`/`change-me`; the controller rejects the exact
  uppercase placeholder) — auth returns 503 and, for the AP password, the
  access point **does not start at all** rather than broadcasting a published password.
  Filled `config.h` files are git-ignored; committed templates contain placeholders
  that fail closed; a local test asserts that the values in `config.h` never appear in
  any committed file.
- Rate limiting is per-IP (5 wrong PINs → 60 s lock), headerless requests get a bare
  401 without counting (a not-yet-logged-in dashboard can no longer lock the device),
  wrong guesses on `/capture`/`/evidence` count in the same tracker (no free oracle),
  locked slots cannot be evicted by rotating source IPs, and comparisons are
  constant-time (`secretEq`).
- Browser side: single prompt source (explicit user actions only), PIN trimmed,
  generation-snapshotted so a stale 401 cannot wipe a fresh login, 429 handled in poll.

Residual risks (honest list):

- Transport is still plaintext HTTP. On your own AP with a changed WPA password that is
  the accepted demo trade-off; anyone who joins the AP and sniffs a poll can replay the
  static token/PIN until it is rotated in `config.h`. HTTPS/certificates are not
  practical on these boards — the real boundary is WPA2 + a changed AP password.
- The PIN lives in `sessionStorage` while the tab is open (standard for this class of
  device; the page escapes all server strings, so its XSS surface is minimal).
- The throttle table holds 12 IPs; a 13th simultaneously-locked IP is not recorded
  (bounded-memory trade-off, documented in code).
- **Action required from you:** set your own `CW_ADMIN_PIN` (≥6 chars), `CW_CTL_TOKEN`
  (≥16 chars, same on both boards) and `CW_AP_PASS` in each `config.h` before flashing.
  The local `config.h` copies in the workspace hold freshly rotated values (git-ignored,
  never committed); set your own before flashing. Earlier values that appeared in this
  report were rotated on 2026-12-20 and must be considered burned.

## 8. Performance changes

- ESP32-CAM encodes/store at ~10 fps max (was: as fast as possible, every frame);
  native-JPEG ladder removes the re-encode entirely when the sensor cooperates.
- Browser detection runs on a 512 px downscaled colour copy (grayscale only for OCR); OCR prep pixels are
  capped; canvases are reused instead of allocated per frame/crop/rect.
- Controller polls with a fixed 512-byte stack/static buffer and in-place parsing —
  no per-poll `String` payload churn (the long-uptime fragmentation risk).
- OLED redraws only when displayed state actually changes.

## 9. Verification performed

- `python tools/test_crosswatch.py` — 25 checks (dashboard JS syntax via `node --check`,
  map-line completeness, no-yellow invariants, confirmation/JPEG-cap invariants, header
  auth on both boards, no committed secrets, latch/priority/drift invariants, routes).
  **All pass.**
- **GitHub Actions green** on the final fix commits: `compile-esp32cam` ✓,
  `compile-controller` ✓, `script-check` ✓ (the run that caught the ESP8266 `String`
  constructor and `WiFiClient` connect-overload API differences — nothing was downloaded
  or installed on this machine for testing, per your instruction).
- **Three audit loops** with independent sub-agents (controller / ESP32-CAM / browser),
  brutal-honest prompts, findings verified and fixed each round (duplicates, parser
  corruption, PIN races, bitmap lifetimes, cumulative caps, …).
- Current dashboard rendered in the browser before the redesign decision (static, because
  the map-line bug is what the screenshot proved); redesign mock rendered and exercised
  (accident state) before you rejected it.

**Not verified: real hardware.** No board was flashed in this environment. Before trusting
it at a junction, flash both boards from `config.h` values you set, then smoke-test:
join `CrossWatch` AP → dashboard loads → wrong PIN rejected, right PIN accepted →
controller OLED shows LINK OK and cycles 15/15 → Test ambulance turns green and releases
→ Test accident holds red/buzzer until resolved from the dashboard → add a test plate to
the stolen list and simulate a sighting twice → change timings in the dashboard and watch
the cycle follow.

## 10. Honestly unresolved / deferred

- **UI direction**: you rejected both the old UI and the first redesign mock. Small style
  samples are the next step; nothing UI-related will be shipped until you pick one.
- **Accident/false-positive rate**: closing+IoU gating cuts crossing-traffic false alarms
  a lot, but a single 2D camera cannot prove a collision. Expect tuning on real footage.
- **Single-slot alerts**: one stolen plate and one violation plate are tracked at a time;
  a second vehicle overwrites the first banner (counters still increment).
- **Teachable Machine mode has no demand data** (by design — no detector tracks there);
  dynamic timings fall back to the base cycle, and the UI now says so.
- **Not in this pass** (your staged P2 choice): ArduinoOTA updates and splitting `page.h`
  onto LittleFS. Both remain possible later with zero wiring impact.
- Relay dead-time is 10 ms (typical mechanical release); verify against your fitted
  relay board's datasheet if both-lamp flicker is ever observed.

---

*End of report — CrossWatch · Author Vaibhav · GPL-3.0*
