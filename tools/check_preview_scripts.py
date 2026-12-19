import re, pathlib, subprocess, sys
html = pathlib.Path('preview_grid.html').read_text(encoding='utf-8')
scripts = re.findall(r'<script>(.*?)</script>', html, re.S)
ok = True
for i, sc in enumerate(scripts):
    p = pathlib.Path(f'tools/_pv_script_{i}.js')
    p.write_text(sc, encoding='utf-8')
    r = subprocess.run(['node', '--check', str(p)], capture_output=True, text=True)
    print(f'script {i}: {"OK" if r.returncode == 0 else "SYNTAX ERROR"} ({len(sc)} chars)')
    if r.returncode:
        ok = False
        print(r.stderr[:2000])
    p.unlink()
sys.exit(0 if ok else 1)
