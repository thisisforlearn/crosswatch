import re, sys, pathlib
src = pathlib.Path(r'firmware\esp32_cam\page.h')
out = pathlib.Path(r'tools\_page_preview.html')
s = src.read_text(encoding='utf-8')
m = re.search(r'R"rawliteral\((.*)\)rawliteral"', s, re.S)
assert m, 'raw literal not found'
out.write_text(m.group(1), encoding='utf-8')
print('extracted', len(m.group(1)), 'chars ->', out)
