


















#include "esp_camera.h"
#include "img_converters.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <time.h>
#include "page.h"
#include "config.h"
#include <cctype>
#include <cmath>
#include <cstring>


const char* STA_SSID  = CW_STA_SSID;
const char* STA_PASS  = CW_STA_PASS;
const char* AP_SSID   = CW_AP_SSID;
const char* AP_PASS   = CW_AP_PASS;
const char* ADMIN_PIN = CW_ADMIN_PIN;                

#define CAM_VFLIP   0        
#define CAM_HMIRROR 0        
#define JPEG_QUALITY 70      
#define CAM_FRAME FRAMESIZE_VGA  
#define ACC_COOLDOWN_MS 8000 
#define AMB_HOLD_MS     4000 
#define FUZZY_MATCH        0 
                             
#define CONFIRM_READS      2 
#define PLATE_COOLDOWN_MS 30000 
#define FLAG_MS        15000 


#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM  0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM   35
#define Y8_GPIO_NUM   34
#define Y7_GPIO_NUM   39
#define Y6_GPIO_NUM   36
#define Y5_GPIO_NUM   21
#define Y4_GPIO_NUM   19
#define Y3_GPIO_NUM   18
#define Y2_GPIO_NUM    5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM  23
#define PCLK_GPIO_NUM  22


WebServer   server(80);
Preferences prefs;
SemaphoreHandle_t mux;

uint8_t *lastJpg, *accJpg, *sendBuf;
const size_t JPG_CAP = 120 * 1024;
size_t lastLen = 0, accLen = 0;
volatile float fps = 0;


volatile bool accident = false;
uint32_t accId = 0, accAt = 0, accCool = 0, nAcc = 0, nAmb = 0, nStl = 0;
char accWhy[48] = "";
uint32_t ambUntil = 0;
char stlPlate[24] = "----"; uint32_t stlUntil = 0, stlId = 0;
char vioPlate[24] = "----", vioMsg[48] = ""; uint32_t vioUntil = 0, vioId = 0, nVio = 0;
bool mute = false;


String stolenCsv = "", regCsv = "", pucCsv = "";
String seen[6]; uint8_t seenFlags[6] = {0}; int seenN = 0;
struct Sight { char p[24]; uint8_t n; uint32_t last, flagStl, flagVio, lastCount; };
Sight sg[8];


char locName[44] = ""; float locLat = 0, locLon = 0; bool hasLoc = false;


struct Evt { char t[12]; char m[60]; };
Evt ev[32]; int evN = 0;


String ctlLight = ""; int ctlLeft = 0; uint32_t ctlSeen = 0;
bool camOk = false;
uint32_t setGreenMs = 15000, setRedMs = 15000, setAmbCapMs = 45000;
uint32_t ambStartAt = 0, pinFails = 0, pinLockUntil = 0;
bool ambBlocked = false;
int demVeh = 0, demMov = 0, demStop = 0, demWait = 0; uint32_t demAt = 0;
bool secretsOk = true, apSecretOk = true, ntpStarted = false, mdnsStarted = false;
volatile uint32_t lastFrameAt = 0;
uint32_t lastAmbHitAt = 0, ambBlockedAt = 0;
int jpegQ = 20;
struct IpFail { char ip[16]; uint8_t fails; uint32_t lockUntil; };
IpFail ipFails[8]; int ipFailNext = 0;
bool deadlineActive(uint32_t deadline, uint32_t now) { return deadline != 0 && (int32_t)(deadline - now) > 0; }
bool secretEq(const String& a, const char* b) {
  if (!b || !b[0] || a.length() != strlen(b)) return false;
  uint8_t d = 0;
  for (size_t i = 0; i < a.length(); i++) d |= (uint8_t)(a[i] ^ b[i]);
  return d == 0;
}


void* bigAlloc(size_t n) { void* p = psramFound() ? ps_malloc(n) : malloc(n); if (p) memset(p, 0, n); return p; }

void nowStr(char* out, size_t n) {
  struct tm ti;
  if (getLocalTime(&ti, 0)) strftime(out, n, "%H:%M:%S", &ti);
  else snprintf(out, n, "T+%lus", (unsigned long)(millis() / 1000));
}
void logEvent(const String& m) {
  char t[12]; nowStr(t, sizeof(t));
  Evt& e = ev[evN % 32];
  strlcpy(e.t, t, sizeof(e.t)); strlcpy(e.m, m.c_str(), sizeof(e.m));
  evN++;
  Serial.printf("[%s] %s\n", t, m.c_str());
}


String normPlate(const String& s) {
  String o; o.reserve(s.length());
  for (unsigned i = 0; i < s.length(); i++) { char c = s[i]; if (isalnum((unsigned char)c)) o += (char)toupper((unsigned char)c); }
  return (o.length() >= 4 && o.length() <= 23) ? o : String("");
}

bool near1(const String& a, const String& b) {
  if (a.length() != b.length()) return false;
  int d = 0;
  for (unsigned i = 0; i < a.length(); i++) if (a[i] != b[i] && ++d > 1) return false;
  return true;
}
bool tokenEq(const char* base, int st, int en, const String& p) {
  return (en - st) == (int)p.length() && memcmp(base + st, p.c_str(), en - st) == 0;
}
bool listHas(const String& csv, const String& p) {
  const char* b = csv.c_str(); int len = csv.length(), st = 0;
  while (st <= len) {
    int en = st;
    while (en < len && b[en] != ',') en++;
    if (en > st) {
      if (tokenEq(b, st, en, p)) return true;
      if (en - st == 4 && p.length() > 4 && memcmp(b + st, p.c_str() + p.length() - 4, 4) == 0) return true;  // legacy last-4 (reg/PUC only; stolen is exact-only)
      if (FUZZY_MATCH) { String x = csv.substring(st, en); if (near1(x, p)) return true; }
    }
    st = en + 1;
  }
  return false;
}
bool listHasExactOnly(const String& csv, const String& p) {
  const char* b = csv.c_str(); int len = csv.length(), st = 0;
  while (st <= len) {
    int en = st;
    while (en < len && b[en] != ',') en++;
    if (en > st && tokenEq(b, st, en, p)) return true;
    st = en + 1;
  }
  return false;
}
bool listHasExact(const String& csv, const String& p) { return ("," + csv + ",").indexOf("," + p + ",") >= 0; }
String* listRef(const String& t, const char** key) {
  if (t == "stolen") { *key = "stolen"; return &stolenCsv; }
  if (t == "reg")    { *key = "reg";    return &regCsv; }
  if (t == "puc")    { *key = "puc";    return &pucCsv; }
  return nullptr;
}

String ipStr() { return WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("AP 192.168.4.1"); }
bool ambNow() { return deadlineActive(ambUntil, millis()); }
void appendEscaped(String& out, const char* s) {
  if (!s) return;
  for (const char* c = s; *c; c++) {
    char ch = *c;
    if (ch == '"') out += "\\\"";
    else if (ch == '\\') out += "\\\\";
    else if (ch == '\n') out += "\\n";
    else if (ch == '\r') out += "\\r";
    else if (ch == '\t') out += "\\t";
    else if ((unsigned char)ch < 32) { char bf[8]; snprintf(bf, sizeof(bf), "\\u%04x", ch); out += bf; }
    else out += ch;
  }
}
void appendEscaped(String& out, const String& s) { appendEscaped(out, s.c_str()); }
uint32_t clampMs(uint32_t v, uint32_t lo, uint32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }
bool demandFresh(uint32_t now) { return demAt && (now - demAt) < 6000; }
uint32_t dynGreenMs(uint32_t now) {
  uint32_t g = setGreenMs;
  if (demandFresh(now) && demMov > 0) g += (uint32_t)demMov * 3000UL;
  return clampMs(g, 3000, 120000);
}
uint32_t dynRedMs(uint32_t now) {
  uint32_t r = setRedMs;
  if (demandFresh(now) && (demStop >= 4 || demWait >= 25)) r /= 2;
  if (demandFresh(now) && demWait >= 40 && r > 5000) r = 5000;
  return clampMs(r, 3000, 120000);
}
void saveCounters() {
  bool ok = true;
  ok &= prefs.putUInt("nacc", nAcc); ok &= prefs.putUInt("namb", nAmb);
  ok &= prefs.putUInt("nstl", nStl); ok &= prefs.putUInt("nvio", nVio);
  ok &= prefs.putUInt("accid", accId); ok &= prefs.putUInt("stlid", stlId); ok &= prefs.putUInt("vioid", vioId);
  if (!ok) Serial.println("WARNING: counter persistence failed (NVS full?)");
}

void raiseAccident(const char* why) {
  if (accident) return;
  strlcpy(accWhy, why, sizeof(accWhy));
  accLen = 0;
  bool fresh = lastFrameAt && (millis() - lastFrameAt) <= 5000;
  if (mux && lastJpg && accJpg && fresh) {
    xSemaphoreTake(mux, portMAX_DELAY);
    if (lastLen && lastLen <= JPG_CAP) { memcpy(accJpg, lastJpg, lastLen); accLen = lastLen; }
    xSemaphoreGive(mux);
  }
  accident = true; accId++; nAcc++; accAt = millis(); saveCounters();
  logEvent(String("ACCIDENT: ") + why);
}



bool storeFrame(camera_fb_t* fb) {
  if (!fb || !fb->buf || fb->len == 0 || !lastJpg) return false;
  if (fb->format == PIXFORMAT_JPEG) {
    if (fb->len > JPG_CAP) {
      sensor_t* sn = esp_camera_sensor_get();
      if (sn && sn->set_quality && jpegQ < 63) { jpegQ += 8; sn->set_quality(sn, jpegQ); Serial.print("native JPEG oversize — quality stepped to "); Serial.println(jpegQ); }
      return false;
    }
    if (mux) xSemaphoreTake(mux, portMAX_DELAY);
    memcpy(lastJpg, fb->buf, fb->len); lastLen = fb->len; lastFrameAt = millis();
    if (mux) xSemaphoreGive(mux);
    return true;
  }
  const int qualities[] = {JPEG_QUALITY, 40, 25};
  for (size_t q = 0; q < 3; q++) {
    uint8_t* jpgBuf = nullptr; size_t jpgLen = 0;
    bool encoded = fmt2jpg(fb->buf, fb->len, fb->width, fb->height, fb->format, qualities[q], &jpgBuf, &jpgLen);
    bool fits = encoded && jpgBuf && jpgLen > 0 && jpgLen <= JPG_CAP;
    if (fits) {
      if (mux) xSemaphoreTake(mux, portMAX_DELAY);
      memcpy(lastJpg, jpgBuf, jpgLen); lastLen = jpgLen; lastFrameAt = millis();
      if (mux) xSemaphoreGive(mux);
    }
    if (jpgBuf) free(jpgBuf);
    if (fits) return true;
  }
  return false;
}

void camTask(void*) {
  uint32_t t0 = millis(), lastEnc = 0, lastFailLog = 0; int n = 0;
  for (;;) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
      if (millis() - lastFailLog > 10000) { lastFailLog = millis(); Serial.println("camera fb_get failed (stale frame kept)"); }
      vTaskDelay(pdMS_TO_TICKS(50)); continue;
    }
    uint32_t now = millis();
    if (now - lastEnc >= 100) {
      lastEnc = now;
      if (storeFrame(fb)) { if (++n >= 10) { fps = n * 1000.0f / (now - t0); n = 0; t0 = now; } }
      else if (now - lastFailLog > 10000) { lastFailLog = now; Serial.println("frame encode/store failed (stale frame kept)"); }
    }
    esp_camera_fb_return(fb);
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

bool initCamera() {
  struct Attempt { pixformat_t fmt; framesize_t size; const char* label; };
  const Attempt attempts[] = {
    {PIXFORMAT_JPEG, FRAMESIZE_VGA, "JPEG VGA (native)"},
    {PIXFORMAT_JPEG, FRAMESIZE_QVGA, "JPEG QVGA (native)"},
    {PIXFORMAT_RGB565, CAM_FRAME, "RGB565"},
    {PIXFORMAT_GRAYSCALE, CAM_FRAME, "grayscale"},
  };
  for (size_t k = 0; k < sizeof(attempts) / sizeof(attempts[0]); k++) {
    camera_config_t c = {};
    c.ledc_channel = LEDC_CHANNEL_0; c.ledc_timer = LEDC_TIMER_0;
    c.pin_d0 = Y2_GPIO_NUM; c.pin_d1 = Y3_GPIO_NUM; c.pin_d2 = Y4_GPIO_NUM; c.pin_d3 = Y5_GPIO_NUM;
    c.pin_d4 = Y6_GPIO_NUM; c.pin_d5 = Y7_GPIO_NUM; c.pin_d6 = Y8_GPIO_NUM; c.pin_d7 = Y9_GPIO_NUM;
    c.pin_xclk = XCLK_GPIO_NUM; c.pin_pclk = PCLK_GPIO_NUM; c.pin_vsync = VSYNC_GPIO_NUM; c.pin_href = HREF_GPIO_NUM;
    c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
    c.pin_pwdn = PWDN_GPIO_NUM; c.pin_reset = RESET_GPIO_NUM;
    c.xclk_freq_hz = 20000000;
    c.jpeg_quality = 20;   // only used by native PIXFORMAT_JPEG attempts (lower = smaller)
    c.pixel_format = attempts[k].fmt;
    c.frame_size = attempts[k].size;
    c.fb_count = 2;
    c.fb_location = CAMERA_FB_IN_PSRAM;
    c.grab_mode = CAMERA_GRAB_LATEST;
    if (esp_camera_init(&c) == ESP_OK) {
      sensor_t* s = esp_camera_sensor_get();
      if (s) { s->set_vflip(s, CAM_VFLIP); s->set_hmirror(s, CAM_HMIRROR); }
      else Serial.println("WARNING: camera sensor handle null (settings skipped)");
      Serial.print("Camera: "); Serial.println(attempts[k].label);
      camOk = true;
      return true;
    }
    esp_camera_deinit();
  }
  return false;
}


IpFail* failFind(const String& ip) {
  for (int i = 0; i < 8; i++) if (ipFails[i].ip[0] && ip.equals(ipFails[i].ip)) return &ipFails[i];
  return nullptr;
}
IpFail* failSlot(const String& ip) {
  uint32_t now = millis();
  IpFail* f = failFind(ip);
  if (f) return f;
  for (int i = 0; i < 8; i++) if (!ipFails[i].ip[0]) { f = &ipFails[i]; break; }
  if (!f) for (int k = 0; k < 8; k++) { int i = (ipFailNext + k) % 8; if (!deadlineActive(ipFails[i].lockUntil, now)) { f = &ipFails[i]; ipFailNext = (i + 1) % 8; break; } }
  if (!f) return nullptr;
  memset(f, 0, sizeof(*f));
  strlcpy(f->ip, ip.c_str(), sizeof(f->ip));
  return f;
}
bool ipLocked(const String& ip) {
  IpFail* f = failFind(ip);
  return f && deadlineActive(f->lockUntil, millis());
}
void failRecord(const String& ip) {
  IpFail* f = failSlot(ip);
  if (f && ++f->fails >= 5) { f->lockUntil = millis() + 60000; f->fails = 0; }
}
void failReset(const String& ip) {
  IpFail* f = failFind(ip);
  if (f) f->fails = 0;
}
bool pinOkNoCount() {
  if (!secretsOk) return false;
  String ip = server.client().remoteIP().toString();
  if (ipLocked(ip)) return false;
  String hdr = server.header("X-Pin");
  if (!hdr.length()) return false;
  if (secretEq(hdr, CW_ADMIN_PIN)) { failReset(ip); return true; }
  failRecord(ip);
  return false;
}
bool authed() {
  if (!secretsOk) { server.send(503, "text/plain", "secrets not configured"); return false; }
  String ip = server.client().remoteIP().toString();
  if (ipLocked(ip)) { server.send(429, "text/plain", "too many tries"); return false; }
  String hdr = server.header("X-Pin");
  if (!hdr.length()) { server.send(401, "text/plain", "pin required"); return false; }
  if (secretEq(hdr, CW_ADMIN_PIN)) { failReset(ip); return true; }
  failRecord(ip);
  if (ipLocked(ip)) { server.send(429, "text/plain", "locked, try later"); return false; }
  server.send(403, "text/plain", "bad pin"); return false;
}
bool ctlAuthed() {
  if (!secretsOk) { server.send(503, "text/plain", "secrets not configured"); return false; }
  String ip = server.client().remoteIP().toString();
  if (ipLocked(ip)) { server.send(401, "text/plain", "unauthorized"); return false; }
  String hdr = server.header("X-Token");
  if (hdr.length() && secretEq(hdr, CW_CTL_TOKEN)) { failReset(ip); return true; }
  if (hdr.length()) failRecord(ip);
  server.send(401, "text/plain", "unauthorized");
  return false;
}
void noCache() { server.sendHeader("Cache-Control", "no-store"); }

void sendJpeg(uint8_t* src, size_t& lenRef) {
  if (!camOk || !mux) { server.send(503, "text/plain", "camera offline"); return; }
  if (src == lastJpg && lastFrameAt && millis() - lastFrameAt > 10000) { server.send(503, "text/plain", "stale frame"); return; }
  xSemaphoreTake(mux, portMAX_DELAY);
  size_t len = lenRef;
  bool copied = src && sendBuf && len > 0 && len <= JPG_CAP;
  if (copied) memcpy(sendBuf, src, len);
  xSemaphoreGive(mux);
  if (!len) { server.send(404, "text/plain", "no image"); return; }
  if (!copied) { server.send(500, "text/plain", "frame buffer unavailable"); return; }
  noCache();
  server.setContentLength(len);
  server.send(200, "image/jpeg", "");
  server.client().write(sendBuf, len);
}
void hCapture()  { if (!pinOkNoCount()) { server.send(401, "text/plain", "pin required"); return; } sendJpeg(lastJpg, lastLen); }
void hEvidence() { if (!pinOkNoCount()) { server.send(401, "text/plain", "pin required"); return; } sendJpeg(accJpg, accLen); }

String buildState() {
  uint32_t now = millis();
  bool stl = deadlineActive(stlUntil, now), ctlOn = ctlSeen && (now - ctlSeen) < 4000;
  uint32_t frameAge = lastFrameAt ? (now - lastFrameAt) / 1000 : 9999;
  String j; j.reserve(4096);
  j += "{\"up\":" + String(now / 1000);
  j += ",\"cam\":" + String(camOk ? 1 : 0) + ",\"frameAge\":" + String(frameAge) + ",\"stale\":" + String(camOk && frameAge > 10 ? 1 : 0);
  j += ",\"acc\":" + String(accident ? 1 : 0) + ",\"accId\":" + String(accId) + ",\"accWhy\":\""; appendEscaped(j, accWhy); j += "\",\"accAgo\":" + String(accident ? (now - accAt) / 1000 : 0);
  j += ",\"amb\":" + String(ambNow() ? 1 : 0);
  j += ",\"stl\":" + String(stl ? 1 : 0) + ",\"stlPlate\":\""; appendEscaped(j, stlPlate); j += "\",\"stlId\":" + String(stlId);
  j += ",\"vio\":" + String(deadlineActive(vioUntil, now) ? 1 : 0) + ",\"vioPlate\":\""; appendEscaped(j, vioPlate); j += "\",\"vioMsg\":\""; appendEscaped(j, vioMsg); j += "\",\"vioId\":" + String(vioId);
  j += ",\"nAcc\":" + String(nAcc) + ",\"nAmb\":" + String(nAmb) + ",\"nStl\":" + String(nStl) + ",\"nVio\":" + String(nVio);
  j += ",\"mute\":" + String(mute ? 1 : 0);
  j += ",\"fps\":" + String((lastFrameAt && now - lastFrameAt > 2000) ? 0.0f : fps, 1) + ",\"ip\":\""; appendEscaped(j, ipStr()); j += "\"";
  j += ",\"ctrl\":{\"on\":" + String(ctlOn ? 1 : 0) + ",\"l\":\""; appendEscaped(j, ctlLight); j += "\",\"t\":" + String(ctlLeft) + "}";
  j += ",\"set\":{\"g\":" + String(setGreenMs) + ",\"r\":" + String(setRedMs) + ",\"acap\":" + String(setAmbCapMs) + "}";
  j += ",\"dem\":{\"veh\":" + String(demVeh) + ",\"mov\":" + String(demMov) + ",\"stop\":" + String(demStop) + ",\"wait\":" + String(demWait) + ",\"fresh\":" + String(demandFresh(now) ? 1 : 0) + "}";
  j += ",\"loc\":"; if (hasLoc) { j += "{\"n\":\""; appendEscaped(j, locName); j += "\",\"lat\":" + String(locLat, 6) + ",\"lon\":" + String(locLon, 6) + "}"; } else j += "null";
  j += ",\"stolen\":\""; appendEscaped(j, stolenCsv); j += "\",\"reg\":\""; appendEscaped(j, regCsv); j += "\",\"puc\":\""; appendEscaped(j, pucCsv); j += "\",\"seen\":[";
  bool first = true;
  for (int k = seenN - 1; k >= 0 && k > seenN - 7; k--) {
    if (!first) j += ","; first = false;
    j += "[\""; appendEscaped(j, seen[k % 6]); j += "\"," + String(seenFlags[k % 6]) + "]";
  }
  j += "],\"ev\":[";
  first = true;
  for (int k = evN - 1; k >= 0 && k > evN - 33; k--) {
    if (!first) j += ","; first = false;
    j += "[\""; appendEscaped(j, ev[k % 32].t); j += "\",\""; appendEscaped(j, ev[k % 32].m); j += "\"]";
  }
  j += "]}";
  return j;
}

void hState() { if (!authed()) return; noCache(); server.send(200, "application/json", buildState()); }


void hCtl() {
  if (!ctlAuthed()) return;
  String lk = server.arg("l");
  ctlLight = (lk == "G" || lk == "R" || lk == "A") ? lk : String("");
  ctlLeft = constrain(server.arg("t").toInt(), 0, 600);
  ctlSeen = millis();
  bool stl = deadlineActive(stlUntil, millis());
  String s = String(ambNow() ? 1 : 0) + "," + String(accident ? 1 : 0) + "," + String(stl ? 1 : 0) + "," +
             (stl ? String(stlPlate) : String("----")) + "," + ipStr() + "," + String(mute ? 1 : 0) + "," +
             String(dynGreenMs(ctlSeen)) + "," + String(dynRedMs(ctlSeen)) + "," + String(camOk ? 1 : 0) + "," + String(accId);
  server.send(200, "text/plain", s);
}


void hAcc() {
  if (!authed()) return;
  String why = server.arg("why");
  if (why.length() == 0) why = "Accident (AI)";
  if (!accident && !deadlineActive(accCool, millis())) raiseAccident(why.c_str());
  server.send(200, "text/plain", "ok");
}
void hAmb() {
  if (!authed()) return;
  uint32_t now = millis();
  if (deadlineActive(ambBlockedAt, now) && ambBlocked) { server.send(409, "text/plain", "corridor capped"); return; }
  if (!lastAmbHitAt || now - lastAmbHitAt > 15000) { ambStartAt = now; nAmb++; saveCounters(); }
  lastAmbHitAt = now;
  ambUntil = now + AMB_HOLD_MS;
  server.send(200, "text/plain", "ok");
}
void hAmbClear() {
  if (!authed()) return;
  ambBlocked = false; ambUntil = 0; ambBlockedAt = 0; lastAmbHitAt = 0; ambStartAt = 0;
  server.send(200, "text/plain", "ok");
}



void hPlate() {
  if (!authed()) return;
  String n = normPlate(server.arg("n"));
  if (n == "") { server.send(400, "text/plain", "bad plate"); return; }
  bool isNewSeen = (seenN == 0 || seen[(seenN - 1) % 6] != n);
  if (isNewSeen) { seen[seenN % 6] = n; seenFlags[seenN % 6] = 0; seenN++; }
  uint32_t now = millis();

  int k = -1, old = 0;
  for (int i = 0; i < 8; i++) {
    if (sg[i].p[0] && strcmp(sg[i].p, n.c_str()) == 0 && now - sg[i].last < PLATE_COOLDOWN_MS + 15000) { k = i; break; }
    if (!sg[i].p[0] || sg[i].last < sg[old].last) old = i;
  }
  if (k < 0) { k = old; memset(&sg[k], 0, sizeof(Sight)); strlcpy(sg[k].p, n.c_str(), sizeof(sg[k].p)); }
  if (now - sg[k].lastCount >= 400) { if (sg[k].n < 250) sg[k].n++; sg[k].lastCount = now; }
  sg[k].last = now;
  String p = String(sg[k].p);

  bool stolen = listHasExactOnly(stolenCsv, p);
  bool confirmed = sg[k].n >= CONFIRM_READS;
  bool raisedStl = false, raisedVio = false;

  if (confirmed && stolen) {
    bool stlActiveSame = deadlineActive(stlUntil, now) && String(stlPlate) == p;
    if (stlActiveSame) { stlUntil = now + FLAG_MS; raisedStl = true; }
    else if (!sg[k].flagStl || now - sg[k].flagStl > PLATE_COOLDOWN_MS) {
      strlcpy(stlPlate, p.c_str(), sizeof(stlPlate)); stlUntil = now + FLAG_MS; stlId++; nStl++; saveCounters();
      logEvent("STOLEN VEHICLE spotted: " + p); raisedStl = true;
    }
    if (raisedStl) sg[k].flagStl = now;
  }
  if (!stolen) {
    bool unreg = !listHas(regCsv, p), nopuc = !listHas(pucCsv, p);
    if (confirmed && (unreg || nopuc)) {
      bool vioActiveSame = deadlineActive(vioUntil, now) && String(vioPlate) == p;
      if (vioActiveSame) { vioUntil = now + FLAG_MS; raisedVio = true; }
      else if (!sg[k].flagVio || now - sg[k].flagVio > PLATE_COOLDOWN_MS) {
        const char* m = (unreg && nopuc) ? "UNREGISTERED + NO POLLUTION CERT" : (unreg ? "UNREGISTERED VEHICLE" : "NO POLLUTION CERTIFICATE");
        strlcpy(vioPlate, p.c_str(), sizeof(vioPlate)); strlcpy(vioMsg, m, sizeof(vioMsg));
        vioUntil = now + FLAG_MS; vioId++; nVio++; saveCounters();
        logEvent(String(m) + ": " + p); raisedVio = true;
      }
      if (raisedVio) sg[k].flagVio = now;
    }
  }
  uint8_t fl = 0;
  if (stolen) fl |= 1;
  if (!listHas(regCsv, p)) fl |= 2;
  if (!listHas(pucCsv, p)) fl |= 4;
  if (confirmed) {
    for (int i = seenN - 1; i >= 0 && i > seenN - 7; i--) {
      if (seen[i % 6] == n) { seenFlags[i % 6] = fl; break; }
    }
  }
  bool stlShowing = stolen && deadlineActive(stlUntil, now) && String(stlPlate) == p;
  String resp = "ok";
  if (confirmed && stolen) resp = stlShowing ? "STOLEN" : "FLAG";  // confirmed stolen, cooling down: still alert-worthy
  else if (confirmed && raisedVio) resp = "FLAG";
  else if (confirmed && (fl & 6) && deadlineActive(vioUntil, now) && String(vioPlate) == p) resp = "FLAG";
  server.send(200, "text/plain", resp);
}


void hListAdd() {
  if (!authed()) return;
  const char* key; String* L = listRef(server.arg("t"), &key);
  String n = normPlate(server.arg("n"));
  if (!L) { server.send(400, "text/plain", "bad list"); return; }
  if (n == "") { server.send(400, "text/plain", "bad plate"); return; }
  if (!listHasExact(*L, n)) {
    if (L->length() + n.length() + 1 > 1500) { server.send(400, "text/plain", "list full"); return; }
    *L += (L->length() ? "," : "") + n; prefs.putString(key, *L); logEvent(String("List ") + key + ": added " + n);
  }
  server.send(200, "text/plain", "ok");
}
void hListDel() {
  if (!authed()) return;
  const char* key; String* L = listRef(server.arg("t"), &key);
  if (!L) { server.send(400, "text/plain", "bad list"); return; }
  String n = normPlate(server.arg("n"));
  if (n == "") { server.send(400, "text/plain", "bad plate"); return; }
  String last4 = n.length() > 4 ? n.substring(n.length() - 4) : n;
  String out = ""; int s0 = 0;
  while (s0 <= (int)L->length()) {
    int e = L->indexOf(',', s0); if (e < 0) e = L->length();
    String p = L->substring(s0, e);
    bool drop = p.length() && (p == n || (strcmp(key, "stolen") != 0 && p == last4));
    if (p.length() && !drop) { if (out.length()) out += ","; out += p; }
    s0 = e + 1;
  }
  *L = out; prefs.putString(key, *L); logEvent(String("List ") + key + ": removed " + n);
  server.send(200, "text/plain", "ok");
}

void hLoc() {
  if (!authed()) return;
  if (server.arg("clear") == "1") { hasLoc = false; prefs.putBool("lh", false); server.send(200, "text/plain", "ok"); return; }
  float la = server.arg("lat").toFloat(), lo = server.arg("lon").toFloat();
  if (!std::isfinite(la) || !std::isfinite(lo) || fabsf(la) > 90 || fabsf(lo) > 180 || (la == 0 && lo == 0)) { server.send(400, "text/plain", "bad location"); return; }
  String n = server.arg("name"), c = "";
  for (unsigned i = 0; i < n.length() && c.length() < 40; i++) if (n[i] >= 32 && n[i] != '"' && n[i] != '\\') c += n[i];
  strlcpy(locName, c.c_str(), sizeof(locName)); locLat = la; locLon = lo; hasLoc = true;
  prefs.putString("ln", c); prefs.putFloat("la", la); prefs.putFloat("lo", lo); prefs.putBool("lh", true);
  logEvent("Location saved: " + c);
  server.send(200, "text/plain", "ok");
}
void hResolve() {
  if (!authed()) return;
  String t = server.arg("type");
  if (t == "acc") {
    if (accident) { logEvent("Accident marked resolved"); accCool = millis() + ACC_COOLDOWN_MS; }
    accident = false;
  }
  else if (t == "stl") stlUntil = 0;
  else if (t == "vio") vioUntil = 0;
  else { server.send(400, "text/plain", "bad type"); return; }
  server.send(200, "text/plain", "ok");
}
void hSim() {
  if (!authed()) return;
  String t = server.arg("type");
  if (t == "accident") { if (!accident) { accCool = 0; } raiseAccident("Simulated accident (test)"); }
  else if (t == "ambulance") {
    uint32_t now = millis();
    if (ambBlocked && deadlineActive(ambBlockedAt, now)) { server.send(409, "text/plain", "corridor capped"); return; }
    if (!lastAmbHitAt || now - lastAmbHitAt > 15000) { ambStartAt = now; nAmb++; saveCounters(); }
    lastAmbHitAt = now;
    ambUntil = now + 15000;
  }
  else { server.send(400, "text/plain", "bad type"); return; }
  server.send(200, "text/plain", "ok");
}
void hMute()  { if (!authed()) return; mute = server.arg("v") == "1"; prefs.putBool("mute", mute); server.send(200, "text/plain", "ok"); }
void hDemand() {
  if (!authed()) return;
  demVeh  = constrain(server.arg("veh").toInt(), 0, 50);
  demMov  = constrain(server.arg("mov").toInt(), 0, 50);
  demStop = constrain(server.arg("stop").toInt(), 0, 50);
  demWait = constrain(server.arg("wait").toInt(), 0, 600);
  demAt = millis();
  server.send(200, "text/plain", "ok");
}
void hSettings() {
  if (!authed()) return;
  uint32_t g = setGreenMs, r = setRedMs, a = setAmbCapMs;
  if (server.hasArg("g"))  { long v = server.arg("g").toInt();  if (v < 3000 || v > 120000) { server.send(400, "text/plain", "green out of range"); return; } g = (uint32_t)v; }
  if (server.hasArg("r"))  { long v = server.arg("r").toInt();  if (v < 3000 || v > 120000) { server.send(400, "text/plain", "red out of range"); return; } r = (uint32_t)v; }
  if (server.hasArg("acap")) { long v = server.arg("acap").toInt(); if (v < 10000 || v > 120000) { server.send(400, "text/plain", "cap out of range"); return; } a = (uint32_t)v; }
  setGreenMs = g; setRedMs = r; setAmbCapMs = a;
  prefs.putUInt("gms", setGreenMs); prefs.putUInt("rms", setRedMs); prefs.putUInt("acap", setAmbCapMs);
  logEvent("Settings saved: green " + String(setGreenMs/1000) + "s red " + String(setRedMs/1000) + "s");
  server.send(200, "text/plain", "ok");
}
void hPing()  { if (!authed()) return; server.send(200, "text/plain", "ok"); }


void setup() {
  Serial.begin(115200);
  mux = xSemaphoreCreateMutex();
  if (!mux) Serial.println("FATAL: mutex creation failed — camera routes disabled");
  {
    auto badSecret = [](const char* v) {
      if (!v || !v[0]) return true;
      char low[24]; size_t li = 0;
      for (; v[li] && li < sizeof(low) - 1; li++) low[li] = (char)tolower((unsigned char)v[li]);
      low[li] = 0;
      return strncmp(low, "change_me", 9) == 0 || strncmp(low, "change-me", 9) == 0;
    };
    if (badSecret(CW_ADMIN_PIN) || strlen(CW_ADMIN_PIN) < 6) { secretsOk = false; Serial.println("ERROR: CW_ADMIN_PIN must be >=6 chars and not a placeholder — auth REFUSED until fixed in config.h"); }
    if (badSecret(CW_CTL_TOKEN) || strlen(CW_CTL_TOKEN) < 16) { secretsOk = false; Serial.println("ERROR: CW_CTL_TOKEN must be >=16 chars and not a placeholder — auth REFUSED until fixed in config.h"); }
    if (badSecret(CW_AP_PASS) || strlen(CW_AP_PASS) < 8 || strlen(CW_AP_PASS) > 63) { secretsOk = false; apSecretOk = false; Serial.println("ERROR: CW_AP_PASS must be 8-63 chars and not a placeholder — fix in config.h"); }
  }

  lastJpg = (uint8_t*)bigAlloc(JPG_CAP); accJpg = (uint8_t*)bigAlloc(JPG_CAP); sendBuf = (uint8_t*)bigAlloc(JPG_CAP);
  if (!psramFound()) Serial.println("WARNING: no PSRAM — camera capture disabled, signal API still runs.");
  if (!lastJpg || !accJpg || !sendBuf) Serial.println("WARNING: frame buffers unavailable — camera capture disabled, signal API still runs.");

  prefs.begin("guard", false);
  stolenCsv = prefs.getString("stolen", "");
  hasLoc = prefs.getBool("lh", false); locLat = prefs.getFloat("la", 0); locLon = prefs.getFloat("lo", 0);
  strlcpy(locName, prefs.getString("ln", "").c_str(), sizeof(locName));
  regCsv = prefs.getString("reg", "");
  pucCsv = prefs.getString("puc", "");
  {
    auto cleanCsv = [](String& csv) {
      String out; int a = 0;
      while (a <= (int)csv.length()) {
        int b = csv.indexOf(',', a); if (b < 0) b = csv.length();
        String tok = csv.substring(a, b);
        tok.toUpperCase();
        if (tok.length() >= 4 && tok.length() <= 23 && !listHasExactOnly(out, tok)) { if (out.length()) out += ","; out += tok; }
        a = b + 1;
      }
      csv = out;
    };
    cleanCsv(stolenCsv); cleanCsv(regCsv); cleanCsv(pucCsv);
  }
  setGreenMs  = clampMs(prefs.getUInt("gms", 15000), 3000, 120000);
  setRedMs    = clampMs(prefs.getUInt("rms", 15000), 3000, 120000);
  setAmbCapMs = clampMs(prefs.getUInt("acap", 45000), 10000, 120000);
  mute = prefs.getBool("mute", false);
  nAcc = prefs.getUInt("nacc", 0); nAmb = prefs.getUInt("namb", 0);
  nStl = prefs.getUInt("nstl", 0); nVio = prefs.getUInt("nvio", 0);
  accId = prefs.getUInt("accid", 0); stlId = prefs.getUInt("stlid", 0); vioId = prefs.getUInt("vioid", 0);
  if (hasLoc && (!std::isfinite(locLat) || !std::isfinite(locLon))) { hasLoc = false; Serial.println("WARNING: stored location non-finite — cleared"); }

  if (!initCamera()) { Serial.println("Camera init failed — continuing without camera (signal API still runs)"); }

  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  if (apSecretOk) { if (!WiFi.softAP(AP_SSID, AP_PASS)) Serial.println("ERROR: softAP failed — check CW_AP_PASS (8-63 chars)"); }
  else Serial.println("ERROR: AP not started — CW_AP_PASS empty/short/placeholder, fix config.h");
  if (STA_SSID[0]) WiFi.begin(STA_SSID, STA_PASS);
  else Serial.println("AP-only mode (no STA SSID configured)");
  if (STA_SSID[0]) {
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) { delay(250); Serial.print("."); }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("Dashboard:  http://" + WiFi.localIP().toString());
      configTime(CW_NTP_TZ_SEC, 0, "pool.ntp.org", "time.google.com"); ntpStarted = true;
      if (MDNS.begin(CW_HOSTNAME)) { MDNS.addService("http", "tcp", 80); mdnsStarted = true; Serial.print("or http://"); Serial.print(CW_HOSTNAME); Serial.println(".local"); }
      else Serial.println("WARNING: mDNS start failed at boot (will retry in loop)");
    } else {
      Serial.println("No venue WiFi. Join WiFi '" + String(AP_SSID) + "' and open http://192.168.4.1");
    }
  }

  server.on("/", []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/capture", hCapture);
  server.on("/evidence.jpg", hEvidence);
  server.on("/api/state", hState);
  server.on("/api/s", hCtl);
  server.on("/api/acc", hAcc);
  server.on("/api/amb", hAmb);
  server.on("/api/plate", hPlate);
  server.on("/api/loc", hLoc);
  server.on("/api/list/add", hListAdd);
  server.on("/api/list/del", hListDel);
  server.on("/api/resolve", hResolve);
  server.on("/api/sim", hSim);
  server.on("/api/mute", hMute);
  server.on("/api/demand", hDemand);
  server.on("/api/settings", hSettings);
  server.on("/api/ambclear", hAmbClear);
  server.on("/api/ping", hPing);
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  static const char* kAuthHeaders[] = {"X-Pin", "X-Token"};
  server.collectHeaders(kAuthHeaders, 2);  // WebServer drops unlisted headers: auth would always fail without this
  server.begin();

  logEvent("System online");
  if (!lastJpg || !accJpg || !sendBuf) { Serial.println("Camera buffers incomplete — camera routes offline"); camOk = false; }
  if (camOk && lastJpg && accJpg && sendBuf && mux) {
    if (xTaskCreatePinnedToCore(camTask, "cam", 8192, NULL, 1, NULL, 0) != pdPASS) {
      Serial.println("ERROR: camera task creation failed — camera offline"); camOk = false;
    }
  }
}

void loop() {
  if (ambBlocked && !deadlineActive(ambBlockedAt, millis())) { ambBlocked = false; ambBlockedAt = 0; lastAmbHitAt = 0; ambStartAt = 0; }
  server.handleClient();
  uint32_t now = millis();
  static bool ambPrev = false;
  bool a = ambNow();
  if (a && !ambPrev) logEvent("Ambulance detected: green corridor");
  if (a && !ambBlocked && ambStartAt && now - ambStartAt > setAmbCapMs) {
    ambUntil = 0; ambBlocked = true; ambBlockedAt = now + 120000UL;
    logEvent("Ambulance corridor capped — back to normal");
  }
  if (ambBlocked && !deadlineActive(ambBlockedAt, now)) { ambBlocked = false; ambBlockedAt = 0; lastAmbHitAt = 0; ambStartAt = 0; }
  if (!a && ambPrev) logEvent("Ambulance passed: back to normal");
  ambPrev = a;
  static uint32_t lastWifiTry = 0;
  static uint32_t lastSvcTry = 0;
  if (STA_SSID[0] && WiFi.status() != WL_CONNECTED) {
    ntpStarted = false; mdnsStarted = false;
    if (!lastWifiTry || now - lastWifiTry > 30000) { lastWifiTry = now; WiFi.reconnect(); }
  }
  if (STA_SSID[0] && WiFi.status() == WL_CONNECTED && (!ntpStarted || !mdnsStarted) && (!lastSvcTry || now - lastSvcTry > 10000)) {
    lastSvcTry = now;
    if (!ntpStarted) { configTime(CW_NTP_TZ_SEC, 0, "pool.ntp.org", "time.google.com"); ntpStarted = true; }
    if (!mdnsStarted && MDNS.begin(CW_HOSTNAME)) { MDNS.addService("http", "tcp", 80); mdnsStarted = true; Serial.println("STA services up: NTP + mDNS"); }
  }
  delay(2);
}
