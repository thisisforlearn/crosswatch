"""Generate preview_grid.html from firmware/esp32_cam/page.h.

The preview is the REAL dashboard markup/CSS/script, with only the network
layer simulated: /api/state returns demo data, /capture and /evidence.jpg
return an animated junction scene. Committed on the sq branch only.
"""
import re, pathlib

root = pathlib.Path(__file__).resolve().parent.parent
page_h = (root / 'firmware' / 'esp32_cam' / 'page.h').read_text(encoding='utf-8')
m = re.search(r'R"rawliteral\((.*)\)rawliteral"', page_h, re.S)
assert m, 'raw literal not found'
html = m.group(1)

HEAD_STUB = r'''<script>
(function(){
  var realFetch = window.fetch ? window.fetch.bind(window) : null;
  window.fetch = function(url, opts){
    var u = String(url), h = window.__demo;
    if (h && h.respond && h.handles.some(function(p){ return u.indexOf(p) === 0; }))
      return h.respond(u, opts);
    return realFetch ? realFetch(url, opts) : Promise.reject(new Error('no fetch'));
  };
})();
</script>
'''

DEMO = r'''<script>
(function(){
  // Preview demo: silence alarms, never prompt for a PIN, never mutate anything.
  snd = false;
  pin = 'preview';
  admin = async function(){ return 'ok'; };

  const sc = document.createElement('canvas');
  sc.width = 640; sc.height = 480;
  const g = sc.getContext('2d');
  const GROUND = '#1b1e23', ROAD = '#2a2d33', MARK = '#e8e6df';

  const PHASE_MS = 12000, t0 = performance.now();
  function engine(at){
    const el = (at === undefined ? performance.now() : at) - t0;
    const inPhase = el % (PHASE_MS * 2);
    const green = inPhase >= PHASE_MS;
    const left = Math.ceil((green ? PHASE_MS * 2 - inPhase : PHASE_MS - inPhase) / 1000);
    return { green, left: Math.max(0, left) };
  }

  const cars = [
    { axis: 'h', dir:  1, lane: 196, pos: -80, v: 90, vmax: 175, color: '#eceae3' },
    { axis: 'h', dir: -1, lane: 288, pos: 720, v: 100, vmax: 165, color: '#3a6ea5' },
    { axis: 'v', dir:  1, lane: 276, pos: -70, v: 85, vmax: 155, color: '#9aa3ad' },
    { axis: 'v', dir: -1, lane: 366, pos: 550, v: 95, vmax: 165, color: '#c9cdd2' }
  ];

  function rr(c, x, y, w, h, r){
    c.beginPath();
    c.moveTo(x + r, y);
    c.arcTo(x + w, y, x + w, y + h, r);
    c.arcTo(x + w, y + h, x, y + h, r);
    c.arcTo(x, y + h, x, y, r);
    c.arcTo(x, y, x + w, y, r);
    c.closePath();
  }

  function drawRoad(ctx){
    const g = ctx;
    g.fillStyle = GROUND; g.fillRect(0, 0, 640, 480);
    g.fillStyle = '#20242a';
    [[0,0,240,160],[400,0,240,160],[0,320,240,160],[400,320,240,160]].forEach(function(b){ g.fillRect(b[0], b[1], b[2], b[3]); });
    g.fillStyle = ROAD; g.fillRect(0, 160, 640, 160); g.fillRect(240, 0, 160, 480);
    // kerb edges
    g.strokeStyle = 'rgba(255,255,255,.14)'; g.lineWidth = 2;
    g.beginPath();
    g.moveTo(0,162); g.lineTo(238,162); g.moveTo(402,162); g.lineTo(640,162);
    g.moveTo(0,318); g.lineTo(238,318); g.moveTo(402,318); g.lineTo(640,318);
    g.moveTo(242,0); g.lineTo(242,158); g.moveTo(242,322); g.lineTo(242,480);
    g.moveTo(398,0); g.lineTo(398,158); g.moveTo(398,322); g.lineTo(398,480);
    g.stroke();
    // centre dashes
    g.strokeStyle = MARK; g.lineWidth = 3; g.setLineDash([22, 18]);
    g.beginPath();
    g.moveTo(0,240); g.lineTo(228,240); g.moveTo(412,240); g.lineTo(640,240);
    g.moveTo(320,0); g.lineTo(320,148); g.moveTo(320,332); g.lineTo(320,480);
    g.stroke(); g.setLineDash([]);
    // stop lines
    g.fillStyle = MARK;
    g.fillRect(222,170,6,62); g.fillRect(412,248,6,62);
    g.fillRect(250,142,60,6); g.fillRect(330,332,60,6);
    // zebra crossings
    for (let i = 0; i < 6; i++){
      g.fillRect(246 + i * 18, 148, 10, 8); g.fillRect(246 + i * 18, 324, 10, 8);
      g.fillRect(228, 168 + i * 18, 8, 10); g.fillRect(404, 168 + i * 18, 8, 10);
    }
  }

  function drawCar(ctx, c){
    const g = ctx;
    g.save();
    g.translate(c.axis === 'h' ? c.pos : c.lane, c.axis === 'h' ? c.lane : c.pos);
    if (c.axis === 'v') g.rotate(c.dir > 0 ? Math.PI / 2 : -Math.PI / 2);
    else if (c.dir < 0) g.rotate(Math.PI);
    g.scale(1.22, 1.22);
    // drop shadow
    g.fillStyle = 'rgba(0,0,0,.35)';
    rr(g, -29, -9, 61, 26, 7); g.fill();
    // wheels
    g.fillStyle = '#0d0f11';
    rr(g, -22, -16, 12, 8, 2); g.fill();
    rr(g,  10, -16, 12, 8, 2); g.fill();
    rr(g, -22,   8, 12, 8, 2); g.fill();
    rr(g,  10,   8, 12, 8, 2); g.fill();
    // body
    g.fillStyle = c.color;
    rr(g, -32, -13, 64, 26, 8); g.fill();
    g.strokeStyle = 'rgba(0,0,0,.38)'; g.lineWidth = 1.5; g.stroke();
    // roof glass
    g.fillStyle = 'rgba(16,22,30,.88)';
    rr(g, -9, -10, 23, 20, 5); g.fill();
    g.fillStyle = 'rgba(255,255,255,.16)';
    rr(g, -5, -8, 14, 7, 3); g.fill();
    // windshield
    g.fillStyle = 'rgba(150,190,220,.30)';
    rr(g, 15, -9, 8, 18, 3); g.fill();
    // lights
    g.fillStyle = '#ffe9b0'; g.fillRect(29, -10, 3, 6); g.fillRect(29, 4, 3, 6);
    g.fillStyle = '#ff4d3d'; g.fillRect(-32, -10, 3, 6); g.fillRect(-32, 4, 3, 6);
    g.restore();
  }

  let lastT = performance.now();
  const zone = { x0: 180, x1: 460, y0: 100, y1: 380 };
  function inZone(c){
    const x = c.axis === 'h' ? c.pos : c.lane;
    const y = c.axis === 'h' ? c.lane : c.pos;
    return x > zone.x0 && x < zone.x1 && y > zone.y0 && y < zone.y1;
  }
  function step(dtOverride, atOverride){
    const now = atOverride === undefined ? performance.now() : atOverride;
    let dt = dtOverride === undefined ? (now - lastT) / 1000 : dtOverride / 1000;
    lastT = now;
    dt = Math.min(0.4, Math.max(0.01, dt));
    const e = engine(atOverride);
    // Intersection mutex: one car (any axis) crosses at a time, so cars can never pass through each other.
    let reserved = cars.some(inZone);
    for (const c of cars){
      const stop = c.axis === 'h' ? (c.dir > 0 ? 200 : 440) : (c.dir > 0 ? 120 : 360);
      const dist = (stop - c.pos) * c.dir;
      const approaching = dist > 0 && dist < 130;
      const mustStop = approaching && (!e.green || reserved);
      const target = mustStop ? Math.min(c.vmax, Math.max(0, dist * 2.2)) : c.vmax;
      c.v += (target - c.v) * Math.min(1, dt * 4);
      if (target === 0 && c.v < 2) c.v = 0;
      c.pos += c.v * dt * c.dir;
      if (mustStop){
        const after = (stop - c.pos) * c.dir;
        if (after < 3){ c.pos = stop - 3 * c.dir; c.v = 0; }
      } else if (dist <= 0 && dist > -70){
        reserved = true;   // committed to crossing: hold the intersection
      }
      if (c.axis === 'h'){
        if (c.dir > 0 && c.pos > 730) c.pos = -90;
        if (c.dir < 0 && c.pos < -90) c.pos = 730;
      } else {
        if (c.dir > 0 && c.pos > 570) c.pos = -80;
        if (c.dir < 0 && c.pos < -80) c.pos = 570;
      }
    }
  }

  function carBox(c){
    const halfL = 40, halfW = 18;
    const x = c.axis === 'h' ? c.pos : c.lane;
    const y = c.axis === 'h' ? c.lane : c.pos;
    return c.axis === 'h'
      ? { x0: x - halfL, x1: x + halfL, y0: y - halfW, y1: y + halfW }
      : { x0: x - halfW, x1: x + halfW, y0: y - halfL, y1: y + halfL };
  }
  // Preview self-check: simulate with a virtual clock and return the worst
  // pairwise overlap ratio (0 = cars never touch). Run in the console:
  //   __overlapCheck(4000)
  window.__overlapCheck = function(n){
    const savedT = lastT, savedPos = cars.map(function(c){ return c.pos; }), savedV = cars.map(function(c){ return c.v; });
    let worst = 0, virtual = performance.now();
    for (let i = 0; i < (n || 4000); i++){
      virtual += 33;
      step(33, virtual);
      for (let a = 0; a < cars.length; a++) for (let b = a + 1; b < cars.length; b++){
        const A = carBox(cars[a]), B = carBox(cars[b]);
        const w = Math.min(A.x1, B.x1) - Math.max(A.x0, B.x0);
        const h = Math.min(A.y1, B.y1) - Math.max(A.y0, B.y0);
        if (w > 0 && h > 0) worst = Math.max(worst, (w * h) / Math.min((A.x1 - A.x0) * (A.y1 - A.y0), (B.x1 - B.x0) * (B.y1 - B.y0)));
      }
    }
    cars.forEach(function(c, k){ c.pos = savedPos[k]; c.v = savedV[k]; });
    lastT = savedT;
    return worst;
  };
  console.info('[preview] worst car overlap over 4000 simulated steps:', window.__overlapCheck(4000));

  let vgCtx = null, vgCache = null;
  const roadLayer = document.createElement('canvas');
  roadLayer.width = 640; roadLayer.height = 480;
  drawRoad(roadLayer.getContext('2d'));
  function renderScene(ctx){
    const g = ctx;
    step();
    g.drawImage(roadLayer, 0, 0);   // static road painted once, blitted per frame
    cars.forEach(function(c){ drawCar(ctx, c); });
    const e = engine();
    // roadside signal, matching the dashboard state
    g.fillStyle = '#0d0f11'; rr(g, 20, 402, 22, 60, 6); g.fill();
    g.fillStyle = e.green ? 'rgba(255,80,70,.22)' : '#ff5046';
    g.beginPath(); g.arc(31, 418, 7, 0, 7); g.fill();
    g.fillStyle = e.green ? '#2fe07f' : 'rgba(47,224,127,.22)';
    g.beginPath(); g.arc(31, 448, 7, 0, 7); g.fill();
    // camera chrome
    g.fillStyle = 'rgba(255,255,255,.78)';
    g.font = 'bold 13px Consolas,monospace';
    g.fillText('CAM 01  ' + new Date().toLocaleTimeString('en-GB'), 16, 30);
    // vignette (gradient cached per context: it never changes)
    if (vgCtx !== ctx){
      vgCtx = ctx;
      vgCache = ctx.createRadialGradient(320, 240, 190, 320, 240, 430);
      vgCache.addColorStop(0, 'rgba(0,0,0,0)'); vgCache.addColorStop(1, 'rgba(0,0,0,.38)');
    }
    g.fillStyle = vgCache; g.fillRect(0, 0, 640, 480);
  }

  function jpgResponse(){
    return new Promise(function(res){
      renderScene(g);
      sc.toBlob(function(b){
        res(new Response(b, { status: 200, headers: { 'Content-Type': 'image/jpeg' } }));
      }, 'image/jpeg', 0.85);
    });
  }

  function stateJson(){
    const e = engine();
    return JSON.stringify({
      up: Math.floor(performance.now() / 1000), cam: 1, frameAge: 0, stale: 0,
      acc: 0, accId: 0, accWhy: '', accAgo: 0, amb: 0,
      stl: 0, stlPlate: '----', stlId: 0,
      vio: 0, vioPlate: '----', vioMsg: '', vioId: 0,
      nAcc: 2, nAmb: 5, nStl: 1, nVio: 3, mute: 0,
      fps: 9.8, ip: '192.168.4.1',
      ctrl: { on: 1, l: e.green ? 'G' : 'R', t: e.left },
      set: { g: 15000, r: 15000, acap: 45000 },
      dem: { veh: 4, mov: 2, stop: 2, wait: 8, fresh: 1 },
      loc: { n: 'MG Road junction', lat: 26.9124, lon: 75.7873 },
      stolen: 'DL8CAF5678', reg: 'RJ14AB1234', puc: 'RJ14AB1234',
      seen: [['RJ14AB1234', 0], ['DL8CAF5678', 1], ['KA05MN4321', 2]],
      ev: [
        ['23:12:40', 'Ambulance detected: green corridor'],
        ['23:11:02', 'STOLEN VEHICLE spotted: DL8CAF5678'],
        ['23:09:15', 'Settings saved: green 15s red 15s'],
        ['23:08:00', 'System online']
      ]
    });
  }

  const text = function(body){ return Promise.resolve(new Response(body, { status: 200 })); };

  window.__demo = {
    handles: ['/api/state', '/api/s', '/capture', '/evidence.jpg', '/api/'],
    respond: function(u){
      if (u.indexOf('/api/state') === 0) return text(stateJson());
      if (u.indexOf('/api/s') === 0)     return text('0,0,0,----,192.168.4.1,0,15000,15000,1,1');
      if (u.indexOf('/capture') === 0)   return jpgResponse();
      if (u.indexOf('/evidence.jpg') === 0) return jpgResponse();
      if (u.indexOf('/api/') === 0)      return text('ok');
      return text('?');
    }
  };

  // Direct 60 fps renderer: stop the JPEG fetch/encode loop (the next
  // setTimeout frame() resolves to this no-op) and paint the scene straight
  // onto the visible canvas with requestAnimationFrame. No blob encode, no
  // bitmap decode, no AI/OCR work on new frames, so this is lighter than the
  // old path while being smoother.
  frame = function(){};
  const live = document.getElementById('cv');
  const lg = live.getContext('2d');
  // Measure after a 180-frame warm-up so startup work does not skew the
  // number, and report the renderer's own cost per frame next to the fps.
  let frames = 0, fpsT0 = 0, framesInWindow = 0, renderMs = 0, fpsLogged = false;
  function paint(){
    const t0 = performance.now();
    renderScene(lg);
    renderMs += performance.now() - t0;
    frames++;
    const now = performance.now();
    if (!fpsLogged){
      if (frames === 180){ fpsT0 = now; framesInWindow = 0; renderMs = 0; }
      else if (frames > 180){
        framesInWindow++;
        if (now - fpsT0 >= 1000){
          fpsLogged = true;
          console.info('[preview] live render fps (after warm-up):', Math.round(framesInWindow * 1000 / (now - fpsT0)),
            '· render cost per frame:', (renderMs / framesInWindow).toFixed(2), 'ms');
        }
      }
    }
    requestAnimationFrame(paint);
  }
  requestAnimationFrame(paint);
})();
</script>
'''

assert '</style></head>' in html
html = html.replace('</style></head>', '</style>\n' + HEAD_STUB + '</head>', 1)
assert '</script></body>' in html
html = html.replace('</script></body>', '</script>\n' + DEMO + '</body>', 1)

out = root / 'preview_grid.html'
out.write_text(html, encoding='utf-8')
print('wrote', out, len(html), 'chars')
