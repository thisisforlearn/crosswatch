// CrossWatch - traffic signal controller (ESP8266)
// Red/green only (no yellow lamp on this build). Failsafe: if the camera
// link is lost the light keeps cycling on its own; an accident hold stays
// latched on steady red until the camera confirms "clear" 3 polls in a row
// (or 120 s with no successful poll at all - dead-camera escape). The latch
// survives a reset through RTC memory so an accident hold cannot be lost by
// a power blip or watchdog reset.
#include <ESP8266WiFi.h>
#include <WiFiClient.h>
#include <Esp.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include "config.h"

#if defined(USE_SH1106) && USE_SH1106
  #include <Adafruit_SH110X.h>
  Adafruit_SH1106G display(128, 64, &Wire, -1);
  #define OLED_WHITE SH110X_WHITE
  #define OLED_BEGIN() display.begin(0x3C, true)
#else
  #include <Adafruit_SSD1306.h>
  Adafruit_SSD1306 display(128, 64, &Wire, -1);
  #define OLED_WHITE SSD1306_WHITE
  #define OLED_BEGIN() display.begin(SSD1306_SWITCHCAPVCC, 0x3C)
#endif

#define PIN_RED  D6
#define PIN_GRN  D0
#define PIN_BUZ  D5

// Wiring/drive defaults: override from config.h when the board differs.
// Push-pull is the default so an OFF relay input is actively driven and can
// never float. Open-drain OFF releases the pin (needs board pull-ups; GPIO16
// /D0 has no internal pull-up on ESP8266).
#ifndef RELAY_ACTIVE_LOW
#define RELAY_ACTIVE_LOW 1
#endif
#ifndef RELAY_OPEN_DRAIN
#define RELAY_OPEN_DRAIN 0
#endif
#ifndef BUZZER_ACTIVE
#define BUZZER_ACTIVE    1
#endif
#ifndef ALL_RED_MS
#define ALL_RED_MS    1500UL   // all-red clearance before a new GREEN (0 disables)
#endif
#ifndef BOOT_SELFTEST
#define BOOT_SELFTEST 0        // opt-in lamp test at boot; off = no green flash
#endif

// Timing budgets. LINK_TIMEOUT deliberately outlives two worst-case poll
// intervals so a slow poll cannot make the link look dead.
#define DEF_GREEN_MS   15000UL
#define DEF_RED_MS     15000UL
#define AMB_HOLD_MS     5000UL
#define AMB_MAX_MS     60000UL
#define ACC_ESCAPE_MS 120000UL
#define POLL_OK_MS       500UL
#define POLL_MAX_MS     4000UL
#define LINK_TIMEOUT   (2UL * POLL_MAX_MS + 1000UL)
#define POLL_CONN_MS     400UL
#define POLL_WRITE_MS    200UL
#define POLL_HDR_MS      500UL
#define POLL_READ_MS     500UL
#define POLL_TOTAL_MS   1800UL  // hard cap for the whole poll; above the stage sum
#define RESP_MAX         512
#define BOOT_HOLD_MS   15000UL  // RED until first poll or this timeout
#define RELAY_DEAD_MS     10UL
#define DRAW_MIN_MS      200UL  // OLED redraw cap: 5 Hz

#if RELAY_ACTIVE_LOW
  #define RON  LOW
  #define ROFF HIGH
#else
  #define RON  HIGH
  #define ROFF LOW
#endif

enum Phase { PH_GRN, PH_RED };
enum Mode  { M_NORMAL, M_AMB, M_ACC };

Phase    ph = PH_RED;
Mode     mode = M_NORMAL;
uint32_t phStart = 0;
uint32_t curGreenMs = DEF_GREEN_MS, curRedMs = DEF_RED_MS;
uint32_t pendGreenMs = DEF_GREEN_MS, pendRedMs = DEF_RED_MS;

bool     oledOK = false;
bool     link = false;
bool     haveOk = false;
bool     ambBlocked = false;
bool     tokenOk = true;
uint8_t  accClearPolls = 0, ambClearPolls = 0;
uint32_t lastOk = 0, lastPoll = 0, ambHoldUntil = 0, pollInterval = POLL_OK_MS;
uint32_t accRedDwellUntil = 0;
uint32_t ambWindowStart = 0, ambLastExit = 0;
uint32_t bootAt = 0;
bool     bootHold = true;
bool     ambSurviveAcc = false;
bool     wifiWasUp = false;

bool     rAmb = false, rAcc = false, rStl = false, rMute = false, rCam = true;
char     rPlate[32] = "----", rIp[32] = "";

// ---------------------------------------------------------------- RTC latch
// ESP8266 RTC user memory survives resets/deep sleep (not power loss), so an
// accident latch restored here holds RED again before any relay is driven.
struct RtcLatch { uint32_t magic; uint32_t latched; uint32_t clearPolls; };
#define RTC_MAGIC 0x43575231UL   // "CWR1"

void rtcSaveLatch(bool latched) {
  RtcLatch st;
  st.magic = RTC_MAGIC;
  st.latched = latched ? 1 : 0;
  st.clearPolls = accClearPolls;
  ESP.rtcUserMemoryWrite(0, (uint32_t*)&st, sizeof(st));
}

bool rtcLoadLatch() {
  RtcLatch st = {0, 0, 0};
  ESP.rtcUserMemoryRead(0, (uint32_t*)&st, sizeof(st));
  if (st.magic != RTC_MAGIC || !st.latched) return false;
  accClearPolls = (st.clearPolls <= 3) ? (uint8_t)st.clearPolls : 0;
  return true;
}

// ------------------------------------------------------------- relay output
// Per-pin drive cache: pinMode/digitalWrite only when the level changes.
uint32_t drvSet = 0, drvOn = 0;

void relayPin(uint8_t pin, bool on) {
  uint32_t bit = 1UL << pin;
  if ((drvSet & bit) && (((drvOn & bit) != 0) == on)) return;
  drvSet |= bit;
  if (on) drvOn |= bit; else drvOn &= ~bit;
#if RELAY_OPEN_DRAIN
  if (on) { digitalWrite(pin, RON); pinMode(pin, OUTPUT); }
  else {
    #if RELAY_ACTIVE_LOW
      if (pin == 16) pinMode(pin, INPUT);          // GPIO16: no internal pull-up
      else           pinMode(pin, INPUT_PULLUP);
    #else
      pinMode(pin, INPUT);
    #endif
  }
#else
  digitalWrite(pin, on ? RON : ROFF);              // set level before enabling
  pinMode(pin, OUTPUT);
#endif
}

// ---------------------------------------------------------- light sequencing
// Requested lamp (0 off, 1 red, 2 green), energized lamp, and a break-before-
// make deadline. All transitions go through setLight(); the actual relay work
// is done non-blocking by serviceLight().
int8_t   lastLight = -1;
int8_t   lightOn = 0;
uint32_t lightAt = 0;
uint32_t allRedUntil = 0;

void setLight(int8_t s, uint32_t now) {
  if (s == lastLight) return;
  lastLight = s;
  if (s == lightOn) return;
  bool hadOn = (lightOn != 0);
  if (hadOn) { relayPin(PIN_RED, false); relayPin(PIN_GRN, false); lightOn = 0; }
  lightAt = now + (hadOn ? RELAY_DEAD_MS : 0);
}

void serviceLight(uint32_t now) {
  if (lastLight == lightOn) return;
  if ((int32_t)(now - lightAt) < 0) return;
  if (lightOn != 0) { relayPin(lightOn == 1 ? PIN_RED : PIN_GRN, false); lightOn = 0; }
  if (lastLight == 1)      relayPin(PIN_RED, true);
  else if (lastLight == 2) relayPin(PIN_GRN, true);
  lightOn = lastLight;
}

void applyLight(uint32_t now) {
  int8_t want;
  if (mode == M_ACC)      want = 1;
  else if (mode == M_AMB) want = 2;
  else                   want = (ph == PH_RED) ? 1 : 2;
  // All-red clearance: keep RED on before a GREEN is energized.
  if (want == 2 && (int32_t)(allRedUntil - now) > 0) want = 1;
  setLight(want, now);
}

// -------------------------------------------------------------------- phases
uint32_t phaseLen(Phase p) { return p == PH_GRN ? curGreenMs : curRedMs; }
Phase    nextPhase(Phase p) { return p == PH_GRN ? PH_RED : PH_GRN; }

void gotoPhase(Phase p, uint32_t now) {
  ph = p; phStart = now;
  curGreenMs = pendGreenMs; curRedMs = pendRedMs;   // commit pending timings at boundaries only
}

void advancePhases(uint32_t now) {
  if (mode != M_NORMAL) return;
  bool flipped = false;
  int guard = 0;
  // Wrap-safe signed compare: phStart may be "now" or in the past by < 2^31 ms.
  while ((int32_t)(now - phStart) >= (int32_t)phaseLen(ph)) {
    phStart += phaseLen(ph);       // drift-free: keep the overshoot
    ph = nextPhase(ph);
    curGreenMs = pendGreenMs; curRedMs = pendRedMs;
    flipped = true;
    if (++guard > 1000) { phStart = now; break; }   // resync after an absurd jump
  }
  if (flipped && ph == PH_GRN) allRedUntil = now + ALL_RED_MS;
}

// -------------------------------------------------------------------- buzzer
bool     buzState = false;
uint32_t chirpUntil = 0;

void buz(bool on) {
  if (on == buzState) return;
  buzState = on;
#if BUZZER_ACTIVE
  digitalWrite(PIN_BUZ, on ? HIGH : LOW);
#elif defined(CW_HAVE_TONE)
  if (on) tone(PIN_BUZ, 2200); else noTone(PIN_BUZ);
#else
  (void)on;   // passive buzzer needs tone(); not every core provides it
#endif
}

void updateBuzzer(uint32_t now) {
  if ((int32_t)(chirpUntil - now) > 0) { buz(true); return; }
  bool on = false;
  bool camLive = link && rCam;
  bool effAcc = (mode == M_ACC) || (camLive && rAcc);
  if (!rMute) {
    if (effAcc)              on = (now % 400) < 200;
    else if (camLive && rStl) { uint32_t t = now % 4200; on = (t < 600) || (t >= 900 && t < 1500) || (t >= 1800 && t < 2400); }
    else if (camLive && rAmb) { uint32_t t = now % 1600; on = (t < 120) || (t >= 240 && t < 360); }
  }
  buz(on);
}

void chirp(uint32_t now, int ms) { chirpUntil = now + ms; updateBuzzer(now); }

// ------------------------------------------------------------- time helpers
int secondsLeft(uint32_t now) {
  uint32_t el = now - phStart, len = phaseLen(ph);
  if ((int32_t)(el - len) >= 0) return 0;
  return (int)((len - el + 999) / 1000);
}
int reportedSeconds(uint32_t now) { return mode == M_NORMAL ? secondsLeft(now) : 0; }

char lightChar() {
  if (mode == M_ACC) return 'A';
  return ph == PH_GRN ? 'G' : 'R';
}

// ------------------------------------------------------------- state parsing
// Parse "amb,acc,stl,plate,ip,mute,greenMs,redMs,camOk,accId" (10 fields,
// empty fields preserved). Atomic: nothing is committed unless the whole
// payload validates. Flags must be exactly "0" or "1".
bool parseFieldUint(const char* p, int st, int en, uint32_t& out) {
  if (en <= st) return false;
  uint32_t v = 0;
  for (int i = st; i < en; i++) {
    char c = p[i];
    if (c < '0' || c > '9') return false;
    uint32_t d = (uint32_t)(c - '0');
    if (v > (0xFFFFFFFFUL - d) / 10UL) v = 0xFFFFFFFFUL;   // saturate, never wrap
    else v = v * 10 + d;
  }
  out = v; return true;
}

// Printable ASCII only, clamped to the destination, no heap churn.
void copyField(char* dst, size_t cap, const char* p, int s0, int e0) {
  if (cap == 0) return;
  char tmp[32];
  size_t n = 0;
  for (int i = s0; i < e0 && n + 1 < cap && n + 1 < sizeof(tmp); i++) {
    char c = p[i];
    if (c < 0x20 || c > 0x7E) continue;
    tmp[n++] = c;
  }
  tmp[n] = 0;
  if (strcmp(dst, tmp) != 0) strcpy(dst, tmp);
}

bool parseState(const char* p, int len) {
  while (len > 0 && (*p == '\r' || *p == '\n')) { p++; len--; }   // leading CRLF
  while (len > 0 && (p[len-1] == '\r' || p[len-1] == '\n' || p[len-1] == ' ')) len--;
  int st[10], en[10], n = 0, start = 0;
  for (int i = 0; i <= len; i++) {
    if (i == len || p[i] == ',') {
      if (n >= 10) return false;
      st[n] = start; en[n] = i; n++;
      start = i + 1;
    }
  }
  if (n != 10) return false;
  bool fl[5];
  const int flagIdx[5] = {0, 1, 2, 5, 8};
  for (int k = 0; k < 5; k++) {
    int i = flagIdx[k];
    int flen = en[i] - st[i];
    if (flen != 1 || (p[st[i]] != '0' && p[st[i]] != '1')) return false;
    fl[k] = p[st[i]] == '1';
  }
  uint32_t gMs, rMs;
  if (!parseFieldUint(p, st[6], en[6], gMs) || gMs < 3000 || gMs > 120000) return false;
  if (!parseFieldUint(p, st[7], en[7], rMs) || rMs < 3000 || rMs > 120000) return false;
  // accId (field 9) is advisory only - never let it kill the poll.

  // Commit.
  rAmb = fl[0]; rAcc = fl[1]; rStl = fl[2]; rMute = fl[3]; rCam = fl[4];
  copyField(rPlate, sizeof(rPlate), p, st[3], en[3]);
  copyField(rIp, sizeof(rIp), p, st[4], en[4]);
  pendGreenMs = gMs; pendRedMs = rMs;
  uint32_t now = millis();
  if (rAmb) ambClearPolls = 0; else if (ambClearPolls < 250) ambClearPolls++;
  if (ambClearPolls >= 3) ambBlocked = false;
  if (rCam) {
    if (rAcc) accClearPolls = 0; else if (accClearPolls < 250) accClearPolls++;
    if (rAmb) ambHoldUntil = now + AMB_HOLD_MS;
  }
  lastOk = now; haveOk = true; link = true;
  return true;
}

// -------------------------------------------------------------------- HTTP
WiFiClient gClient;
char gReq[256];
char respBuf[RESP_MAX + 1];
IPAddress serverIp;
bool haveServerIp = false;
uint8_t connectFails = 0;

static inline bool before(uint32_t now, uint32_t deadline) {
  return (int32_t)(now - deadline) < 0;    // wrap-safe
}

uint32_t stageDeadline(uint32_t budget, uint32_t totalDeadline) {
  uint32_t d = millis() + budget;
  return before(totalDeadline, d) ? totalDeadline : d;
}

void pollIdle() { updateBuzzer(millis()); delay(1); }

bool startsWithCI(const char* s, const char* pre) {
  while (*pre) {
    char a = *s++, b = *pre++;
    if (!a) return false;
    if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
    if (a != b) return false;
  }
  return true;
}

const char* findHeader(const char* h, const char* name) {
  const char* p = h;
  while (*p) {
    if (startsWithCI(p, name)) {
      const char* q = p + strlen(name);
      if (*q == ':') {
        q++;
        while (*q == ' ' || *q == '\t') q++;
        return q;
      }
    }
    const char* nl = strchr(p, '\n');
    if (!nl) break;
    p = nl + 1;
  }
  return nullptr;
}

bool containsCI(const char* s, const char* needle) {
  for (; *s; s++) if (startsWithCI(s, needle)) return true;
  return false;
}

// Decode HTTP chunked framing in place. Returns body length or -1.
int dechunk(char* b, int len) {
  int in = 0, out = 0;
  while (in < len) {
    uint32_t sz = 0;
    int digits = 0;
    while (in < len) {
      char c = b[in];
      int v;
      if (c >= '0' && c <= '9')      v = c - '0';
      else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
      else break;
      sz = sz * 16 + (uint32_t)v; in++; digits++;
      if (sz > (uint32_t)len) return -1;
    }
    if (!digits) return -1;
    while (in < len && b[in] != '\n') in++;     // skip CRLF / chunk extensions
    if (in >= len) return -1;
    in++;
    if (sz == 0) return out;                    // last chunk (trailers ignored)
    if (sz > (uint32_t)(len - in)) return -1;
    memmove(b + out, b + in, sz);
    out += (int)sz; in += (int)sz;
    if (in < len && b[in] == '\r') in++;
    if (in < len && b[in] == '\n') in++;
  }
  return -1;
}

bool pollController() {
  if (!tokenOk) return false;
  if (WiFi.status() != WL_CONNECTED) return false;

  uint32_t totalDeadline = millis() + POLL_TOTAL_MS;

  // Resolve once, then only after repeated connect failures (no DNS per poll).
  if (!haveServerIp || connectFails >= 3) {
    IPAddress ip;
    if (WiFi.hostByName(CW_HOST, ip)) { serverIp = ip; haveServerIp = true; connectFails = 0; }
    else if (!haveServerIp) { if (connectFails < 255) connectFails++; return false; }
  }

  if (!before(millis(), totalDeadline)) return false;   // DNS ate the budget
  gClient.setTimeout(POLL_CONN_MS);                     // bounds the 2-arg connect
  if (!gClient.connect(serverIp, 80)) {
    gClient.stop();
    if (connectFails < 255) connectFails++;
    return false;
  }
  connectFails = 0;
  if (!before(millis(), totalDeadline)) { gClient.stop(); return false; }
  gClient.setTimeout(50);   // bound readBytes() once connected

  int reqLen = snprintf(gReq, sizeof(gReq),
      "GET /api/s?l=%c&t=%d HTTP/1.1\r\nHost: %s\r\nX-Token: %s\r\nConnection: close\r\n\r\n",
      lightChar(), reportedSeconds(millis()), CW_HOST, CW_CTL_TOKEN);
  if (reqLen < 0 || reqLen >= (int)sizeof(gReq)) { gClient.stop(); return false; }

  // Request write: loop until everything is sent or the stage deadline.
  uint32_t wDeadline = stageDeadline(POLL_WRITE_MS, totalDeadline);
  int sent = 0;
  while (sent < reqLen && before(millis(), wDeadline)) {
    int n = (int)gClient.write((const uint8_t*)gReq + sent, reqLen - sent);
    if (n > 0) sent += n;
    else pollIdle();
  }
  if (sent != reqLen) { gClient.stop(); return false; }

  // Headers, byte-sliced under the header stage deadline.
  char hdr[256];
  int hl = 0;
  bool hdrDone = false;
  uint32_t hDeadline = stageDeadline(POLL_HDR_MS, totalDeadline);
  while (hl < (int)sizeof(hdr) - 1 && before(millis(), hDeadline)) {
    if (gClient.available() > 0) {
      int c = gClient.read();
      if (c < 0) break;
      hdr[hl++] = (char)c;
      if (hl >= 4 && memcmp(hdr + hl - 4, "\r\n\r\n", 4) == 0) { hdrDone = true; break; }
    } else {
      if (!gClient.connected()) break;
      pollIdle();
    }
  }
  hdr[hl] = 0;
  if (!hdrDone) { gClient.stop(); return false; }

  const char* h = hdr;
  while (*h == '\r' || *h == '\n') h++;
  int status = 0;
  if (sscanf(h, "HTTP/%*s %d", &status) != 1 || status != 200) { gClient.stop(); return false; }

  int contentLen = -1;
  if (const char* cl = findHeader(h, "Content-Length")) {
    long v = strtol(cl, nullptr, 10);
    if (v > 1000000L) v = 1000000L;
    if (v >= 0) contentLen = (int)v;
  }
  const char* te = findHeader(h, "Transfer-Encoding");
  bool chunked = te && containsCI(te, "chunked");

  // Body: bounded by content-length, RESP_MAX and the read stage deadline.
  int got = 0;
  uint32_t bDeadline = stageDeadline(POLL_READ_MS, totalDeadline);
  while (before(millis(), bDeadline)) {
    if (!chunked && contentLen >= 0 && got >= contentLen) break;
    if (got >= RESP_MAX) { got = -1; break; }
    int avail = gClient.available();
    if (avail <= 0) {
      if (!gClient.connected()) break;
      pollIdle();
      continue;
    }
    int want = avail;
    if (want > 32) want = 32;
    if (!chunked && contentLen >= 0 && want > contentLen - got) want = contentLen - got;
    if (want > RESP_MAX - got) want = RESP_MAX - got;
    if (want <= 0) { got = -1; break; }        // never write past respBuf
    int rd = gClient.readBytes(respBuf + got, want);
    if (rd <= 0) break;
    got += rd;
  }
  gClient.stop();
  if (got <= 0) return false;
  respBuf[got] = 0;
  if (chunked) {
    got = dechunk(respBuf, got);
    if (got <= 0) return false;
    respBuf[got] = 0;
  } else if (contentLen >= 0 && got < contentLen) {
    return false;                            // truncated body
  }
  // For EOF-delimited bodies the strict 10-field/range validation in
  // parseState() is the completeness check (the peer sends no trailing NL).
  return parseState(respBuf, got);
}

// --------------------------------------------------------------- mode change
// Single funnel for every mode transition (phase, latch and window bookkeeping).
void enterMode(Mode m, uint32_t now) {
  if (m == mode) return;
  Mode from = mode;

  // Never jump accident -> green directly; dwell on RED instead.
  if (from == M_ACC && m == M_AMB) { m = M_NORMAL; accRedDwellUntil = now + 3000; }

  if (from == M_AMB && m == M_ACC) ambSurviveAcc = true;
  if (from == M_AMB && m != M_AMB) ambLastExit = now;
  if (m == M_AMB && from != M_AMB) {
    if (!ambWindowStart || ((int32_t)(now - ambLastExit) > 15000 && !ambSurviveAcc)) ambWindowStart = now;
    ambSurviveAcc = false;
  }

  if (m == M_ACC) {
    mode = m;
    rtcSaveLatch(true);
    gotoPhase(PH_RED, now);
    return;
  }
  if (from == M_ACC) {
    mode = m;
    rtcSaveLatch(false);
    accClearPolls = 3;
    accRedDwellUntil = now + 3000;
    gotoPhase(PH_RED, now);
    return;
  }
  mode = m;
  if (m == M_AMB) {
    if (lastLight == 1) allRedUntil = now + ALL_RED_MS;
    gotoPhase(PH_GRN, now);
  } else {
    gotoPhase(PH_RED, now);
  }
}

// -------------------------------------------------------------------- OLED
int lastDrawSec = -1, lastDrawMode = -1, lastDrawLink = -1, lastDrawBlink = -1;
int lastDrawCam = -1, lastDrawStl = -1, lastDrawPh = -1, lastInvert = -1;
char lastDrawPlate[32] = "", lastDrawIp[32] = "";
uint32_t lastDrawAt = 0;

void drawScreen(uint32_t now) {
  if (!oledOK) return;
  if ((int32_t)(now - lastDrawAt) < (int32_t)DRAW_MIN_MS) return;   // <= 5 Hz
  int sl = (mode == M_NORMAL) ? secondsLeft(now) : -1;
  int blink = (link && rCam && rStl) ? (int)((now / 400) % 2) : 0;
  bool inv = link && rCam && rStl && blink;
  if (sl == lastDrawSec && (int)mode == lastDrawMode && (link ? 1 : 0) == lastDrawLink &&
      blink == lastDrawBlink && (rCam ? 1 : 0) == lastDrawCam && (rStl ? 1 : 0) == lastDrawStl &&
      (int)ph == lastDrawPh && (int)inv == lastInvert &&
      strcmp(rPlate, lastDrawPlate) == 0 && strcmp(rIp, lastDrawIp) == 0) return;

  display.clearDisplay();
  display.setTextColor(OLED_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);   display.print("CROSSWATCH");
  display.setCursor(78, 0);  display.print(link ? "LINK OK" : "NO LINK");
  display.drawFastHLine(0, 10, 128, OLED_WHITE);

  display.setTextSize(2);
  display.setCursor(0, 15);
  if (mode == M_ACC)      display.print("ACCIDENT");
  else if (mode == M_AMB) display.print("GREEN");
  else                    display.print(ph == PH_GRN ? "GREEN" : "RED");

  if (mode == M_NORMAL) {
    display.setCursor(sl >= 10 ? 84 : 96, 15);
    display.print(sl);
    display.setTextSize(1); display.print("s");
    display.drawRect(0, 35, 128, 8, OLED_WHITE);
    uint32_t el = now - phStart, len = phaseLen(ph);
    if ((int32_t)(el - len) > 0) el = len;
    int w = len ? (int)(122UL * el / len) : 0;
    display.fillRect(3, 37, w, 4, OLED_WHITE);
  } else if (mode == M_AMB) {
    display.setCursor(84, 15); display.print("AMB");
  }

  display.setTextSize(1);
  display.setCursor(0, 46);
  if (mode == M_ACC)      display.print("ACCIDENT! HOLD RED");
  else if (mode == M_AMB) display.print("AMBULANCE PRIORITY");
  else                    display.print(link ? "AUTO CYCLE" : "FAIL-SAFE CYCLE");

  display.setCursor(0, 56);
  if (link && rCam && rStl)           { display.print("STOLEN: "); display.print(rPlate); }
  else if (link && !rCam)             display.print("CAMERA OFFLINE");
  else if (link && strlen(rIp) > 3)   display.print(rIp);
  else if (!tokenOk)                 display.print("TOKEN NOT SET");
  else                               display.print("waiting for camera...");

  if ((int)inv != lastInvert) { display.invertDisplay(inv); lastInvert = (int)inv; }
  display.display();

  // Commit redraw cache only after the frame actually went out.
  lastDrawAt = millis();
  lastDrawSec = sl; lastDrawMode = (int)mode; lastDrawLink = link ? 1 : 0;
  lastDrawBlink = blink; lastDrawCam = rCam ? 1 : 0; lastDrawStl = rStl ? 1 : 0;
  lastDrawPh = (int)ph;
  strcpy(lastDrawPlate, rPlate); strcpy(lastDrawIp, rIp);
}

// -------------------------------------------------------------------- setup
void setup() {
  Serial.begin(115200);

  // Token sanity: fail closed on the template value or a short token.
  tokenOk = (strlen(CW_CTL_TOKEN) >= 16) && (strcmp(CW_CTL_TOKEN, "CHANGE_ME_SHARED_TOKEN") != 0);
  if (!tokenOk) Serial.println("CW: CW_CTL_TOKEN is a placeholder or <16 chars; polling disabled");

  pinMode(PIN_BUZ, OUTPUT);
  digitalWrite(PIN_BUZ, LOW);

  // Restore the accident latch BEFORE any relay is touched.
  if (rtcLoadLatch()) mode = M_ACC;

  // Safe state first: both relays off, then RED. No green self-test.
  relayPin(PIN_RED, false);
  relayPin(PIN_GRN, false);
  setLight(1, millis());
  serviceLight(millis());

#if BOOT_SELFTEST
  setLight(2, millis()); delay(RELAY_DEAD_MS + 1); serviceLight(millis()); delay(250);
  setLight(1, millis()); delay(RELAY_DEAD_MS + 1); serviceLight(millis()); delay(250);
#endif

  Wire.begin(D2, D1);
  Wire.setClock(400000);                    // fast-mode I2C: keeps redraws short
  oledOK = OLED_BEGIN();
  if (oledOK) {
    display.clearDisplay(); display.setTextColor(OLED_WHITE);
    display.setTextSize(2); display.setCursor(8, 8);  display.print("CROSS");
    display.setCursor(8, 28); display.print("WATCH");
    display.setTextSize(1);  display.setCursor(8, 52);
    display.print(tokenOk ? "starting..." : "TOKEN NOT SET");
    display.display();
  }

  WiFi.persistent(false);                  // do not rewrite flash on every boot
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(CW_AP_SSID, CW_AP_PASS);

  uint32_t now = millis();
  gotoPhase(PH_RED, now);
  bootAt = now;
  bootHold = true;                         // RED until first poll or timeout
  chirp(now, 80);
}

// --------------------------------------------------------------------- loop
void loop() {
  uint32_t now = millis();

  bool wifiUp = (WiFi.status() == WL_CONNECTED);
  if (wifiUp && !wifiWasUp) {               // reconnect: drop backoff + IP cache
    pollInterval = POLL_OK_MS;
    lastPoll = now - POLL_OK_MS;
    haveServerIp = false;
    connectFails = 0;
  }
  wifiWasUp = wifiUp;

  // Poll before the state decisions so fresh flags apply in this pass.
  if (wifiUp && (int32_t)(now - lastPoll) >= (int32_t)pollInterval) {
    bool ok = pollController();
    lastPoll = millis();                   // measure from completion
    pollInterval = ok ? POLL_OK_MS : min(pollInterval * 2, (uint32_t)POLL_MAX_MS);
    now = millis();
  }

  link = haveOk && (int32_t)(now - lastOk) < (int32_t)LINK_TIMEOUT;
  if (!link) { rAmb = rAcc = rStl = false; rMute = false; }
  bool camLive = link && rCam;

  // Expire the ambulance window 15 s after the last AMB exit (not while an
  // accident survives it).
  if (mode != M_AMB && mode != M_ACC && ambWindowStart &&
      (int32_t)(now - ambLastExit) > 15000) ambWindowStart = 0;

  // Boot hold: RED until the first successful poll or a bounded timeout.
  // Never release it into GREEN while a post-accident RED dwell is pending.
  if (bootHold && mode == M_NORMAL && (int32_t)(accRedDwellUntil - now) <= 0) {
    if (haveOk || (int32_t)(now - bootAt) >= (int32_t)BOOT_HOLD_MS) {
      bootHold = false;
      gotoPhase(PH_GRN, now);
    }
  }

  // Mode selection. Accident (latched) beats ambulance.
  Mode want;
  if (mode == M_ACC && accClearPolls < 3)                       want = M_ACC;
  else if (camLive && rAcc)                                     want = M_ACC;
  else if ((int32_t)(accRedDwellUntil - now) > 0)               want = M_NORMAL;
  else if (ambBlocked)                                          want = M_NORMAL;
  else if (camLive && rAmb)                                     want = M_AMB;
  else if (mode == M_AMB && link && (int32_t)(ambHoldUntil - now) > 0) want = M_AMB;
  else                                                          want = M_NORMAL;
  enterMode(want, now);

  switch (mode) {
    case M_NORMAL:
      if (bootHold) { ph = PH_RED; phStart = now; }
      else          advancePhases(now);
      break;
    case M_AMB:
      ph = PH_GRN;
      if (ambWindowStart && (int32_t)(now - ambWindowStart) > (int32_t)AMB_MAX_MS) {
        ambBlocked = true;
        ambLastExit = now;
        enterMode(M_NORMAL, now);
      }
      break;
    case M_ACC: {
      // Dead-camera escape is keyed to a successful poll, not camera ok.
      uint32_t ref = haveOk ? lastOk : bootAt;
      if ((int32_t)(now - ref) > (int32_t)ACC_ESCAPE_MS) enterMode(M_NORMAL, now);
      break;
    }
  }

  applyLight(now);
  serviceLight(now);
  updateBuzzer(now);
  drawScreen(now);
  yield();
}
