import re
P = r'firmware\esp32_cam\esp32_cam.ino'
s = open(P, encoding='utf-8').read()
def rep(old, new, n=1):
    global s
    c = s.count(old)
    assert c == n, f'count {c}!={n} for {old[:80]!r}'
    s = s.replace(old, new)
def rex(pat, new, flags=re.S):
    global s
    s2, c = re.subn(pat, lambda m: new, s, count=1, flags=flags)
    assert c == 1, f'regex not matched: {pat[:80]}'
    s = s2

# 1 compile-breaking include
rep('#include <"page.h">', '#include "page.h"')
rep('#include <cctype>', '#include <cctype>\n#include <cmath>\n#include <cstring>')

# globals for auth/frame-age/amb episode/services
rep('int demVeh = 0, demMov = 0, demStop = 0, demWait = 0; uint32_t demAt = 0;',
    '''int demVeh = 0, demMov = 0, demStop = 0, demWait = 0; uint32_t demAt = 0;
bool secretsOk = true, servicesStarted = false;
uint32_t lastFrameAt = 0, lastAmbHitAt = 0, ambBlockedAt = 0;
struct IpFail { char ip[16]; uint8_t fails; uint32_t lockUntil; };
IpFail ipFails[8]; int ipFailNext = 0;
bool deadlineActive(uint32_t deadline, uint32_t now) { return (int32_t)(deadline - now) > 0; }
bool secretEq(const String& a, const char* b) {
  if (!b || !b[0] || a.length() != strlen(b)) return false;
  uint8_t d = 0;
  for (size_t i = 0; i < a.length(); i++) d |= (uint8_t)(a[i] ^ b[i]);
  return d == 0;
}''')

# wrap-safe deadline uses in ambNow + dyn helpers stays; replace direct compares
rep('bool ambNow() { return (int32_t)(ambUntil - millis()) > 0; }',
    'bool ambNow() { return deadlineActive(ambUntil, millis()); }')

# listHas in-place (no substring allocs) + stolen exact-only
rex(r'bool listHas\(const String& csv, const String& p\) \{.*?\n\}', '''bool tokenEq(const char* base, int st, int en, const String& p) {
  return (en - st) == (int)p.length() && memcmp(base + st, p.c_str(), en - st) == 0;
}
bool listHas(const String& csv, const String& p) {
  const char* b = csv.c_str(); int len = csv.length(), st = 0;
  while (st <= len) {
    int en = st;
    while (en < len && b[en] != ',') en++;
    if (en > st) {
      if (tokenEq(b, st, en, p)) return true;
      if (en - st == 4 && p.length() > 4 && memcmp(b + st, p.c_str() + p.length() - 4, 4) == 0) return true;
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
}''')
rep('return (listHas(stolenCsv, p) ? 1 : 0)', 'return (listHasExactOnly(stolenCsv, p) ? 1 : 0)')

# appendEscaped into target buffer
rep('String jsonEsc(const String& s) {',
    '''void appendEscaped(String& out, const char* s) {
  if (!s) return;
  for (const char* c = s; *c; c++) {
    char ch = *c;
    if (ch == '"') out += "\\\\\\"";
    else if (ch == '\\\\') out += "\\\\\\\\";
    else if (ch == '\\n') out += "\\\\n";
    else if (ch == '\\r') out += "\\\\r";
    else if (ch == '\\t') out += "\\\\t";
    else if ((unsigned char)ch < 32) { char bf[8]; snprintf(bf, sizeof(bf), "\\\\u%04x", ch); out += bf; }
    else out += ch;
  }
}
void appendEscaped(String& out, const String& s) { appendEscaped(out, s.c_str()); }
String jsonEsc(const String& s) {''')
# normPlate cap length
rep('return o.length() >= 4 ? o : String("");', 'return (o.length() >= 4 && o.length() <= 23) ? o : String("");')

# saveCounters persists IDs too
rep('''void saveCounters() {
  prefs.putUInt("nacc", nAcc); prefs.putUInt("namb", nAmb);
  prefs.putUInt("nstl", nStl); prefs.putUInt("nvio", nVio);
}''',
    '''void saveCounters() {
  prefs.putUInt("nacc", nAcc); prefs.putUInt("namb", nAmb);
  prefs.putUInt("nstl", nStl); prefs.putUInt("nvio", nVio);
  prefs.putUInt("accid", accId); prefs.putUInt("stlid", stlId); prefs.putUInt("vioid", vioId);
}''')

# dynRed urgent fix
rep('''  if (demandFresh(now) && demWait >= 40) r = 5000;''',
    '''  if (demandFresh(now) && demWait >= 40 && r > 5000) r = 5000;''')

# raiseAccident: copy first under lock, reset accLen, publish after
rex(r'void raiseAccident\(const char\* why\) \{.*?\n\}', '''void raiseAccident(const char* why) {
  if (accident) return;
  strlcpy(accWhy, why, sizeof(accWhy));
  if (mux && lastJpg && accJpg) {
    xSemaphoreTake(mux, portMAX_DELAY);
    accLen = 0;
    if (lastLen && lastLen <= JPG_CAP) { memcpy(accJpg, lastJpg, lastLen); accLen = lastLen; }
    xSemaphoreGive(mux);
  }
  accident = true; accId++; nAcc++; accAt = millis(); saveCounters();
  logEvent(String("ACCIDENT: ") + why);
}''')

# storeFrame -> bool, native JPEG, quality retry on oversize, frame timestamp
rex(r'void storeFrame\(camera_fb_t\* fb\) \{.*?\n\}', '''bool storeFrame(camera_fb_t* fb) {
  if (!fb || !fb->buf || fb->len == 0 || !lastJpg) return false;
  if (fb->format == PIXFORMAT_JPEG) {
    if (fb->len > JPG_CAP) return false;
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
}''')

# camTask counts only stored frames; log failures throttled
rex(r'void camTask\(void\*\) \{.*?\n\}', '''void camTask(void*) {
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
}''')

# camera ladder incl native JPEG + QVGA + null sensor check
rex(r'bool initCamera\(\) \{.*?\n\}', '''bool initCamera() {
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
    c.jpeg_quality = 10;   // only used by native PIXFORMAT_JPEG attempts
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
}''')

# auth rework: per-IP limiting, missing header = 401 no count, ctl token separate, secretsOk gate
rex(r'bool authed\(\) \{.*?\n\}', '''IpFail* failSlot(const String& ip) {
  for (int i = 0; i < 8; i++) if (ipFails[i].ip[0] && ip.equals(ipFails[i].ip)) return &ipFails[i];
  IpFail* f = &ipFails[ipFailNext];
  ipFailNext = (ipFailNext + 1) % 8;
  memset(f, 0, sizeof(*f));
  strlcpy(f->ip, ip.c_str(), sizeof(f->ip));
  return f;
}
bool pinOkNoCount() {
  return secretsOk && secretEq(server.header("X-Pin"), CW_ADMIN_PIN);
}
bool authed() {
  if (!secretsOk) { server.send(503, "text/plain", "secrets not configured"); return false; }
  String ip = server.client().remoteIP().toString();
  IpFail* f = failSlot(ip);
  uint32_t now = millis();
  if (deadlineActive(f->lockUntil, now)) { server.send(429, "text/plain", "too many tries"); return false; }
  String hdr = server.header("X-Pin");
  if (!hdr.length()) { server.send(401, "text/plain", "pin required"); return false; }
  if (secretEq(hdr, CW_ADMIN_PIN)) { f->fails = 0; return true; }
  if (++f->fails >= 5) { f->lockUntil = now + 60000; f->fails = 0; server.send(429, "text/plain", "locked, try later"); return false; }
  server.send(403, "text/plain", "bad pin"); return false;
}
bool ctlAuthed() {
  if (secretsOk && secretEq(server.header("X-Token"), CW_CTL_TOKEN)) return true;
  server.send(401, "text/plain", "unauthorized");
  return false;
}''')

# sendJpeg copied guard
rex(r'void sendJpeg\(uint8_t\* src, size_t& lenRef\) \{.*?\n\}', '''void sendJpeg(uint8_t* src, size_t& lenRef) {
  if (!camOk || !mux) { server.send(503, "text/plain", "camera offline"); return; }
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
}''')

# capture/evidence authenticated (no lockout counting)
rep('void hCapture()  { sendJpeg(lastJpg, lastLen); }',
    'void hCapture()  { if (!pinOkNoCount()) { server.send(401, "text/plain", "pin required"); return; } sendJpeg(lastJpg, lastLen); }')
rep('void hEvidence() { sendJpeg(accJpg, accLen); }',
    'void hEvidence() { if (!pinOkNoCount()) { server.send(401, "text/plain", "pin required"); return; } sendJpeg(accJpg, accLen); }')

# buildState: appendEscaped + frame age/stale + seenFlags cache
rep('String seen[6]; int seenN = 0;', 'String seen[6]; uint8_t seenFlags[6] = {0}; int seenN = 0;')
rex(r'String buildState\(\) \{.*?\n\s*return j;\s*\}', '''String buildState() {
  uint32_t now = millis();
  bool stl = deadlineActive(stlUntil, now), ctlOn = ctlSeen && (now - ctlSeen) < 4000;
  uint32_t frameAge = lastFrameAt ? (now - lastFrameAt) / 1000 : 9999;
  String j; j.reserve(4096);
  j += "{\\"up\\":" + String(now / 1000);
  j += ",\\"cam\\":" + String(camOk ? 1 : 0) + ",\\"frameAge\\":" + String(frameAge) + ",\\"stale\\":" + String(camOk && frameAge > 10 ? 1 : 0);
  j += ",\\"acc\\":" + String(accident ? 1 : 0) + ",\\"accId\\":" + String(accId) + ",\\"accWhy\\":\\""; appendEscaped(j, accWhy); j += "\\",\\"accAgo\\":" + String(accident ? (now - accAt) / 1000 : 0);
  j += ",\\"amb\\":" + String(ambNow() ? 1 : 0);
  j += ",\\"stl\\":" + String(stl ? 1 : 0) + ",\\"stlPlate\\":\\""; appendEscaped(j, stlPlate); j += "\\",\\"stlId\\":" + String(stlId);
  j += ",\\"vio\\":" + String(deadlineActive(vioUntil, now) ? 1 : 0) + ",\\"vioPlate\\":\\""; appendEscaped(j, vioPlate); j += "\\",\\"vioMsg\\":\\""; appendEscaped(j, vioMsg); j += "\\",\\"vioId\\":" + String(vioId);
  j += ",\\"nAcc\\":" + String(nAcc) + ",\\"nAmb\\":" + String(nAmb) + ",\\"nStl\\":" + String(nStl) + ",\\"nVio\\":" + String(nVio);
  j += ",\\"mute\\":" + String(mute ? 1 : 0);
  j += ",\\"fps\\":" + String(fps, 1) + ",\\"ip\\":\\""; appendEscaped(j, ipStr()); j += "\\"";
  j += ",\\"ctrl\\":{\\"on\\":" + String(ctlOn ? 1 : 0) + ",\\"l\\":\\""; appendEscaped(j, ctlLight); j += "\\",\\"t\\":" + String(ctlLeft) + "}";
  j += ",\\"set\\":{\\"g\\":" + String(setGreenMs) + ",\\"r\\":" + String(setRedMs) + ",\\"acap\\":" + String(setAmbCapMs) + "}";
  j += ",\\"dem\\":{\\"veh\\":" + String(demVeh) + ",\\"mov\\":" + String(demMov) + ",\\"stop\\":" + String(demStop) + ",\\"wait\\":" + String(demWait) + ",\\"fresh\\":" + String(demandFresh(now) ? 1 : 0) + "}";
  j += ",\\"loc\\":"; if (hasLoc) { j += "{\\"n\\":\\""; appendEscaped(j, locName); j += "\\",\\"lat\\":" + String(locLat, 6) + ",\\"lon\\":" + String(locLon, 6) + "}"; } else j += "null";
  j += ",\\"stolen\\":\\""; appendEscaped(j, stolenCsv); j += "\\",\\"reg\\":\\""; appendEscaped(j, regCsv); j += "\\",\\"puc\\":\\""; appendEscaped(j, pucCsv); j += "\\",\\"seen\\":[";
  bool first = true;
  for (int k = seenN - 1; k >= 0 && k > seenN - 7; k--) {
    if (!first) j += ","; first = false;
    j += "[\\""; appendEscaped(j, seen[k % 6]); j += "\\"," + String(seenFlags[k % 6]) + "]";
  }
  j += "],\\"ev\\":[";
  first = true;
  for (int k = evN - 1; k >= 0 && k > evN - 33; k--) {
    if (!first) j += ","; first = false;
    j += "[\\""; appendEscaped(j, ev[k % 32].t); j += "\\",\\""; appendEscaped(j, ev[k % 32].m); j += "\\"]";
  }
  j += "]}";
  return j;
}''')

# hCtl wrap-safe stl
rep('bool stl = millis() < stlUntil;', 'bool stl = deadlineActive(stlUntil, millis());')

# ambulance episode-anchored handlers
rex(r'void hAmb\(\) \{.*?\n\}', '''void hAmb() {
  if (!authed()) return;
  uint32_t now = millis();
  if (deadlineActive(ambBlockedAt, now) && ambBlocked) { server.send(409, "text/plain", "corridor capped"); return; }
  if (!lastAmbHitAt || now - lastAmbHitAt > 15000) { ambStartAt = now; }
  lastAmbHitAt = now;
  ambUntil = now + AMB_HOLD_MS;
  server.send(200, "text/plain", "ok");
}
void hAmbClear() {
  if (!authed()) return;
  ambBlocked = false; ambUntil = 0; lastAmbHitAt = 0;
  server.send(200, "text/plain", "ok");
}''')

# Sight struct: separate cooldowns + last-count
rep('struct Sight { char p[24]; uint8_t n; uint32_t last, flagged; };',
    'struct Sight { char p[24]; uint8_t n; uint32_t last, flagStl, flagVio, lastCount; };')

# hPlate sighting/confirmation rework
rex(r'void hPlate\(\) \{.*?\n\}', '''void hPlate() {
  if (!authed()) return;
  String n = normPlate(server.arg("n"));
  if (n == "") { server.send(400, "text/plain", "bad plate"); return; }
  bool isNewSeen = (seenN == 0 || seen[(seenN - 1) % 6] != n);
  if (isNewSeen) { seen[seenN % 6] = n; seenFlags[seenN % 6] = 0; seenN++; }
  uint32_t now = millis();

  int k = -1, old = 0;
  for (int i = 0; i < 8; i++) {
    if (sg[i].p[0] && String(sg[i].p) == n && now - sg[i].last < 15000) { k = i; break; }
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
    else if (!deadlineActive(sg[k].flagStl, now) || now - sg[k].flagStl > PLATE_COOLDOWN_MS) {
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
  if (raisedStl || (stolen && deadlineActive(stlUntil, now) && String(stlPlate) == p)) fl |= 1;
  if (!listHas(regCsv, p)) fl |= 2;
  if (!listHas(pucCsv, p)) fl |= 4;
  if (!isNewSeen) seenFlags[(seenN - 1) % 6] = (raisedStl || raisedVio) ? fl : seenFlags[(seenN - 1) % 6];
  server.send(200, "text/plain", (confirmed && raisedStl) ? "STOLEN" : ((confirmed && (raisedVio || (fl & 6))) ? "FLAG" : "ok"));
}''')

# list delete both forms + validate
rex(r'void hListDel\(\) \{.*?\n\}', '''void hListDel() {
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
    bool drop = p.length() && (p == n || p == last4 || (n.length() == 4 && p.length() > 4 && p.endsWith(n)));
    if (p.length() && !drop) { if (out.length()) out += ","; out += p; }
    s0 = e + 1;
  }
  *L = out; prefs.putString(key, *L); logEvent(String("List ") + key + ": removed " + n);
  server.send(200, "text/plain", "ok");
}''')

# location finite check
rep('if (fabsf(la) > 90 || fabsf(lo) > 180 || (la == 0 && lo == 0))',
    'if (!std::isfinite(la) || !std::isfinite(lo) || fabsf(la) > 90 || fabsf(lo) > 180 || (la == 0 && lo == 0))')

# resolve per type
rex(r'void hResolve\(\) \{.*?\n\}', '''void hResolve() {
  if (!authed()) return;
  String t = server.arg("type");
  if (t == "acc" || t == "") {
    if (accident) logEvent("Accident marked resolved");
    accident = false; accCool = millis() + ACC_COOLDOWN_MS;
  }
  if (t == "stl" || t == "") stlUntil = 0;
  if (t == "vio" || t == "") vioUntil = 0;
  server.send(200, "text/plain", "ok");
}''')

# hSim ambulance through blocked gate; accident cooldown wrap-safe
rep('''  else if (t == "ambulance") ambUntil = millis() + 15000;''',
    '''  else if (t == "ambulance" && !(ambBlocked && deadlineActive(ambBlockedAt, millis()))) { ambStartAt = millis(); lastAmbHitAt = millis(); ambUntil = millis() + 15000; }''')
rep('if (!accident && millis() > accCool) raiseAccident(why.c_str());',
    'if (!accident && !deadlineActive(accCool, millis())) raiseAccident(why.c_str());')

# settings partial updates (hasArg keeps current)
rex(r'void hSettings\(\) \{.*?\n\}', '''void hSettings() {
  if (!authed()) return;
  if (server.hasArg("g"))  { long v = server.arg("g").toInt();  if (v < 3000 || v > 120000) { server.send(400, "text/plain", "green out of range"); return; } setGreenMs = (uint32_t)v; }
  if (server.hasArg("r"))  { long v = server.arg("r").toInt();  if (v < 3000 || v > 120000) { server.send(400, "text/plain", "red out of range"); return; } setRedMs = (uint32_t)v; }
  if (server.hasArg("acap")) { long v = server.arg("acap").toInt(); if (v < 10000 || v > 120000) { server.send(400, "text/plain", "cap out of range"); return; } setAmbCapMs = (uint32_t)v; }
  prefs.putUInt("gms", setGreenMs); prefs.putUInt("rms", setRedMs); prefs.putUInt("acap", setAmbCapMs);
  logEvent("Settings saved: green " + String(setGreenMs/1000) + "s red " + String(setRedMs/1000) + "s");
  server.send(200, "text/plain", "ok");
}''')

# setup: secrets validation, AP result, load IDs, loc finite guard, task/mutex checks
rep('  mux = xSemaphoreCreateMutex();',
    '''  mux = xSemaphoreCreateMutex();
  if (!mux) Serial.println("FATAL: mutex creation failed — camera routes disabled");
  {
    auto badSecret = [](const char* v, const char* ph1, const char* ph2) {
      return !v || !v[0] || (ph1 && strcmp(v, ph1) == 0) || (ph2 && strcmp(v, ph2) == 0);
    };
    if (badSecret(CW_ADMIN_PIN, "CHANGE_ME_LONG_PIN", nullptr)) { secretsOk = false; Serial.println("ERROR: CW_ADMIN_PIN empty/placeholder — auth REFUSES all requests until fixed in config.h"); }
    if (badSecret(CW_CTL_TOKEN, "CHANGE_ME_SHARED_TOKEN", "change-me-controller-token")) { secretsOk = false; Serial.println("ERROR: CW_CTL_TOKEN empty/placeholder — auth REFUSES all requests until fixed in config.h"); }
    if (strlen(CW_ADMIN_PIN) < 6) Serial.println("WARNING: admin PIN shorter than 6 chars — brute-forceable, lengthen it in config.h");
    if (strlen(CW_CTL_TOKEN) < 16) Serial.println("WARNING: controller token shorter than 16 chars — lengthen it in config.h");
  }''')
rep('  nStl = prefs.getUInt("nstl", 0); nVio = prefs.getUInt("nvio", 0);',
    '''  nStl = prefs.getUInt("nstl", 0); nVio = prefs.getUInt("nvio", 0);
  accId = prefs.getUInt("accid", 0); stlId = prefs.getUInt("stlid", 0); vioId = prefs.getUInt("vioid", 0);
  if (hasLoc && (!std::isfinite(locLat) || !std::isfinite(locLon))) { hasLoc = false; Serial.println("WARNING: stored location non-finite — cleared"); }''')
rep('  WiFi.softAP(AP_SSID, AP_PASS);                 ',
    '  if (!WiFi.softAP(AP_SSID, AP_PASS)) Serial.println("ERROR: softAP failed — check CW_AP_PASS length (8-63 chars)");')
rep('Serial.println("or http://crosswatch.local");',
    'Serial.print("or http://"); Serial.print(CW_HOSTNAME); Serial.println(".local");')
rep('if (camOk && lastJpg) xTaskCreatePinnedToCore(camTask, "cam", 8192, NULL, 1, NULL, 0);',
    '''if (camOk && lastJpg && mux) {
    if (xTaskCreatePinnedToCore(camTask, "cam", 8192, NULL, 1, NULL, 0) != pdPASS) {
      Serial.println("ERROR: camera task creation failed — camera offline"); camOk = false;
    }
  }''')

# loop: episode cap + blocked expiry + late STA services
rex(r'void loop\(\) \{.*?\n\}', '''void loop() {
  server.handleClient();
  uint32_t now = millis();
  static bool ambPrev = false;
  static bool staWasDown = false;
  bool a = ambNow();
  bool newEpisode = a && !ambPrev && ambStartAt && now - lastAmbHitAt > 15000;
  if (a && !ambPrev) { logEvent("Ambulance detected: green corridor"); if (newEpisode || !nAmb) { nAmb++; saveCounters(); } }
  if (a && !ambBlocked && ambStartAt && now - ambStartAt > setAmbCapMs) {
    ambUntil = 0; ambBlocked = true; ambBlockedAt = now + 120000UL;
    logEvent("Ambulance corridor capped — back to normal");
  }
  if (ambBlocked && !deadlineActive(ambBlockedAt, now)) { ambBlocked = false; lastAmbHitAt = 0; }
  if (!a && ambPrev) logEvent("Ambulance passed: back to normal");
  ambPrev = a;
  static uint32_t lastWifiTry = 0;
  if (STA_SSID[0] && WiFi.status() != WL_CONNECTED) {
    staWasDown = true;
    if (now - lastWifiTry > 30000) { lastWifiTry = now; WiFi.reconnect(); }
  } else if (STA_SSID[0] && staWasDown && !servicesStarted) {
    staWasDown = false; servicesStarted = true;
    configTime(CW_NTP_TZ_SEC, 0, "pool.ntp.org", "time.google.com");
    if (MDNS.begin(CW_HOSTNAME)) { MDNS.addService("http", "tcp", 80); Serial.println("Late STA: NTP + mDNS started"); }
  }
  delay(2);
}''')

open(P, 'w', encoding='utf-8').write(s)
print('esp32 round2 patched OK, lines:', s.count(chr(10)))
