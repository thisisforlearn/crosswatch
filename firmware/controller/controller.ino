// CrossWatch — traffic signal controller (ESP8266)
// Red/green only (no yellow lamp on this build). Failsafe: if the camera
// link is lost the light keeps cycling on its own; an accident hold stays
// latched until the camera explicitly confirms "clear" 3 polls in a row.
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include "config.h"

#define USE_SH1106
#ifdef USE_SH1106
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
#define LINK_TIMEOUT    6000UL
#define POLL_OK_MS       500UL
#define POLL_MAX_MS     4000UL
#define POLL_TIMEOUT_MS  350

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

bool     oledOK = false;
bool     link = false;
bool     ambBlocked = false;
uint8_t  accClearPolls = 0;
uint32_t lastOk = 0, lastPoll = 0, ambHoldUntil = 0, pollInterval = POLL_OK_MS;

bool     rAmb = false, rAcc = false, rStl = false, rMute = false, rCam = true;
String   rPlate = "----", rIp = "";
bool     buzState = false;

uint32_t phaseLen(Phase p) { return p == PH_GRN ? curGreenMs : curRedMs; }
Phase    nextPhase(Phase p) { return p == PH_GRN ? PH_RED : PH_GRN; }
void     gotoPhase(Phase p) { ph = p; phStart = millis(); }

void relay(uint8_t pin, bool on) {
#if RELAY_ACTIVE_LOW && RELAY_OPEN_DRAIN
  if (on) { digitalWrite(pin, LOW); pinMode(pin, OUTPUT); }
  else    { pinMode(pin, INPUT); }
#else
  digitalWrite(pin, on ? RON : ROFF);
#endif
}

// Only touch the pins when the light state actually changes.
int8_t lastLight = -1; // 0=off 1=red 2=green
void setLight(int8_t s) {
  if (s == lastLight) return;
  lastLight = s;
  relay(PIN_RED, s == 1);
  relay(PIN_GRN, s == 2);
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

int secondsLeft(uint32_t now) {
  uint32_t el = now - phStart, len = phaseLen(ph);
  return el >= len ? 0 : (int)((len - el + 999) / 1000);
}

uint32_t clampMsU(uint32_t v, uint32_t lo, uint32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Parse "amb,acc,stl,plate,ip,mute,greenMs,redMs,camOk,accId" in one pass.
bool parseState(const String& p) {
  int st[10], en[10], n = 0;
  int start = 0;
  for (int i = 0; i < (int)p.length() && n < 10; i++) {
    if (p[i] == ',' || i == (int)p.length() - 1) {
      int end = (p[i] == ',') ? i : (int)p.length();
      if (end > start) { st[n] = start; en[n] = end; n++; }
      start = i + 1;
    }
  }
  if (n < 6) return false;
  auto flag = [&](int i) { return i < n && p[st[i]] == '1'; };
  rAmb  = flag(0);
  rAcc  = flag(1);
  rStl  = flag(2);
  rPlate = p.substring(st[3], en[3]);
  rIp   = p.substring(st[4], en[4]);
  rMute = flag(5);
  if (n > 7) {
    uint32_t g = (uint32_t)p.substring(st[6], en[6]).toInt();
    uint32_t r = (uint32_t)p.substring(st[7], en[7]).toInt();
    if (g >= 3000 && g <= 120000) curGreenMs = g;
    if (r >= 3000 && r <= 120000) curRedMs = r;
  }
  if (n > 8) rCam = flag(8);
  if (rAcc) accClearPolls = 0; else if (accClearPolls < 250) accClearPolls++;
  lastOk = millis();
  link = true;
  return true;
}

WiFiClient gClient;
HTTPClient gHttp;
char gUrl[128];

void pollController() {
  if (WiFi.status() != WL_CONNECTED) { pollInterval = min(pollInterval * 2, (uint32_t)POLL_MAX_MS); return; }
  snprintf(gUrl, sizeof(gUrl), "http://%s/api/s?l=%c&t=%d", CW_HOST, lightChar(), secondsLeft(millis()));
  bool ok = false;
  gHttp.setTimeout(POLL_TIMEOUT_MS);
  gHttp.setConnectTimeout(600);
  if (gHttp.begin(gClient, gUrl)) {
    gHttp.addHeader("X-Token", CW_CTL_TOKEN);
    int code = gHttp.GET();
    if (code == 200) ok = parseState(gHttp.getString());
    gHttp.end();
  }
  pollInterval = ok ? POLL_OK_MS : min(pollInterval * 2, (uint32_t)POLL_MAX_MS);
}

void updateBuzzer(uint32_t now) {
  bool on = false;
  bool effAcc = (mode == M_ACC) || (link && rAcc);
  if (!rMute) {
    if (effAcc)         on = (now % 400) < 200;
    else if (link && rStl) { uint32_t t = now % 4200; on = (t < 600) || (t >= 900 && t < 1500) || (t >= 1800 && t < 2400); }
    else if (link && rAmb) { uint32_t t = now % 1600; on = (t < 120) || (t >= 240 && t < 360); }
  }
  buz(on);
}

int lastDrawSec = -1, lastDrawMode = -1, lastDrawLink = -1, lastDrawBlink = -1;
String lastDrawPlate = "", lastDrawIp = "";

void drawScreen(uint32_t now) {
  if (!oledOK) return;
  int sl = (mode == M_NORMAL) ? secondsLeft(now) : -1;
  int blink = (link && rStl) ? (int)((now / 400) % 2) : 0;
  if (sl == lastDrawSec && (int)mode == lastDrawMode && (link ? 1 : 0) == lastDrawLink &&
      blink == lastDrawBlink && rPlate == lastDrawPlate && rIp == lastDrawIp) return;
  lastDrawSec = sl; lastDrawMode = (int)mode; lastDrawLink = link ? 1 : 0;
  lastDrawBlink = blink; lastDrawPlate = rPlate; lastDrawIp = rIp;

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
  if (link && rStl)            { display.print("STOLEN: "); display.print(rPlate); }
  else if (link && rIp.length() > 3) display.print(rIp);
  else                         display.print("waiting for camera...");

  display.invertDisplay(link && rStl && blink);
  display.display();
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

  link = lastOk && (now - lastOk) < LINK_TIMEOUT;
  if (!link) { rAmb = rAcc = rStl = false; }

  // Mode selection. Accident (latched) beats ambulance.
  Mode want;
  if (mode == M_ACC && accClearPolls < 3)      want = M_ACC;          // latched until 3 clear polls
  else if (link && rAcc)                        want = M_ACC;
  else if (ambBlocked)                          want = M_NORMAL;
  else if (link && rAmb)                        want = M_AMB;
  else                                          want = M_NORMAL;

  if (link && rAmb) ambHoldUntil = now + AMB_HOLD_MS;
  bool ambFresh = (int32_t)(ambHoldUntil - now) > 0;
  if (want == M_NORMAL && ambFresh && !ambBlocked && mode == M_AMB) want = M_AMB; // ride out the hold tail

  if (want != mode) {
    modeStart = now;
    if (want == M_AMB) gotoPhase(PH_GRN);
    else               gotoPhase(PH_RED);   // AMB and ACC both exit via RED (no yellow on this build)
    mode = want;
  }

  switch (mode) {
    case M_NORMAL: {
      // Drift-free advance: keep the overshoot instead of resetting the clock.
      while (now - phStart >= phaseLen(ph)) { phStart += phaseLen(ph); ph = nextPhase(ph); }
      setLight(ph == PH_RED ? 1 : 2);
      break;
    }
    case M_AMB: {
      ph = PH_GRN;
      if (now - modeStart > AMB_MAX_MS) { ambBlocked = true; gotoPhase(PH_RED); mode = M_NORMAL; modeStart = now; }
      else setLight(2);
      break;
    }
    case M_ACC:
      setLight(((now / 500) % 2) ? 1 : 0);   // red blink on edges only (setLight dedupes)
      break;
  }
  if (!rAmb) ambBlocked = false;

  updateBuzzer(now);

  if (now - lastPoll >= pollInterval) {
    lastPoll = now;
    pollController();
    now = millis();
  }

  drawScreen(now);
  yield();
}
