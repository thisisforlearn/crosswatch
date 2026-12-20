


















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
#include <cerrno>
#include <cmath>
#include <cstring>
#include <cstdlib>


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
#define CONFIRM_WINDOW_MS 6000  // total time allowed to collect CONFIRM_READS reads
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

// Buffer ownership rule: `mux` guards lastJpg/lastLen/accJpg/accLen. Every
// writer of those fields (cam task, accident raise, resolve) takes it, and
// sendJpeg copies under it. lastFrameAt is the one exception: it is a volatile
// 32-bit word written under `mux` but read lock-free (32-bit reads are atomic
// on ESP32), so state polls and staleness checks never wait on the camera.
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
String seen[6]; uint8_t seenFlags[6] = {0}; uint32_t seenN = 0;
struct Sight { char p[24]; uint8_t n; uint32_t last, first, flagStl, flagVio, lastCount; };
Sight sg[8];


char locName[44] = ""; float locLat = 0, locLon = 0; bool hasLoc = false;


struct Evt { char t[12]; char m[60]; };
Evt ev[32]; uint32_t evN = 0;


String ctlLight = ""; int ctlLeft = 0; uint32_t ctlSeen = 0;
volatile bool camOk = false;
uint32_t setGreenMs = 15000, setRedMs = 15000, setAmbCapMs = 45000;
uint32_t ambStartAt = 0;
bool ambBlocked = false;
int demVeh = 0, demMov = 0, demStop = 0, demWait = 0; uint32_t demAt = 0;
bool pinOk = true, tokenOk = true, apOk = true, ntpStarted = false, mdnsStarted = false;
bool storageOk = false;
volatile bool countersDirty = false;
uint32_t countersFlushAt = 0;
TaskHandle_t camTaskHandle = nullptr;
volatile uint32_t lastFrameAt = 0;
uint32_t lastAmbHitAt = 0, ambBlockedAt = 0;
int jpegQ = 20, lastGoodQIdx = 0; uint16_t jpegFitStreak = 0, encFitStreak = 0;
framesize_t curFrameSize = CAM_FRAME;
uint32_t lastQualStepAt = 0, lastQualFailAt = 0, lastQualNullAt = 0, lastQualFitAt = 0;   // one throttle bucket per message
struct IpFail { char ip[46]; uint8_t cred, fails, strikes; uint32_t lockUntil, lastAt; };
IpFail ipFails[12]; int ipFailNext = 0;
bool deadlineActive(uint32_t deadline, uint32_t now) { return deadline != 0 && (int32_t)(deadline - now) > 0; }
// Compares in constant time over the bytes, but the length is checked first and
// the secrets are stored in plaintext config.h: the length leaks and anyone with
// the config/flash can read them. Accepted for a LAN-only device; hashing the
// secrets is deferred because it needs a provisioning/rotation story.
bool secretEq(const String& a, const char* b) {
  if (!b || !b[0] || a.length() != strlen(b)) return false;
  uint8_t d = 0;
  for (size_t i = 0; i < a.length(); i++) d |= (uint8_t)(a[i] ^ b[i]);
  return d == 0;
}
bool parseLongStrict(const String& s, long& out) {
  if (!s.length()) return false;
  const char* p = s.c_str();
  if (!isdigit((unsigned char)p[0])) return false;   // no leading space, no sign
  errno = 0;
  char* end = nullptr;
  long v = strtol(p, &end, 10);
  if (end == p || *end != 0 || errno == ERANGE) return false;
  out = v;
  return true;
}
bool parseDoubleStrict(const String& s, double& out) {
  if (!s.length()) return false;
  char* end = nullptr;
  double v = strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != 0 || !std::isfinite(v)) return false;
  out = v;
  return true;
}
bool validLatLon(double la, double lo) {
  return std::isfinite(la) && std::isfinite(lo) && fabs(la) <= 90.0 && fabs(lo) <= 180.0 && !(la == 0.0 && lo == 0.0);
}
// Keeps valid UTF-8 sequences intact (never splits one), drops control chars,
// quotes, backslashes and invalid bytes.
String sanitizeLocName(const String& n) {
  String c; c.reserve(40);
  for (unsigned i = 0; i < n.length() && c.length() < 40;) {
    uint8_t ch = (uint8_t)n[i];
    if (ch < 0x80) {
      if (ch >= 32 && ch != 127 && ch != '"' && ch != '\\') c += (char)ch;
      i++;
      continue;
    }
    unsigned seq = (ch & 0xE0) == 0xC0 ? 2 : (ch & 0xF0) == 0xE0 ? 3 : (ch & 0xF8) == 0xF0 ? 4 : 0;
    bool ok = seq && i + seq <= n.length();
    for (unsigned k = 1; ok && k < seq; k++) if (((uint8_t)n[i + k] & 0xC0) != 0x80) ok = false;
    if (!ok) { i++; continue; }
    if (c.length() + seq > 40) break;  // do not cut a sequence in half
    for (unsigned k = 0; k < seq; k++) c += n[i + k];
    i += seq;
  }
  return c;
}

void* bigAlloc(size_t n) { return psramFound() ? ps_malloc(n) : nullptr; }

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
// One policy for every list operation: exact token matching. The legacy last-4
// shortcut was removed because it applied to reads but not deletes, and a 4-char
// reg/PUC entry could exempt an unrelated unregistered vehicle that shared the
// suffix. Short entries are kept (cleanCsv logs them); they simply never match a
// longer plate anymore.
bool listHas(const String& csv, const String& p) {
  const char* b = csv.c_str(); int len = csv.length(), st = 0;
  while (st <= len) {
    int en = st;
    while (en < len && b[en] != ',') en++;
    if (en > st) {
      if (tokenEq(b, st, en, p)) return true;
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
// Auth buckets are keyed by network, not address: a single IPv6 host can rotate
// addresses inside its /64, so expand the text to eight hextets and keep the /64.
// IPv4-mapped forms are keyed by their IPv4 part so all v4 clients do not share
// one bucket.
String ipKey(const IPAddress& a) {
  String s = a.toString();
  if (s.indexOf(':') < 0) return s;
  int dot = s.indexOf('.');
  if (dot >= 0) { int c = s.lastIndexOf(':'); return c >= 0 ? s.substring(c + 1) : s; }
  const int NG = 8;
  String g[NG];
  int n = 0, dbl = -1, start = 0;
  for (int i = 0; i <= (int)s.length(); i++) {
    if (i < (int)s.length() && s[i] != ':') continue;
    String t = s.substring(start, i);
    if (t.length()) { if (n < NG) g[n++] = t; }
    else if (i > 0 && i < (int)s.length()) dbl = n;   // "::" starts here
    start = i + 1;
  }
  if (dbl >= 0 && n < NG) {
    int missing = NG - n;
    for (int i = n - 1; i >= dbl; i--) g[i + missing] = g[i];
    for (int i = dbl; i < dbl + missing; i++) g[i] = "0";
    n = NG;
  }
  String out;
  for (int i = 0; i < 4 && i < n; i++) { if (i) out += ":"; out += g[i]; }
  return out + "::/64";
}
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
bool nvsPutStr(const char* k, const String& v) { bool ok = prefs.putString(k, v); if (!ok) Serial.printf("WARNING: NVS write failed: %s\n", k); return ok; }
bool nvsPutU32(const char* k, uint32_t v) { bool ok = prefs.putUInt(k, v); if (!ok) Serial.printf("WARNING: NVS write failed: %s\n", k); return ok; }
bool nvsPutBool(const char* k, bool v) { bool ok = prefs.putBool(k, v); if (!ok) Serial.printf("WARNING: NVS write failed: %s\n", k); return ok; }
bool nvsPutFloat(const char* k, float v) { bool ok = prefs.putFloat(k, v); if (!ok) Serial.printf("WARNING: NVS write failed: %s\n", k); return ok; }
bool storageReq() { if (storageOk) return true; server.send(503, "text/plain", "storage unavailable"); return false; }

struct CounterBlob { uint32_t magic, ver, nacc, namb, nstl, nvio, accid, stlid, vioid; };
#define CTR_MAGIC 0x43575431UL   // "CWT1"
#define CTR_VER   1
// Debounced: handlers only set countersDirty; loop() flushes at most every 45 s
// (and hResolve flushes on demand), so one NVS commit covers many events.
void saveCounters() {
  countersFlushAt = millis();
  if (!storageOk) { countersDirty = false; return; }
  CounterBlob b = { CTR_MAGIC, CTR_VER, nAcc, nAmb, nStl, nVio, accId, stlId, vioId };
  if (!prefs.putBytes("ctr", &b, sizeof(b))) { Serial.println("WARNING: counter persistence failed (NVS full?)"); return; }
  countersDirty = false;
  // The blob is authoritative now; retire the legacy per-key counters.
  static const char* legacy[] = {"nacc", "namb", "nstl", "nvio", "accid", "stlid", "vioid"};
  for (size_t i = 0; i < sizeof(legacy) / sizeof(legacy[0]); i++)
    if (prefs.isKey(legacy[i])) prefs.remove(legacy[i]);
}

void raiseAccident(const char* why) {
  if (accident) return;
  strlcpy(accWhy, why, sizeof(accWhy));
  bool fresh = lastFrameAt && (millis() - lastFrameAt) <= 5000;
  // accLen is mux-owned: take it even when the copy is skipped, so the old
  // evidence cannot be cleared while sendJpeg is reading it.
  if (mux) xSemaphoreTake(mux, portMAX_DELAY);
  accLen = 0;
  if (lastJpg && accJpg && fresh && lastLen && lastLen <= JPG_CAP) { memcpy(accJpg, lastJpg, lastLen); accLen = lastLen; }
  if (mux) xSemaphoreGive(mux);
  accident = true; accId++; nAcc++; accAt = millis(); countersDirty = true;
  logEvent(String("ACCIDENT: ") + why);
}



void logQuality(const char* what, int q, uint32_t& bucket) {
  uint32_t now = millis();
  if (now - bucket < 10000) return;
  bucket = now;
  Serial.printf("%s: %d\n", what, q);
}

bool storeCopy(const uint8_t* src, size_t len) {
  if (!lastJpg || !src || !len || len > JPG_CAP) return false;
  if (mux) xSemaphoreTake(mux, portMAX_DELAY);
  memcpy(lastJpg, src, len); lastLen = len; lastFrameAt = millis();
  if (mux) xSemaphoreGive(mux);
  return true;
}

bool storeFrame(camera_fb_t* fb) {
  if (!fb || !fb->buf || fb->len == 0 || !lastJpg) return false;
  static uint8_t deadEnds = 0;   // consecutive frames with no quality/format move left
  if (fb->format == PIXFORMAT_JPEG) {
    if (fb->len > JPG_CAP) {
      sensor_t* sn = esp_camera_sensor_get();
      bool stepped = false;
      if (sn && sn->set_quality && jpegQ < 63) {
        int nq = jpegQ + 2; if (nq > 63) nq = 63;   // +2: degrade slowly, one step per frame
        if (sn->set_quality(sn, nq) == 0) { jpegQ = nq; jpegFitStreak = 0; stepped = true; logQuality("native JPEG oversize - quality stepped to", jpegQ, lastQualStepAt); }
        else logQuality("set_quality failed at", jpegQ, lastQualFailAt);
      }
      if (!stepped && !sn) logQuality("sensor handle null - cannot adjust quality at", jpegQ, lastQualNullAt);
      // Dead end: no quality left (or no sensor). Try one framesize drop; if
      // that fails repeatedly, stop claiming the camera is live instead of
      // stalling forever. One failed set_quality is not enough to give up.
      // The pinned esp32-camera exposes no get_framesize, so track it ourselves.
      if (!stepped && sn && sn->set_framesize && curFrameSize > FRAMESIZE_QVGA &&
          sn->set_framesize(sn, FRAMESIZE_QVGA) == 0) {
        curFrameSize = FRAMESIZE_QVGA;
        jpegQ = 20; jpegFitStreak = 0; deadEnds = 0;
        if (sn->set_quality) sn->set_quality(sn, jpegQ);
        Serial.println("camera oversize: framesize dropped to QVGA");
      } else if (!stepped) {
        if (++deadEnds >= 3) {
          Serial.println("ERROR: camera cannot fit frames - marking camera offline");
          camOk = false;
        }
      } else deadEnds = 0;
      return false;
    }
    if (!storeCopy(fb->buf, fb->len)) return false;
    deadEnds = 0;
    // Ratchet quality back down after a long run of frames that fit, so an
    // oversize burst does not leave the camera permanently at low quality.
    if (jpegFitStreak < 150) jpegFitStreak++;   // bounded: never grows past the threshold
    if (jpegFitStreak >= 150 && jpegQ > 20) {
      sensor_t* sn = esp_camera_sensor_get();
      int nq = jpegQ - 2; if (nq < 20) nq = 20;
      // Only clear the streak when the change actually happened; on failure the
      // bounded streak retries on the next fitting frame.
      if (sn && sn->set_quality && sn->set_quality(sn, nq) == 0) { jpegQ = nq; jpegFitStreak = 0; logQuality("native JPEG stable - quality recovered to", jpegQ, lastQualFitAt); }
    }
    return true;
  }
  static const int qualities[] = {JPEG_QUALITY, 40, 25};
  const int NQ = 3;
  int order[NQ];
  order[0] = lastGoodQIdx;
  int m = 1;
  for (int q = 0; q < NQ; q++) if (q != lastGoodQIdx) order[m++] = q;
  for (int i = 0; i < NQ; i++) {
    int q = order[i];
    uint8_t* jpgBuf = nullptr; size_t jpgLen = 0;
    bool encoded = fmt2jpg(fb->buf, fb->len, fb->width, fb->height, fb->format, qualities[q], &jpgBuf, &jpgLen);
    bool fits = encoded && jpgBuf && jpgLen > 0 && jpgLen <= JPG_CAP;
    // A frame only counts as stored when storeCopy succeeded: no lastGoodQIdx
    // update and no fps credit for an encode that never made it into lastJpg.
    bool stored = fits && storeCopy(jpgBuf, jpgLen);
    if (stored) {
      deadEnds = 0;
      lastGoodQIdx = q;
      if (q > 0 && ++encFitStreak >= 100) { encFitStreak = 0; lastGoodQIdx = 0; }  // re-probe best quality now and then
    }
    if (jpgBuf) free(jpgBuf);
    if (stored) return true;
    vTaskDelay(1);  // yield between full encodes
  }
  return false;
}

void camTask(void*) {
  uint32_t t0 = millis(), lastEnc = 0, lastFbLog = 0, lastStoreLog = 0; int n = 0;   // one throttle bucket per message
  for (;;) {
    if (!camOk) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }   // hard-stopped: no frames claimed, no CPU burned
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
      if (millis() - lastFbLog > 10000) { lastFbLog = millis(); Serial.println("camera fb_get failed (stale frame kept)"); }
      vTaskDelay(pdMS_TO_TICKS(50)); continue;
    }
    uint32_t now = millis();
    if (now - lastEnc >= 100) {
      lastEnc = now;
      if (storeFrame(fb)) { if (++n >= 10) { fps = n * 1000.0f / (now - t0); n = 0; t0 = now; } }
      else if (now - lastStoreLog > 10000) { lastStoreLog = now; Serial.println("frame encode/store failed (stale frame kept)"); }
    }
    esp_camera_fb_return(fb);
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

bool initCamera(framesize_t prefer = FRAMESIZE_VGA) {
  struct Attempt { pixformat_t fmt; framesize_t size; const char* label; };
  const Attempt base[] = {
    {PIXFORMAT_JPEG, FRAMESIZE_VGA, "JPEG VGA (native)"},
    {PIXFORMAT_JPEG, FRAMESIZE_QVGA, "JPEG QVGA (native)"},
    {PIXFORMAT_GRAYSCALE, FRAMESIZE_QVGA, "grayscale QVGA"},
    {PIXFORMAT_RGB565, FRAMESIZE_QVGA, "RGB565 QVGA"},
  };
  Attempt attempts[4];
  for (int i = 0; i < 4; i++) attempts[i] = base[i];
  if (prefer == FRAMESIZE_QVGA) { Attempt t = attempts[0]; attempts[0] = attempts[1]; attempts[1] = t; }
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
      curFrameSize = attempts[k].size;
      camOk = true;
      return true;
    }
    esp_camera_deinit();
  }
  return false;
}

void freeFrameBufs() {
  free(lastJpg); lastJpg = nullptr;
  free(accJpg);  accJpg = nullptr;
  free(sendBuf); sendBuf = nullptr;
}
bool allocFrameBufs() {
  lastJpg = (uint8_t*)bigAlloc(JPG_CAP);
  accJpg  = (uint8_t*)bigAlloc(JPG_CAP);
  sendBuf = (uint8_t*)bigAlloc(JPG_CAP);
  if (lastJpg && accJpg && sendBuf) return true;
  freeFrameBufs();
  return false;
}


IpFail* failFind(const String& ip, uint8_t cred) {
  for (int i = 0; i < 12; i++)
    if (ipFails[i].ip[0] && ipFails[i].cred == cred && ip.equals(ipFails[i].ip)) return &ipFails[i];
  return nullptr;
}
// Old entries decay instead of pinning the table: first by age (10 min quiet
// clears fails/strikes), then, if still full, the least recently used entry
// that is not actively locked is recycled. Only a table of live locks returns
// null, and callers then apply a real delay on top of the 429.
IpFail* failSlot(const String& ip, uint8_t cred) {
  uint32_t now = millis();
  IpFail* f = failFind(ip, cred);
  if (f) return f;
  for (int i = 0; i < 12; i++)
    if (ipFails[i].ip[0] && !deadlineActive(ipFails[i].lockUntil, now) &&
        ipFails[i].lastAt && now - ipFails[i].lastAt > 600000UL) {
      ipFails[i].fails = 0;
      ipFails[i].strikes = 0;
    }
  for (int i = 0; i < 12; i++) if (!ipFails[i].ip[0]) { f = &ipFails[i]; break; }
  if (!f) {
    int oldest = -1;
    for (int i = 0; i < 12; i++) {
      if (deadlineActive(ipFails[i].lockUntil, now)) continue;
      if (oldest < 0 || (int32_t)(ipFails[i].lastAt - ipFails[oldest].lastAt) < 0) oldest = i;
    }
    if (oldest >= 0) { f = &ipFails[oldest]; ipFailNext = (oldest + 1) % 12; }
  }
  if (!f) return nullptr;
  memset(f, 0, sizeof(*f));
  strlcpy(f->ip, ip.c_str(), sizeof(f->ip));
  f->cred = cred;
  return f;
}
bool ipLocked(const String& ip, uint8_t cred, uint32_t* waitMs) {
  IpFail* f = failFind(ip, cred);
  uint32_t now = millis();
  bool locked = f && deadlineActive(f->lockUntil, now);
  if (waitMs) *waitMs = locked ? (f->lockUntil - now) : 0;
  return locked;
}
bool failRecord(const String& ip, uint8_t cred) {
  IpFail* f = failSlot(ip, cred);
  if (!f) return false;   // table full of active locks: caller fails closed
  uint32_t now = millis();
  if (f->lastAt && now - f->lastAt > 600000UL) { f->strikes = 0; f->fails = 0; }  // decay after 10 min quiet
  f->lastAt = now;
  if (++f->fails >= 5) {
    if (f->strikes < 5) f->strikes++;
    uint32_t backoff = 60000UL << (f->strikes - 1);
    if (backoff > 1800000UL) backoff = 1800000UL;
    f->lockUntil = now + backoff;
    f->fails = 0;
  }
  return true;
}
void failReset(const String& ip, uint8_t cred) {
  IpFail* f = failFind(ip, cred);
  if (f) { f->fails = 0; f->strikes = 0; f->lockUntil = 0; f->lastAt = 0; }   // correct credential clears the ladder
}
// HEAD must never carry a body (the dashboard also probes with HEAD).
void sendText(int code, const char* msg) {
  server.send(code, "text/plain", server.method() == HTTP_HEAD ? "" : msg);
}
void sendRetry(uint32_t waitMs) {
  if (!waitMs) waitMs = 60000;
  uint32_t secs = (waitMs + 999) / 1000;
  server.sendHeader("Retry-After", String(secs));
  sendText(429, "too many tries");
}
// Counts one bad credential; returns false when the table has no slot at all.
bool countFail(const String& ip, uint8_t cred, uint32_t& waitMs) {
  bool recorded = failRecord(ip, cred);
  bool locked = ipLocked(ip, cred, &waitMs);
  if (!recorded) {
    // No slot left: a 429 alone is cosmetic, so make the attempt cost real time.
    vTaskDelay(pdMS_TO_TICKS(500));
    if (!waitMs) waitMs = 5000;
  }
  return recorded && !locked;
}
bool pinOkNoCount() {
  if (!pinOk) { sendText(503, "secrets not configured"); return false; }
  String ip = ipKey(server.client().remoteIP());
  uint32_t waitMs = 0;
  if (ipLocked(ip, 0, &waitMs)) { sendRetry(waitMs); return false; }
  String hdr = server.header("X-Pin");
  if (!hdr.length()) { sendText(401, "pin required"); return false; }
  if (secretEq(hdr, CW_ADMIN_PIN)) { failReset(ip, 0); return true; }
  if (!countFail(ip, 0, waitMs)) { sendRetry(waitMs); return false; }
  sendText(403, "bad pin");
  return false;
}
bool authed() {
  if (!pinOk) { sendText(503, "secrets not configured"); return false; }
  String ip = ipKey(server.client().remoteIP());
  uint32_t waitMs = 0;
  if (ipLocked(ip, 0, &waitMs)) { sendRetry(waitMs); return false; }
  String hdr = server.header("X-Pin");
  if (!hdr.length()) { sendText(401, "pin required"); return false; }
  if (secretEq(hdr, CW_ADMIN_PIN)) { failReset(ip, 0); return true; }
  if (!countFail(ip, 0, waitMs)) { sendRetry(waitMs); return false; }
  sendText(403, "bad pin");
  return false;
}
bool ctlAuthed() {
  if (!tokenOk) { sendText(503, "secrets not configured"); return false; }
  String ip = ipKey(server.client().remoteIP());
  uint32_t waitMs = 0;
  if (ipLocked(ip, 1, &waitMs)) { sendRetry(waitMs); return false; }
  String hdr = server.header("X-Token");
  if (hdr.length() && secretEq(hdr, CW_CTL_TOKEN)) { failReset(ip, 1); return true; }
  if (hdr.length() && !countFail(ip, 1, waitMs)) { sendRetry(waitMs); return false; }
  sendText(401, "unauthorized");
  return false;
}
void noCache() { server.sendHeader("Cache-Control", "no-store"); }

void sendJpeg(uint8_t* src, size_t& lenRef) {
  if (!camOk || !mux) { sendText(503, "camera offline"); return; }
  if (src == lastJpg && lastFrameAt && millis() - lastFrameAt > 10000) { sendText(503, "stale frame"); return; }
  xSemaphoreTake(mux, portMAX_DELAY);
  size_t len = lenRef;
  bool copied = src && sendBuf && len > 0 && len <= JPG_CAP;
  if (copied) memcpy(sendBuf, src, len);
  xSemaphoreGive(mux);
  if (!len) { sendText(404, "no image"); return; }
  if (!copied) { sendText(500, "frame buffer unavailable"); return; }
  noCache();
  server.setContentLength(len);
  server.send(200, "image/jpeg", "");
  if (server.method() == HTTP_HEAD) return;
  auto& cl = server.client();
  size_t sent = 0; int idle = 0;
  uint32_t deadline = millis() + 5000;   // total cap: a slow client cannot own the loop
  while (sent < len && idle < 2000 && (int32_t)(deadline - millis()) > 0) {
    size_t w = cl.write(sendBuf + sent, len - sent);
    if (w) { sent += w; idle = 0; }
    else { idle++; delay(1); }
  }
  if (sent < len) {
    Serial.printf("WARNING: JPEG send truncated (%u/%u bytes) - closing\n", (unsigned)sent, (unsigned)len);
    cl.stop();   // never leave a half JPEG on the wire
  } else cl.flush();
}
void hCapture()  { if (!pinOkNoCount()) return; sendJpeg(lastJpg, lastLen); }
void hEvidence() { if (!pinOkNoCount()) return; sendJpeg(accJpg, accLen); }

void addUInt(String& s, uint32_t v) { char b[12]; snprintf(b, sizeof(b), "%u", (unsigned)v); s += b; }
void addInt(String& s, int v) { char b[12]; snprintf(b, sizeof(b), "%d", v); s += b; }
void addFloat(String& s, float v, int dec) { char b[24]; snprintf(b, sizeof(b), "%.*f", dec, (double)v); s += b; }

// Reuses one String (and its capacity) across polls and appends numbers through
// small stack buffers, so a poll no longer churns 100+ temporary Strings.
String& buildState() {
  static String j;
  j = "";
  j.reserve(10240);
  uint32_t now = millis();
  bool stl = deadlineActive(stlUntil, now), vio = deadlineActive(vioUntil, now), ctlOn = ctlSeen && (now - ctlSeen) < 4000;
  uint32_t frameAge = lastFrameAt ? (now - lastFrameAt) / 1000 : 9999;
  j += "{\"up\":"; addUInt(j, now / 1000);
  j += ",\"cam\":"; addInt(j, camOk ? 1 : 0); j += ",\"frameAge\":"; addUInt(j, frameAge); j += ",\"stale\":"; addInt(j, camOk && frameAge > 10 ? 1 : 0);
  j += ",\"acc\":"; addInt(j, accident ? 1 : 0); j += ",\"accId\":"; addUInt(j, accId); j += ",\"accWhy\":\""; appendEscaped(j, accWhy); j += "\",\"accAgo\":"; addUInt(j, accident ? (now - accAt) / 1000 : 0);
  j += ",\"amb\":"; addInt(j, ambNow() ? 1 : 0);
  // Plate/message text is only published while its banner is active; stale
  // strings must not leak into state after a resolve or a timeout.
  j += ",\"stl\":"; addInt(j, stl ? 1 : 0); j += ",\"stlPlate\":\""; appendEscaped(j, stl ? stlPlate : ""); j += "\",\"stlId\":"; addUInt(j, stlId);
  j += ",\"vio\":"; addInt(j, vio ? 1 : 0); j += ",\"vioPlate\":\""; appendEscaped(j, vio ? vioPlate : ""); j += "\",\"vioMsg\":\""; appendEscaped(j, vio ? vioMsg : ""); j += "\",\"vioId\":"; addUInt(j, vioId);
  j += ",\"nAcc\":"; addUInt(j, nAcc); j += ",\"nAmb\":"; addUInt(j, nAmb); j += ",\"nStl\":"; addUInt(j, nStl); j += ",\"nVio\":"; addUInt(j, nVio);
  j += ",\"mute\":"; addInt(j, mute ? 1 : 0);
  j += ",\"fps\":"; addFloat(j, (lastFrameAt && now - lastFrameAt > 2000) ? 0.0f : fps, 1); j += ",\"ip\":\""; appendEscaped(j, ipStr()); j += "\"";
  j += ",\"ctrl\":{\"on\":"; addInt(j, ctlOn ? 1 : 0); j += ",\"l\":\""; appendEscaped(j, ctlLight); j += "\",\"t\":"; addInt(j, ctlLeft); j += "}";
  j += ",\"set\":{\"g\":"; addUInt(j, setGreenMs); j += ",\"r\":"; addUInt(j, setRedMs); j += ",\"acap\":"; addUInt(j, setAmbCapMs); j += "}";
  j += ",\"dem\":{\"veh\":"; addInt(j, demVeh); j += ",\"mov\":"; addInt(j, demMov); j += ",\"stop\":"; addInt(j, demStop); j += ",\"wait\":"; addInt(j, demWait); j += ",\"fresh\":"; addInt(j, demandFresh(now) ? 1 : 0); j += "}";
  j += ",\"loc\":"; if (hasLoc) { j += "{\"n\":\""; appendEscaped(j, locName); j += "\",\"lat\":"; addFloat(j, locLat, 6); j += ",\"lon\":"; addFloat(j, locLon, 6); j += "}"; } else j += "null";
  j += ",\"stolen\":\""; appendEscaped(j, stolenCsv); j += "\",\"reg\":\""; appendEscaped(j, regCsv); j += "\",\"puc\":\""; appendEscaped(j, pucCsv); j += "\",\"seen\":[";
  uint32_t nSeen = seenN < 6 ? seenN : 6;
  for (uint32_t i = 0; i < nSeen; i++) {
    uint32_t idx = (seenN - 1 - i) % 6;
    if (i) j += ",";
    j += "[\""; appendEscaped(j, seen[idx]); j += "\","; addInt(j, seenFlags[idx]); j += "]";
  }
  j += "],\"ev\":[";
  uint32_t nEv = evN < 32 ? evN : 32;
  for (uint32_t i = 0; i < nEv; i++) {
    uint32_t idx = (evN - 1 - i) % 32;
    if (i) j += ",";
    j += "[\""; appendEscaped(j, ev[idx].t); j += "\",\""; appendEscaped(j, ev[idx].m); j += "\"]";
  }
  j += "]}";
  return j;
}

void hState() { if (!authed()) return; noCache(); server.send(200, "application/json", buildState()); }


void hCtl() {
  if (!ctlAuthed()) return;
  const bool hasL = server.hasArg("l"), hasT = server.hasArg("t");
  String lk; long tv = 0;
  if (hasL) {
    lk = server.arg("l");
    if (lk != "G" && lk != "R" && lk != "A") { server.send(400, "text/plain", "bad l"); return; }
  }
  if (hasT && !parseLongStrict(server.arg("t"), tv)) { server.send(400, "text/plain", "bad t"); return; }
  if (hasL) ctlLight = lk;
  if (hasT) ctlLeft = (int)constrain(tv, 0L, 600L);
  ctlSeen = millis();
  bool stl = deadlineActive(stlUntil, millis());
  String s = String(ambNow() ? 1 : 0) + "," + String(accident ? 1 : 0) + "," + String(stl ? 1 : 0) + "," +
             (stl ? String(stlPlate) : String("----")) + "," + ipStr() + "," + String(mute ? 1 : 0) + "," +
             String(dynGreenMs(ctlSeen)) + "," + String(dynRedMs(ctlSeen)) + "," + String(camOk ? 1 : 0) + "," + String(accId);
  server.send(200, "text/plain", s);
}


String utf8Clean(const String& in) {
  String o; o.reserve(in.length());
  const unsigned char* p = (const unsigned char*)in.c_str();
  int n = in.length();
  for (int i = 0; i < n; ) {
    unsigned char c = p[i];
    int len = c < 0x80 ? 1 : ((c >> 5) == 0x6 ? 2 : ((c >> 4) == 0xE ? 3 : ((c >> 3) == 0x1E ? 4 : 0)));
    bool ok = len > 0 && i + len <= n;
    for (int k = 1; ok && k < len; k++) if ((p[i + k] & 0xC0) != 0x80) ok = false;
    if (ok) { for (int k = 0; k < len; k++) o += (char)p[i + k]; i += len; }
    else i++;
  }
  return o;
}
void hAcc() {
  if (!authed()) return;
  String why = utf8Clean(server.arg("why"));
  if (why.length() == 0) why = "Accident (AI)";
  if (!accident && !deadlineActive(accCool, millis())) raiseAccident(why.c_str());
  server.send(200, "text/plain", "ok");
}
void hAmb() {
  if (!authed()) return;
  uint32_t now = millis();
  if (deadlineActive(ambBlockedAt, now) && ambBlocked) { server.send(409, "text/plain", "corridor capped"); return; }
  if (!lastAmbHitAt || now - lastAmbHitAt > 15000) { ambStartAt = now; nAmb++; countersDirty = true; }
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
  uint32_t now = millis();

  int k = -1, old = 0;
  for (int i = 0; i < 8; i++) {
    if (sg[i].p[0] && strcmp(sg[i].p, n.c_str()) == 0 && now - sg[i].last < PLATE_COOLDOWN_MS + 15000) { k = i; break; }
    if (!sg[i].p[0] || sg[i].last < sg[old].last) old = i;
  }
  if (k < 0) {
    k = old; memset(&sg[k], 0, sizeof(Sight));
    strlcpy(sg[k].p, n.c_str(), sizeof(sg[k].p));
    sg[k].first = now;
  } else if (sg[k].n < CONFIRM_READS && now - sg[k].first > CONFIRM_WINDOW_MS) {
    // Total window for UNCONFIRMED plates (a slow drip cannot confirm forever),
    // but an established sighting is never de-confirmed while it keeps being read.
    sg[k].n = 0; sg[k].first = now;
  }
  if (now - sg[k].lastCount >= 400) { if (sg[k].n < 250) sg[k].n++; sg[k].lastCount = now; }
  sg[k].last = now;
  String p = String(sg[k].p);

  bool confirmed = sg[k].n >= CONFIRM_READS;
  bool stolen = false, inReg = false, inPuc = false;
  if (confirmed) {
    stolen = listHasExactOnly(stolenCsv, p);
    inReg = listHas(regCsv, p);
    inPuc = listHas(pucCsv, p);
  }
  bool raisedStl = false, raisedVio = false;

  if (confirmed && stolen) {
    bool stlActiveSame = deadlineActive(stlUntil, now) && String(stlPlate) == p;
    if (stlActiveSame) { stlUntil = now + FLAG_MS; raisedStl = true; }
    else if (!sg[k].flagStl || now - sg[k].flagStl > PLATE_COOLDOWN_MS) {
      strlcpy(stlPlate, p.c_str(), sizeof(stlPlate)); stlUntil = now + FLAG_MS; stlId++; nStl++; countersDirty = true;
      logEvent("STOLEN VEHICLE spotted: " + p); raisedStl = true;
    }
    if (raisedStl) sg[k].flagStl = now;
  }
  if (confirmed && !stolen) {
    bool unreg = !inReg, nopuc = !inPuc;
    if (unreg || nopuc) {
      bool vioActiveSame = deadlineActive(vioUntil, now) && String(vioPlate) == p;
      if (vioActiveSame) { vioUntil = now + FLAG_MS; raisedVio = true; }
      else if (!sg[k].flagVio || now - sg[k].flagVio > PLATE_COOLDOWN_MS) {
        const char* m = (unreg && nopuc) ? "UNREGISTERED + NO POLLUTION CERT" : (unreg ? "UNREGISTERED VEHICLE" : "NO POLLUTION CERTIFICATE");
        strlcpy(vioPlate, p.c_str(), sizeof(vioPlate)); strlcpy(vioMsg, m, sizeof(vioMsg));
        vioUntil = now + FLAG_MS; vioId++; nVio++; countersDirty = true;
        logEvent(String(m) + ": " + p); raisedVio = true;
      }
      if (raisedVio) sg[k].flagVio = now;
    }
  }
  uint8_t fl = 0;
  if (confirmed) {
    if (stolen) fl |= 1;
    if (!inReg) fl |= 2;
    if (!inPuc) fl |= 4;
    // Publish only confirmed sightings: an unconfirmed read must not show up
    // as "ok" (flags 0) in the dashboard's seen list.
    int idx = -1;
    uint32_t nSeen = seenN < 6 ? seenN : 6;
    for (uint32_t i = 0; i < nSeen; i++) {
      uint32_t ii = (seenN - 1 - i) % 6;
      if (seen[ii] == n) { idx = (int)ii; break; }
    }
    if (idx >= 0) seenFlags[idx] = fl;
    else if (seenN == 0 || seen[(seenN - 1) % 6] != n) { seen[seenN % 6] = n; seenFlags[seenN % 6] = fl; seenN++; }
  }
  bool stlShowing = stolen && deadlineActive(stlUntil, now) && String(stlPlate) == p;
  String resp = "ok";
  if (confirmed && stolen) resp = stlShowing ? "STOLEN" : "FLAG";  // confirmed stolen, cooling down: still alert-worthy
  else if (confirmed && raisedVio) resp = "FLAG";
  else if (confirmed && (fl & 6) && deadlineActive(vioUntil, now) && String(vioPlate) == p) resp = "FLAG";
  server.send(200, "text/plain", resp);
}


// A list edit can invalidate the banner and per-slot cooldown derived from that
// list for the same plate; clear them so the next sighting is re-evaluated.
void clearPlateAlert(const String& n, bool stolenList) {
  for (int i = 0; i < 8; i++) {
    if (!(sg[i].p[0] && n == sg[i].p)) continue;
    if (stolenList) sg[i].flagStl = 0; else sg[i].flagVio = 0;
  }
  if (stolenList) { if (n == stlPlate) stlUntil = 0; }
  else if (n == vioPlate) vioUntil = 0;
}

void hListAdd() {
  if (!authed()) return;
  const char* key; String* L = listRef(server.arg("t"), &key);
  String n = normPlate(server.arg("n"));
  if (!L) { server.send(400, "text/plain", "bad list"); return; }
  if (n == "") { server.send(400, "text/plain", "bad plate"); return; }
  if (!listHasExact(*L, n)) {
    if (L->length() + n.length() + 1 > 1500) { server.send(400, "text/plain", "list full"); return; }
    if (!storageReq()) return;
    // Persist first, then commit RAM: a failed write must not make the
    // duplicate guard swallow the retry.
    String next = *L + (L->length() ? "," : "") + n;
    if (!nvsPutStr(key, next)) { server.send(503, "text/plain", "storage write failed"); return; }
    *L = next;
    logEvent(String("List ") + key + ": added " + n);
    clearPlateAlert(n, strcmp(key, "stolen") == 0);
  }
  server.send(200, "text/plain", "ok");
}
void hListDel() {
  if (!authed()) return;
  const char* key; String* L = listRef(server.arg("t"), &key);
  if (!L) { server.send(400, "text/plain", "bad list"); return; }
  String n = normPlate(server.arg("n"));
  if (n == "") { server.send(400, "text/plain", "bad plate"); return; }
  String out; out.reserve(L->length());
  bool changed = false;
  int s0 = 0;
  while (s0 <= (int)L->length()) {
    int e = L->indexOf(',', s0); if (e < 0) e = L->length();
    String p = L->substring(s0, e);
    if (p.length()) {
      if (p == n) changed = true;   // exact token only: never drop a legacy 4-char entry for another vehicle
      else { if (out.length()) out += ","; out += p; }
    }
    s0 = e + 1;
  }
  if (!changed) { server.send(200, "text/plain", "ok"); return; }   // not listed: no NVS write, no log
  if (!storageReq()) return;
  if (!nvsPutStr(key, out)) { server.send(503, "text/plain", "storage write failed"); return; }
  *L = out;
  logEvent(String("List ") + key + ": removed " + n);
  clearPlateAlert(n, strcmp(key, "stolen") == 0);
  server.send(200, "text/plain", "ok");
}

void hLoc() {
  if (!authed()) return;
  if (server.arg("clear") == "1") {
    if (!storageReq()) return;
    if (!nvsPutBool("lh", false)) { server.send(503, "text/plain", "storage write failed"); return; }
    hasLoc = false;
    server.send(200, "text/plain", "ok"); return;
  }
  double la, lo;
  if (!server.hasArg("lat") || !server.hasArg("lon") ||
      !parseDoubleStrict(server.arg("lat"), la) || !parseDoubleStrict(server.arg("lon"), lo) ||
      !validLatLon(la, lo)) { server.send(400, "text/plain", "bad location"); return; }
  String c = sanitizeLocName(server.arg("name"));
  if (hasLoc && locLat == (float)la && locLon == (float)lo && String(locName) == c) { server.send(200, "text/plain", "ok"); return; }
  if (!storageReq()) return;
  // Write coords/name first and the valid flag last; commit RAM only if all
  // writes succeeded, so a failed write stays retryable.
  bool ok = nvsPutFloat("la", (float)la);
  ok = nvsPutFloat("lo", (float)lo) && ok;
  ok = nvsPutStr("ln", c) && ok;
  if (ok) ok = nvsPutBool("lh", true);
  if (!ok) { server.send(503, "text/plain", "storage write failed"); return; }
  strlcpy(locName, c.c_str(), sizeof(locName)); locLat = (float)la; locLon = (float)lo; hasLoc = true;
  logEvent("Location saved: " + c);
  server.send(200, "text/plain", "ok");
}
void hResolve() {
  if (!authed()) return;
  String t = server.arg("type");
  if (t == "acc") {
    if (accident) { logEvent("Accident marked resolved"); accCool = millis() + ACC_COOLDOWN_MS; }
    accident = false;
    accWhy[0] = 0;
    // The evidence image belongs to the resolved accident; mux owns accLen.
    if (mux) xSemaphoreTake(mux, portMAX_DELAY);
    accLen = 0;
    if (mux) xSemaphoreGive(mux);
    if (countersDirty) saveCounters();
  }
  else if (t == "stl") { String p = String(stlPlate); stlUntil = 0; clearPlateAlert(p, true); stlPlate[0] = 0; }
  else if (t == "vio") { String p = String(vioPlate); vioUntil = 0; clearPlateAlert(p, false); vioPlate[0] = 0; vioMsg[0] = 0; }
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
    if (!lastAmbHitAt || now - lastAmbHitAt > 15000) { ambStartAt = now; nAmb++; countersDirty = true; }
    lastAmbHitAt = now;
    ambUntil = now + 15000;
  }
  else { server.send(400, "text/plain", "bad type"); return; }
  server.send(200, "text/plain", "ok");
}
void hMute() {
  if (!authed()) return;
  String v = server.arg("v");
  if (v != "0" && v != "1") { server.send(400, "text/plain", "bad value"); return; }
  bool m = v == "1";
  if (m != mute) {
    if (!storageReq()) return;
    if (!nvsPutBool("mute", m)) { server.send(503, "text/plain", "storage write failed"); return; }
    mute = m;
  }
  server.send(200, "text/plain", "ok");
}
void hDemand() {
  if (!authed()) return;
  long v;
  // Parse everything into locals first: a bad later field must not leave the
  // earlier ones committed, and a bare call must not refresh demAt.
  int veh = demVeh, mov = demMov, stop = demStop, wait = demWait;
  bool any = false;
  if (server.hasArg("veh"))  { if (!parseLongStrict(server.arg("veh"), v))  { server.send(400, "text/plain", "bad veh");  return; } veh  = (int)constrain(v, 0L, 50L);  any = true; }
  if (server.hasArg("mov"))  { if (!parseLongStrict(server.arg("mov"), v))  { server.send(400, "text/plain", "bad mov");  return; } mov  = (int)constrain(v, 0L, 50L);  any = true; }
  if (server.hasArg("stop")) { if (!parseLongStrict(server.arg("stop"), v)) { server.send(400, "text/plain", "bad stop"); return; } stop = (int)constrain(v, 0L, 50L);  any = true; }
  if (server.hasArg("wait")) { if (!parseLongStrict(server.arg("wait"), v)) { server.send(400, "text/plain", "bad wait"); return; } wait = (int)constrain(v, 0L, 600L); any = true; }
  if (any) { demVeh = veh; demMov = mov; demStop = stop; demWait = wait; demAt = millis(); }
  server.send(200, "text/plain", "ok");
}
void hSettings() {
  if (!authed()) return;
  uint32_t g = setGreenMs, r = setRedMs, a = setAmbCapMs;
  long v;
  if (server.hasArg("g"))  { if (!parseLongStrict(server.arg("g"), v) || v < 3000 || v > 120000) { server.send(400, "text/plain", "green out of range"); return; } g = (uint32_t)v; }
  if (server.hasArg("r"))  { if (!parseLongStrict(server.arg("r"), v) || v < 3000 || v > 120000) { server.send(400, "text/plain", "red out of range"); return; } r = (uint32_t)v; }
  if (server.hasArg("acap")) { if (!parseLongStrict(server.arg("acap"), v) || v < 10000 || v > 120000) { server.send(400, "text/plain", "cap out of range"); return; } a = (uint32_t)v; }
  bool changed = g != setGreenMs || r != setRedMs || a != setAmbCapMs;
  if (changed && !storageReq()) return;
  // Commit each field only after its NVS write succeeded, so a failed write
  // does not look saved and does not block the retry.
  bool ok = true;
  if (g != setGreenMs) { if (nvsPutU32("gms", g)) setGreenMs = g; else ok = false; }
  if (r != setRedMs) { if (nvsPutU32("rms", r)) setRedMs = r; else ok = false; }
  if (a != setAmbCapMs) { if (nvsPutU32("acap", a)) setAmbCapMs = a; else ok = false; }
  if (!ok) { server.send(503, "text/plain", "storage write failed"); return; }
  if (changed) logEvent("Settings saved: green " + String(setGreenMs/1000) + "s red " + String(setRedMs/1000) + "s");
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
    if (badSecret(CW_ADMIN_PIN) || strlen(CW_ADMIN_PIN) < 6) { pinOk = false; Serial.println("ERROR: CW_ADMIN_PIN must be >=6 chars and not a placeholder — auth REFUSED until fixed in config.h"); }
    if (badSecret(CW_CTL_TOKEN) || strlen(CW_CTL_TOKEN) < 16) { tokenOk = false; Serial.println("ERROR: CW_CTL_TOKEN must be >=16 chars and not a placeholder — auth REFUSED until fixed in config.h"); }
    if (badSecret(CW_AP_PASS) || strlen(CW_AP_PASS) < 8 || strlen(CW_AP_PASS) > 63) { apOk = false; Serial.println("ERROR: CW_AP_PASS must be 8-63 chars and not a placeholder — softAP disabled until fixed in config.h"); }
  }

  storageOk = prefs.begin("guard", false);
  if (!storageOk) Serial.println("ERROR: NVS open failed — lists/settings will not persist, writes return 503");
  if (storageOk) {
    stolenCsv = prefs.getString("stolen", "");
    regCsv = prefs.getString("reg", "");
    pucCsv = prefs.getString("puc", "");
    auto cleanCsv = [](String& csv, const char* key) {
      if (!csv.length()) return;
      String out; out.reserve(csv.length());
      int a = 0, dropped = 0, legacy = 0;
      while (a <= (int)csv.length()) {
        int b = csv.indexOf(',', a); if (b < 0) b = csv.length();
        String tok = normPlate(csv.substring(a, b));
        if (tok.length() == 4) legacy++;
        if (tok.length() && !listHasExactOnly(out, tok)) { if (out.length()) out += ","; out += tok; }
        else if (b > a) dropped++;
        a = b + 1;
      }
      if (legacy) Serial.printf("%s list: %d legacy last-4 token(s) kept, exact match only (no suffix policy)\n", key, legacy);
      if (out == csv) return;
      if (!out.length()) { Serial.printf("WARNING: %s list would migrate to empty from %u chars - kept as-is\n", key, (unsigned)csv.length()); return; }
      // Keep the original recoverable; never overwrite an older backup.
      String rawKey = String(key) + "_raw";
      if (!prefs.isKey(rawKey.c_str()) && !nvsPutStr(rawKey.c_str(), csv)) {
        Serial.printf("WARNING: %s backup write failed - migration skipped\n", key);
        return;
      }
      if (!nvsPutStr(key, out)) { Serial.printf("WARNING: %s migration not persisted - old list kept\n", key); return; }
      csv = out;
      Serial.printf("Migrated %s list (normalized, %d token(s) dropped, backup in %s)\n", key, dropped, rawKey.c_str());
    };
    cleanCsv(stolenCsv, "stolen"); cleanCsv(regCsv, "reg"); cleanCsv(pucCsv, "puc");
    setGreenMs  = clampMs(prefs.getUInt("gms", 15000), 3000, 120000);
    setRedMs    = clampMs(prefs.getUInt("rms", 15000), 3000, 120000);
    setAmbCapMs = clampMs(prefs.getUInt("acap", 45000), 10000, 120000);
    mute = prefs.getBool("mute", false);
    CounterBlob cb;
    if (prefs.isKey("ctr") && prefs.getBytes("ctr", &cb, sizeof(cb)) == sizeof(cb) &&
        cb.magic == CTR_MAGIC && cb.ver == CTR_VER) {
      nAcc = cb.nacc; nAmb = cb.namb; nStl = cb.nstl; nVio = cb.nvio;
      accId = cb.accid; stlId = cb.stlid; vioId = cb.vioid;
    } else if (prefs.isKey("ctr") && prefs.getBytesLength("ctr") == 28) {
      // Legacy blob from the previous firmware (7 x uint32, no magic), same field order.
      uint32_t v[7];
      if (prefs.getBytes("ctr", v, sizeof(v)) == sizeof(v)) {
        nAcc = v[0]; nAmb = v[1]; nStl = v[2]; nVio = v[3];
        accId = v[4]; stlId = v[5]; vioId = v[6];
      }
    } else {
      nAcc = prefs.getUInt("nacc", 0); nAmb = prefs.getUInt("namb", 0);
      nStl = prefs.getUInt("nstl", 0); nVio = prefs.getUInt("nvio", 0);
      accId = prefs.getUInt("accid", 0); stlId = prefs.getUInt("stlid", 0); vioId = prefs.getUInt("vioid", 0);
    }
    hasLoc = prefs.getBool("lh", false);
    locLat = prefs.getFloat("la", 0); locLon = prefs.getFloat("lo", 0);
    strlcpy(locName, sanitizeLocName(prefs.getString("ln", "")).c_str(), sizeof(locName));
    if (hasLoc && !validLatLon(locLat, locLon)) { hasLoc = false; Serial.println("WARNING: stored location invalid — cleared"); nvsPutBool("lh", false); }
  }

  // Frame buffers live in PSRAM only: without PSRAM the 3 x 120 KB mallocs
  // would eat the internal heap and can break boot. Allocate after the camera
  // is up. If that fails, the camera's own frame buffers are the biggest PSRAM
  // user: deinit, re-init once at QVGA and retry instead of staying offline
  // until a reboot.
  if (!psramFound()) { Serial.println("WARNING: no PSRAM — camera capture disabled, signal API still runs."); }
  else if (!initCamera()) { Serial.println("Camera init failed — continuing without camera (signal API still runs)"); }
  else if (!allocFrameBufs()) {
    Serial.println("WARNING: frame buffers unavailable - retrying once at QVGA after camera deinit");
    esp_camera_deinit(); camOk = false;
    if (initCamera(FRAMESIZE_QVGA) && allocFrameBufs()) {
      Serial.println("Camera: buffers allocated on the QVGA retry");
    } else {
      Serial.println("WARNING: frame buffers unavailable — camera capture disabled, signal API still runs.");
      freeFrameBufs();
      esp_camera_deinit(); camOk = false;
    }
  }

  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  if (apOk) { if (!WiFi.softAP(AP_SSID, AP_PASS)) Serial.println("ERROR: softAP failed — check CW_AP_PASS (8-63 chars)"); }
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

  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/", HTTP_HEAD, []() { server.send_P(200, "text/html", ""); });   // HEAD: headers only
  server.on("/capture", HTTP_GET, hCapture);
  server.on("/capture", HTTP_HEAD, hCapture);
  server.on("/evidence.jpg", HTTP_GET, hEvidence);
  server.on("/evidence.jpg", HTTP_HEAD, hEvidence);
  server.on("/api/state", HTTP_GET, hState);
  server.on("/api/s", HTTP_GET, hCtl);
  server.on("/api/acc", HTTP_GET, hAcc);
  server.on("/api/amb", HTTP_GET, hAmb);
  server.on("/api/plate", HTTP_GET, hPlate);
  server.on("/api/loc", HTTP_GET, hLoc);
  server.on("/api/list/add", HTTP_GET, hListAdd);
  server.on("/api/list/del", HTTP_GET, hListDel);
  server.on("/api/resolve", HTTP_GET, hResolve);
  server.on("/api/sim", HTTP_GET, hSim);
  server.on("/api/mute", HTTP_GET, hMute);
  server.on("/api/demand", HTTP_GET, hDemand);
  server.on("/api/settings", HTTP_GET, hSettings);
  server.on("/api/ambclear", HTTP_GET, hAmbClear);
  server.on("/api/ping", HTTP_GET, hPing);
  server.onNotFound([]() { sendText(404, "not found"); });
  static const char* kAuthHeaders[] = {"X-Pin", "X-Token"};
  server.collectHeaders(kAuthHeaders, 2);  // WebServer drops unlisted headers: auth would always fail without this
  server.begin();

  logEvent("System online");
  if (camOk && lastJpg && accJpg && sendBuf && mux) {
    // Priority 1, not 2: the web server (loopTask) also runs on core 1, and
    // with the 100 ms capture gate the camera does not need to preempt it.
    if (xTaskCreatePinnedToCore(camTask, "cam", 8192, NULL, 1, &camTaskHandle, 1) != pdPASS) {
      Serial.println("ERROR: camera task creation failed — camera offline");
      camTaskHandle = nullptr;
      camOk = false;
      esp_camera_deinit();
      freeFrameBufs();
    }
  }
}

void loop() {
  if (ambBlocked && !deadlineActive(ambBlockedAt, millis())) { ambBlocked = false; ambBlockedAt = 0; lastAmbHitAt = 0; ambStartAt = 0; }
  server.handleClient();
  uint32_t now = millis();
  if (countersDirty && (!countersFlushAt || now - countersFlushAt >= 45000)) saveCounters();
  static bool stackLogged = false;
  static uint32_t lastStackChk = 0;
  if (camTaskHandle && (!lastStackChk || now - lastStackChk > 30000)) {
    lastStackChk = now;
    UBaseType_t wm = uxTaskGetStackHighWaterMark(camTaskHandle);
    // Warn while there is still room to act, not after the first overflow.
    if (wm < 1024) Serial.printf("WARNING: cam task stack low (%u bytes free) - shorten encode path or raise stack\n", (unsigned)wm);
    else if (!stackLogged) { stackLogged = true; Serial.printf("cam task stack high-water: %u bytes free\n", (unsigned)wm); }
  }
  static bool ambPrev = false;
  bool a = ambNow();
  if (a && !ambPrev) logEvent("Ambulance detected: green corridor");
  if (a && !ambBlocked && ambStartAt && now - ambStartAt > setAmbCapMs) {
    ambUntil = 0; ambBlocked = true; ambBlockedAt = now + 120000UL;
    logEvent("Ambulance corridor capped — back to normal");
  }
  if (ambBlocked && !deadlineActive(ambBlockedAt, now)) { ambBlocked = false; ambBlockedAt = 0; lastAmbHitAt = 0; ambStartAt = 0; }
  if (!a && ambPrev) { logEvent("Ambulance passed: back to normal"); ambStartAt = 0; lastAmbHitAt = 0; }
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
