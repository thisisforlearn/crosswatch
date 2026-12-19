// CrossWatch — traffic signal controller (ESP8266)
// Red/green only (no yellow lamp on this build). Failsafe: if the camera
// link is lost the light keeps cycling on its own; an accident hold stays
// latched on steady red until the camera confirms "clear" 3 polls in a row
// (or 120 s with no successful poll at all — dead-camera escape).
#include <ESP8266WiFi.h>
#include <WiFiClient.h>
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

#define RELAY_ACTIVE_LOW 1
#define RELAY_OPEN_DRAIN 1
#define BUZZER_ACTIVE    1

#define DEF_GREEN_MS   15000UL
#define DEF_RED_MS     15000UL
#define AMB_HOLD_MS     5000UL
#define AMB_MAX_MS     60000UL
#define ACC_ESCAPE_MS 120000UL
#define LINK_TIMEOUT    6000UL
#define POLL_OK_MS       500UL
#define POLL_MAX_MS     4000UL
#define POLL_CONN_MS     400
#define POLL_HDR_MS        500
#define POLL_READ_MS     350
#define POLL_TOTAL_MS    900
#define RESP_MAX         512

#if RELAY_ACTIVE_LOW
  #define RON  LOW
  #define ROFF HIGH
#else
  #define RON  HIGH
  #define ROFF LOW
#endif

enum Phase { PH_GRN, PH_RED };
enum Mode  { M_NORMAL, M_AMB, M_ACC };

Phase    ph = PH_GRN;
Mode     mode = M_NORMAL;
uint32_t phStart = 0;
uint32_t modeStart = 0;
uint32_t curGreenMs = DEF_GREEN_MS, curRedMs = DEF_RED_MS;
uint32_t pendGreenMs = DEF_GREEN_MS, pendRedMs = DEF_RED_MS;

bool     oledOK = false;
bool     link = false;
bool     haveOk = false;
bool     ambBlocked = false;
uint8_t  accClearPolls = 0, ambClearPolls = 0;
uint32_t lastOk = 0, lastPoll = 0, ambHoldUntil = 0, pollInterval = POLL_OK_MS;
uint32_t accRedDwellUntil = 0;
uint32_t lastCamOkAt = 0, ambWindowStart = 0, ambLastExit = 0;
bool ambSurviveAcc = false;

bool     rAmb = false, rAcc = false, rStl = false, rMute = false, rCam = true;
String   rPlate = "----", rIp = "";
bool     buzState = false;

uint32_t phaseLen(Phase p) { return p == PH_GRN ? curGreenMs : curRedMs; }
Phase    nextPhase(Phase p) { return p == PH_GRN ? PH_RED : PH_GRN; }
void     gotoPhase(Phase p) {
  ph = p; phStart = millis();
  curGreenMs = pendGreenMs; curRedMs = pendRedMs;   // commit pending timings at boundaries only
}

void relay(uint8_t pin, bool on) {
#if RELAY_ACTIVE_LOW && RELAY_OPEN_DRAIN
  if (on) { digitalWrite(pin, LOW); pinMode(pin, OUTPUT); }
  else    { pinMode(pin, INPUT); }   // relies on relay-board pull-up (see config.h.example)
#else
  digitalWrite(pin, on ? RON : ROFF);
  pinMode(pin, OUTPUT);
#endif
}

// Only touch the pins when the light state actually changes, and always turn
// the outgoing lamp off before turning the incoming one on (relay lag).
int8_t lastLight = -1; // 0=off 1=red 2=green
void setLight(int8_t s) {
  if (s == lastLight) return;
  lastLight = s;
  // Break-before-make: 10 ms dead time for mechanical relay release.
  if (s == 1)      { relay(PIN_GRN, false); delay(10); relay(PIN_RED, true); }
  else if (s == 2) { relay(PIN_RED, false); delay(10); relay(PIN_GRN, true); }
  else             { relay(PIN_RED, false); relay(PIN_GRN, false); }
}

void advancePhases(uint32_t now) {
  if (mode != M_NORMAL) return;
  while (now - phStart >= phaseLen(ph)) {
    phStart += phaseLen(ph);       // drift-free: keep the overshoot
    ph = nextPhase(ph);
    curGreenMs = pendGreenMs; curRedMs = pendRedMs;
  }
}

void buz(bool on) {
  if (on == buzState) return;
  buzState = on;
#if BUZZER_ACTIVE
  digitalWrite(PIN_BUZ, on ? HIGH : LOW);
#else
  if (on) tone(PIN_BUZ, 2200); else noTone(PIN_BUZ);
#endif
}
void chirp(int ms) { buz(true); delay(ms); buz(false); }

char lightChar() {
  if (mode == M_ACC) return 'A';
  return ph == PH_GRN ? 'G' : 'R';
}
int secondsLeft(uint32_t now);
int reportedSeconds(uint32_t now) { return mode == M_NORMAL ? secondsLeft(now) : 0; }
int secondsLeft(uint32_t now) {
  uint32_t el = now - phStart, len = phaseLen(ph);
  return el >= len ? 0 : (int)((len - el + 999) / 1000);
}

// Parse "amb,acc,stl,plate,ip,mute,greenMs,redMs,camOk,accId" (10 fields,
// empty fields preserved). Atomic: nothing is committed unless the whole
// payload validates. Flags must be exactly "0" or "1".
bool parseFieldUint(const char* p, int st, int en, uint32_t& out) {
  if (en <= st) return false;
  uint32_t v = 0;
  for (int i = st; i < en; i++) {
    if (p[i] < '0' || p[i] > '9') return false;
    if (v > 400000000UL) { /* saturate below */ }
    else v = v * 10 + (uint32_t)(p[i] - '0');
  }
  out = v; return true;
}

bool parseState(const char* p, int len) {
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
  bool fl[9];
  const int flagIdx[6] = {0, 1, 2, 5, 8, 0};
  for (int k = 0; k < 5; k++) {
    int i = flagIdx[k];
    int flen = en[i] - st[i];
    if (flen != 1 || (p[st[i]] != '0' && p[st[i]] != '1')) return false;
    fl[k] = p[st[i]] == '1';
  }
  uint32_t gMs, rMs;
  if (!parseFieldUint(p, st[6], en[6], gMs) || gMs < 3000 || gMs > 120000) return false;
  if (!parseFieldUint(p, st[7], en[7], rMs) || rMs < 3000 || rMs > 120000) return false;
  uint32_t accIdV = 0;
  // accId is advisory only — never let a blank/oversized accId kill the poll.
  (void)parseFieldUint(p, st[9], en[9], accIdV);

  // Commit.
  rAmb = fl[0]; rAcc = fl[1]; rStl = fl[2]; rMute = fl[3]; rCam = fl[4];
  // ESP8266 String has no (ptr,len) constructor — copy via a small stack buffer.
  char tmp[32];
  auto assignField = [&](String& dst, int s0, int e0) {
    int tl = e0 - s0;
    if (tl < 0 || tl >= (int)sizeof(tmp)) return;
    if ((int)dst.length() == tl && memcmp(dst.c_str(), p + s0, tl) == 0) return;
    memcpy(tmp, p + s0, tl); tmp[tl] = 0; dst = tmp;
  };
  assignField(rPlate, st[3], en[3]);
  assignField(rIp, st[4], en[4]);
  pendGreenMs = gMs; pendRedMs = rMs;
  if (rAmb) ambClearPolls = 0; else if (ambClearPolls < 250) ambClearPolls++;
  if (ambClearPolls >= 3) ambBlocked = false;   // window reset is owned by the loop's 15s rule
  if (rCam) {
    lastCamOkAt = millis();
    if (rAcc) accClearPolls = 0; else if (accClearPolls < 250) accClearPolls++;
    if (rAmb) ambHoldUntil = millis() + AMB_HOLD_MS;
  }
  lastOk = millis(); haveOk = true; link = true;
  return true;
}

WiFiClient gClient;
char gUrl[128];
char gReq[192];
char respBuf[RESP_MAX + 1];

bool pollController() {
  if (WiFi.status() != WL_CONNECTED) return false;
  int urlLen = snprintf(gUrl, sizeof(gUrl), "http://%s/api/s?l=%c&t=%d", CW_HOST, lightChar(), reportedSeconds(millis()));
  if (urlLen < 0 || urlLen >= (int)sizeof(gUrl)) { Serial.println("CW: poll URL truncated"); return false; }
  uint32_t t0 = millis();
  IPAddress serverIp;
  if (!WiFi.hostByName(CW_HOST, serverIp)) return false;
  gClient.setTimeout(POLL_CONN_MS);
  if (!gClient.connect(serverIp, 80)) { gClient.stop(); return false; }   // timeout set via setTimeout() above (no 3-arg overload on ESP8266 core)
  int pathLen = snprintf(gReq, sizeof(gReq),
      "GET /api/s?l=%c&t=%d HTTP/1.1\r\nHost: %s\r\nX-Token: %s\r\nConnection: close\r\n\r\n",
      lightChar(), reportedSeconds(millis()), CW_HOST, CW_CTL_TOKEN);
  if (pathLen < 0 || pathLen >= (int)sizeof(gReq) || millis() - t0 > POLL_TOTAL_MS) { gClient.stop(); return false; }
  gClient.write((const uint8_t*)gReq, pathLen);
  // Headers, byte-sliced under the total deadline.
  char hdr[256]; int hl = 0;
  uint32_t hdrDeadline = t0 + POLL_HDR_MS;
  while (millis() < hdrDeadline && hl < (int)sizeof(hdr) - 1) {
    if (gClient.available() > 0) {
      int c = gClient.read();
      if (c < 0) break;
      hdr[hl++] = (char)c;
      if (hl >= 4 && memcmp(hdr + hl - 4, "\r\n\r\n", 4) == 0) break;
    } else delay(1);
  }
  hdr[hl] = 0;
  int status = 0;
  sscanf(hdr, "HTTP/%*s %d", &status);
  if (status != 200) { gClient.stop(); return false; }
  int contentLen = -1;
  const char* cl = strcasestr(hdr, "Content-Length:");
  if (cl) contentLen = atoi(cl + 15);
  // Body: content-length bounded, else until EOF, always deadline-bounded.
  int got = 0;
  while (millis() - t0 < POLL_TOTAL_MS) {
    if (contentLen >= 0 && got >= contentLen) break;
    if (got >= RESP_MAX) { got = -1; break; }
    int avail = gClient.available();
    if (avail > 0) {
      int want = avail < 32 ? avail : 32;
      if (contentLen >= 0 && want > contentLen - got) want = contentLen - got;
      int rd = gClient.readBytes(respBuf + got, want);
      if (rd <= 0) break;
      got += rd;
    } else {
      if (!gClient.connected()) break;
      delay(1);
    }
  }
  gClient.stop();
  if (got <= 0) return false;
  if (contentLen >= 0 && got < contentLen) return false;
  return parseState(respBuf, got);
}

void updateBuzzer(uint32_t now) {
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

int lastDrawSec = -1, lastDrawMode = -1, lastDrawLink = -1, lastDrawBlink = -1, lastDrawCam = -1, lastDrawStl = -1;
String lastDrawPlate = "", lastDrawIp = "";

void drawScreen(uint32_t now) {
  if (!oledOK) return;
  int sl = (mode == M_NORMAL) ? secondsLeft(now) : -1;
  int blink = (link && rCam && rStl) ? (int)((now / 400) % 2) : 0;
  if (sl == lastDrawSec && (int)mode == lastDrawMode && (link ? 1 : 0) == lastDrawLink &&
      blink == lastDrawBlink && (rCam ? 1 : 0) == lastDrawCam && (rStl ? 1 : 0) == lastDrawStl &&
      rPlate == lastDrawPlate && rIp == lastDrawIp) return;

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
    int w = (int)(122UL * (now - phStart) / phaseLen(ph));
    if (w > 122) w = 122;
    if (w < 0) w = 0;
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
  if (link && rCam && rStl)          { display.print("STOLEN: "); display.print(rPlate); }
  else if (link && !rCam)            display.print("CAMERA OFFLINE");
  else if (link && rIp.length() > 3) display.print(rIp);
  else                               display.print("waiting for camera...");

  display.invertDisplay(link && rCam && rStl && blink);
  display.display();

  // Commit redraw cache only after the frame actually went out.
  lastDrawSec = sl; lastDrawMode = (int)mode; lastDrawLink = link ? 1 : 0;
  lastDrawBlink = blink; lastDrawCam = rCam ? 1 : 0; lastDrawStl = rStl ? 1 : 0; lastDrawPlate = rPlate; lastDrawIp = rIp;
}

void setup() {
  Serial.begin(115200);
  lastLight = -1;
  setLight(0);
  pinMode(PIN_BUZ, OUTPUT); digitalWrite(PIN_BUZ, LOW);

  Wire.begin(D2, D1);
  oledOK = OLED_BEGIN();
  if (oledOK) {
    display.clearDisplay(); display.setTextColor(OLED_WHITE);
    display.setTextSize(2); display.setCursor(8, 8);  display.print("CROSS");
    display.setCursor(8, 28); display.print("WATCH");
    display.setTextSize(1);  display.setCursor(8, 52); display.print("starting...");
    display.display();
  }

  setLight(1); delay(250);
  setLight(2); delay(250);
  setLight(1); delay(250);
  chirp(120);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(CW_AP_SSID, CW_AP_PASS);

  gotoPhase(PH_GRN);
}

void loop() {
  uint32_t now = millis();

  link = haveOk && (now - lastOk) < LINK_TIMEOUT;
  if (!link) { rAmb = rAcc = rStl = false; rMute = false; }
  bool camLive = link && rCam;

  // Mode selection. Accident (latched) beats ambulance.
  Mode want;
  if (mode == M_ACC && accClearPolls < 3)                       want = M_ACC;
  else if (camLive && rAcc)                                     want = M_ACC;
  else if ((int32_t)(accRedDwellUntil - now) > 0)               want = M_NORMAL;
  else if (ambBlocked)                                          want = M_NORMAL;
  else if (camLive && rAmb)                                     want = M_AMB;
  else if (mode == M_AMB && link && (int32_t)(ambHoldUntil - now) > 0) want = M_AMB;
  else                                                          want = M_NORMAL;

  if (want != mode) {
    if (mode == M_AMB && want == M_ACC) ambSurviveAcc = true;
    if (mode == M_AMB && want != M_AMB) ambLastExit = now;
    if (want == M_AMB && mode != M_AMB) {
      if (!ambWindowStart || (now - ambLastExit > 15000 && !ambSurviveAcc)) ambWindowStart = now;
      ambSurviveAcc = false;
    }
    if (mode == M_ACC && want == M_AMB) {           // never jump accident -> green directly
      want = M_NORMAL;
      accRedDwellUntil = now + 3000;
    }
    if (mode == M_ACC && want == M_NORMAL) accRedDwellUntil = now + 3000;
    modeStart = now;
    mode = want;
    if (want == M_AMB) { gotoPhase(PH_GRN); setLight(2); }
    else               { gotoPhase(PH_RED); setLight(1); }
  }

  switch (mode) {
    case M_NORMAL:
      advancePhases(now);
      setLight(ph == PH_RED ? 1 : 2);
      break;
    case M_AMB:
      ph = PH_GRN;
      if (ambWindowStart && now - ambWindowStart > AMB_MAX_MS) {
        ambBlocked = true; ambLastExit = now;
        mode = M_NORMAL; modeStart = now;
        gotoPhase(PH_RED); setLight(1);           // drive the pins in the same branch
      } else setLight(2);
      break;
    case M_ACC: {
      uint32_t camDeadSince = lastCamOkAt ? lastCamOkAt : lastOk;
      if (haveOk && camDeadSince && now - camDeadSince > ACC_ESCAPE_MS) {
        // Camera silent too long: drop the latch, fail-safe cycle via RED dwell.
        mode = M_NORMAL; modeStart = now;
        accRedDwellUntil = now + 3000;
        gotoPhase(PH_RED); setLight(1);
      } else setLight(1);                            // steady red while latched
      break;
    }
  }

  updateBuzzer(now);

  if (now - lastPoll >= pollInterval && WiFi.status() == WL_CONNECTED) {
    bool ok = pollController();
    lastPoll = millis();                            // measure from completion
    pollInterval = ok ? POLL_OK_MS : min(pollInterval * 2, (uint32_t)POLL_MAX_MS);
    now = millis();
    advancePhases(now);                             // re-advance if a boundary crossed mid-poll
    if (mode == M_NORMAL) setLight(ph == PH_RED ? 1 : 2);
  }

  drawScreen(now);
  yield();
}
