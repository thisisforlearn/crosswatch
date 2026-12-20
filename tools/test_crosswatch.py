#!/usr/bin/env python3
"""CrossWatch smoke tests: dashboard JS syntax + cross-file invariants.

Run: python tools/test_crosswatch.py
Needs: node on PATH (for `node --check`). No downloads, no hardware.
"""
import re, subprocess, sys, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def read(p):
    with open(os.path.join(ROOT, p), encoding='utf-8') as f:
        return f.read()

failures = []
def check(name, cond):
    print(('PASS ' if cond else 'FAIL ') + name)
    if not cond:
        failures.append(name)

page  = read(r'firmware/esp32_cam/page.h')
esp32 = read(r'firmware/esp32_cam/esp32_cam.ino')
ctl   = read(r'firmware/controller/controller.ino')

# 1. Dashboard JS parses (this is the check that would have caught the truncated map line).
m = re.search(r'<script>(.*?)</script>', page, re.S)
check('dashboard script found', bool(m))
tmp = os.path.join(ROOT, 'tools', '_check.js')
with open(tmp, 'w', encoding='utf-8') as f:
    f.write(m.group(1))
r = subprocess.run(['node', '--check', tmp], capture_output=True, text=True)
os.remove(tmp)
check('dashboard JS syntax (node --check)', r.returncode == 0)
if r.returncode: print(r.stderr)

# 2. Map line is a complete OSM embed URL, not truncated.
check('locMap src is a complete OSM URL', "openstreetmap.org/export/embed.html?bbox=" in page and "locMap').src='https://www.openstreetmap" in page)

# 3. No yellow anywhere functional.
check('no yellow phase in controller', 'PH_YEL' not in ctl and 'PIN_YEL' not in ctl)
check('no yellow lamp in dashboard', 'id="lY"' not in page and "getElementById('lY')" not in page and "$('lY')" not in page)

# 4. Plate confirmation needs >1 read; flagged only when raised.
check('CONFIRM_READS is 2', re.search(r'#define CONFIRM_READS\s+2', esp32) is not None)
check('flagged stamped only when raised', 'sg[k].flagStl = now' in esp32 and 'sg[k].flagVio = now' in esp32 and '.flagged' not in esp32)

# 5. JPEG buffer cap present before copy.
check('sendJpeg rejects oversize frames', 'len > JPG_CAP' in esp32)

# 6. Pin no longer travels in URLs; headers used on both boards.
check('no ?pin= / &pin= in dashboard', '?pin=' not in page and '&pin=' not in page)
check('dashboard sends X-Pin header', "'X-Pin':pin" in page or '"X-Pin"' in page)
check('ESP32 checks X-Pin header', 'server.header("X-Pin")' in esp32)
check('ESP32 checks X-Token header', 'server.header("X-Token")' in esp32)
check('controller sends X-Token header', 'X-Token:' in ctl or 'addHeader("X-Token"' in ctl)

# 7. Secrets are not in committed sources (config.h is git-ignored; examples are templates).
for p in (r'firmware/esp32_cam/esp32_cam.ino', r'firmware/controller/controller.ino', r'firmware/esp32_cam/page.h'):
    s = read(p)
    check(f'no hardcoded PIN/password in {os.path.basename(p)}', '"1981"' not in s and '"12345678"' not in s)

# 8. Accident latch + priority + drift-free phase advance in controller.
check('accident latch needs 3 clear polls', 'accClearPolls < 3' in ctl)
mode_block = ctl[ctl.index('Mode want;'):] if 'Mode want;' in ctl else ''
check('accident beats ambulance', 'else if (camLive && rAcc)' in mode_block and 'else if (camLive && rAmb)' in mode_block and mode_block.index('else if (camLive && rAcc)') < mode_block.index('else if (camLive && rAmb)'))
check('phase advance accumulates (no drift)', 'phStart += phaseLen(ph)' in ctl)
check('relay writes deduped', 's == lastLight' in ctl)

# 9. ESP32 resilience: no restart boot-loop on camera failure, JSON escaping used.
check('no ESP.restart on camera failure path', 'Camera init failed' in esp32 and 'ESP.restart' not in esp32)
check('JSON escaping used in buildState', esp32.count('appendEscaped(j,') >= 5)

# 10. Settings + demand dynamic timing endpoints exist.
check('/api/settings route', '"/api/settings"' in esp32)
check('/api/demand route', '"/api/demand"' in esp32)
check('dashboard posts demand', '/api/demand?' in page.replace(' ', ''))

# 11. The secrets in the local (git-ignored) config.h must never appear in any committed file.
secret_files = [r'firmware/esp32_cam/config.h', r'firmware/controller/config.h']
secrets = []
for sf in secret_files:
    fp = os.path.join(ROOT, sf)
    if os.path.exists(fp):
        for line in open(fp, encoding='utf-8'):
            m = re.match(r'\s*#define\s+(CW_ADMIN_PIN|CW_CTL_TOKEN|CW_AP_PASS)\s+"([^"]+)"', line)
            if m:
                secrets.append((m.group(1), m.group(2)))
scan_files = []
for dirpath, dirnames, filenames in os.walk(ROOT):
    dirnames[:] = [d for d in dirnames if d not in ('.git', '.audit', '__pycache__', 'node_modules')]
    for fn in filenames:
        if fn == 'config.h' or fn.endswith(('.png', '.jpg', '.jpeg', '.gif', '.webp', '.exe')):
            continue
        scan_files.append(os.path.join(dirpath, fn))
for key, val in secrets:
    leaked = []
    for f in scan_files:
        try:
            if val in open(f, encoding='utf-8', errors='ignore').read():
                leaked.append(os.path.relpath(f, ROOT))
        except OSError:
            pass
    check(f'{key} value never committed', not leaked)
    if leaked:
        print('   leaked in:', leaked)

print()
if failures:
    print(f'{len(failures)} FAILURE(S):'); [print(' -', f) for f in failures]; sys.exit(1)
print('ALL CHECKS PASSED')
