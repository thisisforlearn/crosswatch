


















#include "esp_camera.h"
#include "img_converters.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <time.h>
#include <"page.h">
#include "config.h"
#include <cctype>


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
float fps = 0;


volatile bool accident = false;
uint32_t accId = 0, accAt = 0, accCool = 0, nAcc = 0, nAmb = 0, nStl = 0;
char accWhy[48] = "";
uint32_t ambUntil = 0;
char stlPlate[24] = "----"; uint32_t stlUntil = 0, stlId = 0;
char vioPlate[24] = "----", vioMsg[48] = ""; uint32_t vioUntil = 0, vioId = 0, nVio = 0;
bool mute = false;


String stolenCsv = "", regCsv = "", pucCsv = "";
String seen[6]; int seenN = 0;
struct Sight { char p[24]; uint8_t n; uint32_t last, flagged; };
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
  return o.length() >= 4 ? o : String("");
}

bool near1(const String& a, const String& b) {
  if (a.length() != b.length()) return false;
  int d = 0;
  for (unsigned i = 0; i < a.length(); i++) if (a[i] != b[i] && ++d > 1) return false;
  return true;
}
bool listHas(const String& csv, const String& p) {
  int s = 0;
  while (s <= (int)csv.length()) {
    int e = csv.indexOf(',', s); if (e < 0) e = csv.length();
    String x = csv.substring(s, e);
    if (x.length() && (x == p || (x.length() == 4 && p.length() > 4 && p.endsWith(x)) || (FUZZY_MATCH && near1(x, p)))) return true;
    s = e + 1;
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
int plateFlags(const String& p) {            
  return (listHas(stolenCsv, p) ? 1 : 0) | (listHas(regCsv, p) ? 0 : 2) | (listHas(pucCsv, p) ? 0 : 4);
}

String ipStr() { return WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("AP 192.168.4.1"); }
bool ambNow() { return (int32_t)(ambUntil - millis()) > 0; }
String jsonEsc(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') o += "\\\"";
    else if (c == '\\') o += "\\\\";
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if ((unsigned char)c < 32) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
    else o += c;
  }
  return o;
}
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
  if (demandFresh(now) && demWait >= 40) r = 5000;
  return clampMs(r, 3000, 120000);
}
void saveCounters() {
  prefs.putUInt("nacc", nAcc); prefs.putUInt("namb", nAmb);
  prefs.putUInt("nstl", nStl); prefs.putUInt("nvio", nVio);
}

void raiseAccident(const char* why) {
  if (accident) return;
  accident = true; accId++; nAcc++; accAt = millis(); saveCounters();
  strlcpy(accWhy, why, sizeof(accWhy));
  xSemaphoreTake(mux, portMAX_DELAY);
  if (lastJpg && accJpg && lastLen && lastLen <= JPG_CAP) { memcpy(accJpg, lastJpg, lastLen); accLen = lastLen; }
  xSemaphoreGive(mux);
  logEvent(String("ACCIDENT: ") + why);
}



void storeFrame(camera_fb_t* fb) {
  if (!fb || !fb->buf || fb->len == 0 || !lastJpg) return;
  uint8_t* jpgBuf = nullptr;
  size_t jpgLen = 0;
  bool encoded = fmt2jpg(fb->buf, fb->len, fb->width, fb->height, fb->format, JPEG_QUALITY, &jpgBuf, &jpgLen);
  if (encoded && jpgBuf && jpgLen > 0 && jpgLen <= JPG_CAP) {
    xSemaphoreTake(mux, portMAX_DELAY);
    memcpy(lastJpg, jpgBuf, jpgLen);
    lastLen = jpgLen;
    xSemaphoreGive(mux);
  }
  if (jpgBuf) free(jpgBuf);
}

void camTask(void*) {
  uint32_t t0 = millis(), lastEnc = 0; int n = 0;
  for (;;) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) { vTaskDelay(pdMS_TO_TICKS(30)); continue; }
    uint32_t now = millis();
    if (now - lastEnc >= 100) {
      storeFrame(fb); lastEnc = now;
      if (++n >= 10) { fps = n * 1000.0f / (now - t0); n = 0; t0 = now; }
    }
    esp_camera_fb_return(fb);
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

bool initCamera() {
  
  
  const pixformat_t formats[] = { PIXFORMAT_RGB565, PIXFORMAT_GRAYSCALE };
  for (size_t k = 0; k < 2; k++) {
    camera_config_t c = {};
    c.ledc_channel = LEDC_CHANNEL_0; c.ledc_timer = LEDC_TIMER_0;
    c.pin_d0 = Y2_GPIO_NUM; c.pin_d1 = Y3_GPIO_NUM; c.pin_d2 = Y4_GPIO_NUM; c.pin_d3 = Y5_GPIO_NUM;
    c.pin_d4 = Y6_GPIO_NUM; c.pin_d5 = Y7_GPIO_NUM; c.pin_d6 = Y8_GPIO_NUM; c.pin_d7 = Y9_GPIO_NUM;
    c.pin_xclk = XCLK_GPIO_NUM; c.pin_pclk = PCLK_GPIO_NUM; c.pin_vsync = VSYNC_GPIO_NUM; c.pin_href = HREF_GPIO_NUM;
    c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
    c.pin_pwdn = PWDN_GPIO_NUM; c.pin_reset = RESET_GPIO_NUM;
    c.xclk_freq_hz = 20000000;
    // jpeg_quality only applies to PIXFORMAT_JPEG, which we do not use (we re-encode via fmt2jpg).
    c.pixel_format = formats[k];
    c.frame_size = CAM_FRAME;
    c.fb_count = 2;
    c.fb_location = CAMERA_FB_IN_PSRAM;
    c.grab_mode = CAMERA_GRAB_LATEST;
    if (esp_camera_init(&c) == ESP_OK) {
      sensor_t* s = esp_camera_sensor_get();
      s->set_vflip(s, CAM_VFLIP); s->set_hmirror(s, CAM_HMIRROR);
      Serial.println(k == 0 ? "Camera: colour (RGB565) mode" : "Camera: grayscale fallback mode"); camOk = true;
      return true;
    }
    esp_camera_deinit();
  }
  return false;
}


bool authed() {
  uint32_t now = millis();
  if ((int32_t)(pinLockUntil - now) > 0) { server.send(429, "text/plain", "too many tries"); return false; }
  if (server.header("X-Pin") == String(CW_ADMIN_PIN)) { pinFails = 0; return true; }
  if (++pinFails >= 5) { pinLockUntil = now + 60000; pinFails = 0; server.send(429, "text/plain", "locked, try later"); return false; }
  server.send(403, "text/plain", "bad pin"); return false;
}
bool ctlAuthed() {
  if (server.header("X-Token") == String(CW_CTL_TOKEN)) return true;
  return authed();
}
void noCache() { server.sendHeader("Cache-Control", "no-store"); }

void sendJpeg(uint8_t* src, size_t& lenRef) {
  if (!camOk) { server.send(503, "text/plain", "camera offline"); return; }
  xSemaphoreTake(mux, portMAX_DELAY);
  size_t len = lenRef;
  if (src && sendBuf && len && len <= JPG_CAP) memcpy(sendBuf, src, len);
  xSemaphoreGive(mux);
  if (!len) { server.send(404, "text/plain", "no image"); return; }
  if (len > JPG_CAP) { server.send(500, "text/plain", "bad frame"); return; }
  noCache();
  server.setContentLength(len);
  server.send(200, "image/jpeg", "");
  server.client().write(sendBuf, len);
}
void hCapture()  { sendJpeg(lastJpg, lastLen); }
void hEvidence() { sendJpeg(accJpg, accLen); }

String buildState() {
  uint32_t now = millis();
  bool stl = now < stlUntil, ctlOn = ctlSeen && (now - ctlSeen) < 4000;
  String j; j.reserve(4096);
  j += "{\"up\":" + String(now / 1000);
  j += ",\"cam\":" + String(camOk ? 1 : 0);
  j += ",\"acc\":" + String(accident ? 1 : 0) + ",\"accId\":" + String(accId) + ",\"accWhy\":\"" + jsonEsc(accWhy) + "\",\"accAgo\":" + String(accident ? (now - accAt) / 1000 : 0);
  j += ",\"amb\":" + String(ambNow() ? 1 : 0);
  j += ",\"stl\":" + String(stl ? 1 : 0) + ",\"stlPlate\":\"" + jsonEsc(stlPlate) + "\",\"stlId\":" + String(stlId);
  j += ",\"vio\":" + String(now < vioUntil ? 1 : 0) + ",\"vioPlate\":\"" + jsonEsc(vioPlate) + "\",\"vioMsg\":\"" + jsonEsc(vioMsg) + "\",\"vioId\":" + String(vioId);
  j += ",\"nAcc\":" + String(nAcc) + ",\"nAmb\":" + String(nAmb) + ",\"nStl\":" + String(nStl) + ",\"nVio\":" + String(nVio);
  j += ",\"mute\":" + String(mute ? 1 : 0);
  j += ",\"fps\":" + String(fps, 1) + ",\"ip\":\"" + jsonEsc(ipStr()) + "\"";
  j += ",\"ctrl\":{\"on\":" + String(ctlOn ? 1 : 0) + ",\"l\":\"" + jsonEsc(ctlLight) + "\",\"t\":" + String(ctlLeft) + "}";
  j += ",\"set\":{\"g\":" + String(setGreenMs) + ",\"r\":" + String(setRedMs) + ",\"acap\":" + String(setAmbCapMs) + "}";
  j += ",\"dem\":{\"veh\":" + String(demVeh) + ",\"mov\":" + String(demMov) + ",\"stop\":" + String(demStop) + ",\"wait\":" + String(demWait) + ",\"fresh\":" + String(demandFresh(now) ? 1 : 0) + "}";
  j += ",\"loc\":" + (hasLoc ? String("{\"n\":\"") + jsonEsc(locName) + "\",\"lat\":" + String(locLat, 6) + ",\"lon\":" + String(locLon, 6) + "}" : String("null"));
  j += ",\"stolen\":\"" + jsonEsc(stolenCsv) + "\",\"reg\":\"" + jsonEsc(regCsv) + "\",\"puc\":\"" + jsonEsc(pucCsv) + "\",\"seen\":[";
  bool first = true;
  for (int k = seenN - 1; k >= 0 && k > seenN - 7; k--) {
    if (!first) j += ","; first = false;
    j += "[\"" + jsonEsc(seen[k % 6]) + "\"," + String(plateFlags(seen[k % 6])) + "]";
  }
  j += "],\"ev\":[";
  first = true;
  for (int k = evN - 1; k >= 0 && k > evN - 33; k--) {
    if (!first) j += ","; first = false;
    j += String("[\"") + jsonEsc(ev[k % 32].t) + "\",\"" + jsonEsc(ev[k % 32].m) + "\"]";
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
  bool stl = millis() < stlUntil;
  String s = String(ambNow() ? 1 : 0) + "," + String(accident ? 1 : 0) + "," + String(stl ? 1 : 0) + "," +
             (stl ? String(stlPlate) : String("----")) + "," + ipStr() + "," + String(mute ? 1 : 0) + "," +
             String(dynGreenMs(ctlSeen)) + "," + String(dynRedMs(ctlSeen)) + "," + String(camOk ? 1 : 0) + "," + String(accId);
  server.send(200, "text/plain", s);
}


void hAcc() {
  if (!authed()) return;
  String why = server.arg("why");
  if (why.length() == 0) why = "Accident (AI)";
  if (!accident && millis() > accCool) raiseAccident(why.c_str());
  server.send(200, "text/plain", "ok");
}
void hAmb() {
  if (!authed()) return;
  if (!ambBlocked) {
    if (!ambNow()) ambStartAt = millis();
    ambUntil = millis() + AMB_HOLD_MS;
  }
  server.send(200, "text/plain", "ok");
}
void hAmbClear() {
  if (!authed()) return;
  ambBlocked = false; ambUntil = 0;
  server.send(200, "text/plain", "ok");
}


void hPlate() {
  if (!authed()) return;
  String n = normPlate(server.arg("n"));
  if (n == "") { server.send(400, "text/plain", "bad plate"); return; }
  if (seenN == 0 || seen[(seenN - 1) % 6] != n) { seen[seenN % 6] = n; seenN++; }
  uint32_t now = millis();

  int k = -1, old = 0;
  for (int i = 0; i < 8; i++) {
    if (sg[i].p[0] && now - sg[i].last < 15000 && near1(String(sg[i].p), n)) { k = i; break; }
    if (sg[i].last < sg[old].last || !sg[i].p[0]) old = i;
  }
  if (k < 0) { k = old; memset(&sg[k], 0, sizeof(Sight)); strlcpy(sg[k].p, n.c_str(), sizeof(sg[k].p)); }
  if (sg[k].n < 250) sg[k].n++;
  sg[k].last = now;
  String p = String(sg[k].p);

  bool stolen = listHas(stolenCsv, p);
  if (stolen && now < stlUntil && String(stlPlate) == p) stlUntil = now + FLAG_MS;

  if (sg[k].n >= CONFIRM_READS && (sg[k].flagged == 0 || now - sg[k].flagged > PLATE_COOLDOWN_MS)) {
    bool raised = false;
    if (stolen && !(now < stlUntil && String(stlPlate) == p)) {
      strlcpy(stlPlate, p.c_str(), sizeof(stlPlate)); stlUntil = now + FLAG_MS; stlId++; nStl++; saveCounters();
      logEvent("STOLEN VEHICLE spotted: " + p); raised = true;
    } else if (stolen) raised = true;
    bool unreg = !listHas(regCsv, p), nopuc = !listHas(pucCsv, p);
    if (unreg || nopuc) {
      const char* m = (unreg && nopuc) ? "UNREGISTERED + NO POLLUTION CERT" : (unreg ? "UNREGISTERED VEHICLE" : "NO POLLUTION CERTIFICATE");
      strlcpy(vioPlate, p.c_str(), sizeof(vioPlate)); strlcpy(vioMsg, m, sizeof(vioMsg));
      vioUntil = now + FLAG_MS; vioId++; nVio++; saveCounters();
      logEvent(String(m) + ": " + p); raised = true;
    }
    if (raised) sg[k].flagged = now;
  }
  server.send(200, "text/plain", stolen ? "STOLEN" : (plateFlags(p) & 6 ? "FLAG" : "ok"));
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
  String n = normPlate(server.arg("n")), out = ""; int s = 0;
  while (s <= (int)L->length()) {
    int e = L->indexOf(',', s); if (e < 0) e = L->length();
    String p = L->substring(s, e);
    if (p.length() && p != n) { if (out.length()) out += ","; out += p; }
    s = e + 1;
  }
  *L = out; prefs.putString(key, *L); logEvent(String("List ") + key + ": removed " + n);
  server.send(200, "text/plain", "ok");
}

void hLoc() {
  if (!authed()) return;
  if (server.arg("clear") == "1") { hasLoc = false; prefs.putBool("lh", false); server.send(200, "text/plain", "ok"); return; }
  float la = server.arg("lat").toFloat(), lo = server.arg("lon").toFloat();
  if (fabsf(la) > 90 || fabsf(lo) > 180 || (la == 0 && lo == 0)) { server.send(400, "text/plain", "bad location"); return; }
  String n = server.arg("name"), c = "";
  for (unsigned i = 0; i < n.length() && c.length() < 40; i++) if (n[i] >= 32 && n[i] != '"' && n[i] != '\\') c += n[i];
  strlcpy(locName, c.c_str(), sizeof(locName)); locLat = la; locLon = lo; hasLoc = true;
  prefs.putString("ln", c); prefs.putFloat("la", la); prefs.putFloat("lo", lo); prefs.putBool("lh", true);
  logEvent("Location saved: " + c);
  server.send(200, "text/plain", "ok");
}
void hResolve() {
  if (!authed()) return;
  if (accident) logEvent("Accident marked resolved");
  accident = false; accCool = millis() + ACC_COOLDOWN_MS; stlUntil = 0; vioUntil = 0;
  server.send(200, "text/plain", "ok");
}
void hSim() {
  if (!authed()) return;
  String t = server.arg("type");
  if (t == "accident") { accCool = 0; raiseAccident("Simulated accident (test)"); }
  else if (t == "ambulance") ambUntil = millis() + 15000;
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
  long g = server.arg("g").toInt(), r = server.arg("r").toInt(), a = server.arg("acap").toInt();
  if (g <= 0 || r <= 0 || a <= 0) { server.send(400, "text/plain", "bad settings"); return; }
  setGreenMs  = clampMs((uint32_t)g, 3000, 120000);
  setRedMs    = clampMs((uint32_t)r, 3000, 120000);
  setAmbCapMs = clampMs((uint32_t)a, 10000, 120000);
  prefs.putUInt("gms", setGreenMs); prefs.putUInt("rms", setRedMs); prefs.putUInt("acap", setAmbCapMs);
  logEvent("Settings saved: green " + String(setGreenMs/1000) + "s red " + String(setRedMs/1000) + "s");
  server.send(200, "text/plain", "ok");
}
void hPing()  { if (!authed()) return; server.send(200, "text/plain", "ok"); }


void setup() {
  Serial.begin(115200);
  mux = xSemaphoreCreateMutex();

  lastJpg = (uint8_t*)bigAlloc(JPG_CAP); accJpg = (uint8_t*)bigAlloc(JPG_CAP); sendBuf = (uint8_t*)bigAlloc(JPG_CAP);
  if (!psramFound()) Serial.println("WARNING: no PSRAM — camera capture disabled, signal API still runs.");
  if (!lastJpg || !accJpg || !sendBuf) Serial.println("WARNING: frame buffers unavailable — camera capture disabled, signal API still runs.");

  prefs.begin("guard", false);
  stolenCsv = prefs.getString("stolen", "");
  hasLoc = prefs.getBool("lh", false); locLat = prefs.getFloat("la", 0); locLon = prefs.getFloat("lo", 0);
  strlcpy(locName, prefs.getString("ln", "").c_str(), sizeof(locName));
  regCsv = prefs.getString("reg", "");
  pucCsv = prefs.getString("puc", "");
  setGreenMs  = clampMs(prefs.getUInt("gms", 15000), 3000, 120000);
  setRedMs    = clampMs(prefs.getUInt("rms", 15000), 3000, 120000);
  setAmbCapMs = clampMs(prefs.getUInt("acap", 45000), 10000, 120000);
  mute = prefs.getBool("mute", false);
  nAcc = prefs.getUInt("nacc", 0); nAmb = prefs.getUInt("namb", 0);
  nStl = prefs.getUInt("nstl", 0); nVio = prefs.getUInt("nvio", 0);

  if (!initCamera()) { Serial.println("Camera init failed — continuing without camera (signal API still runs)"); }

  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  WiFi.softAP(AP_SSID, AP_PASS);                 
  WiFi.begin(STA_SSID, STA_PASS);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) { delay(250); Serial.print("."); }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Dashboard:  http://" + WiFi.localIP().toString());
    configTime(CW_NTP_TZ_SEC, 0, "pool.ntp.org", "time.google.com");     
    if (MDNS.begin(CW_HOSTNAME)) { MDNS.addService("http", "tcp", 80); Serial.println("or http://crosswatch.local"); }
  } else {
    Serial.println("No venue WiFi. Join WiFi '" + String(AP_SSID) + "' and open http://192.168.4.1");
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
  server.begin();

  logEvent("System online");
  if (camOk && lastJpg) xTaskCreatePinnedToCore(camTask, "cam", 8192, NULL, 1, NULL, 0);
}

void loop() {
  server.handleClient();
  uint32_t now = millis();
  static bool ambPrev = false;
  bool a = ambNow();
  if (a && !ambPrev) { nAmb++; saveCounters(); ambStartAt = now; logEvent("Ambulance detected: green corridor"); }
  if (a && !ambBlocked && ambStartAt && now - ambStartAt > setAmbCapMs) {
    ambUntil = 0; ambBlocked = true; a = false;
    logEvent("Ambulance corridor capped — back to normal");
  }
  if (!a && ambPrev) logEvent("Ambulance passed: back to normal");
  ambPrev = a;
  static uint32_t lastWifiTry = 0;
  if (STA_SSID[0] && WiFi.status() != WL_CONNECTED && now - lastWifiTry > 30000) {
    lastWifiTry = now; WiFi.reconnect();
  }
  delay(2);
}
