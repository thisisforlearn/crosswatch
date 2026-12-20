"""Generate preview_grid.html from firmware/esp32_cam/page.h.

The preview is the REAL dashboard markup/CSS/script, with only the network
layer simulated: /api/state returns demo data, /capture and /evidence.jpg
return an animated junction scene. Committed on the sq/sqg branches only.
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
  window.__realFetch = realFetch;
  var apiPrefixes = ['/api/', '/capture', '/evidence.jpg'];
  window.fetch = function(url, opts){
    var u = String(url);
    if (!apiPrefixes.some(function(p){ return u.indexOf(p) === 0; }))
      return realFetch ? realFetch(url, opts) : Promise.reject(new Error('no fetch'));
    return new Promise(function(resolve, reject){
      (function wait(){
        var h = window.__demo;
        if (h && h.respond) { try { resolve(h.respond(u, opts)); } catch (e) { reject(e); } return; }
        setTimeout(wait, 30);
      })();
    });
  };
})();
</script>
'''

PVIEW_CSS = r'''<style>
/* Preview-only chrome (not part of the shipped dashboard). */
.pv-strip{display:flex;gap:8px;align-items:center;flex-wrap:wrap;padding:8px 20px;background:var(--paper-2);border-bottom:1px solid var(--rule-soft);font-size:13px}
.pv-strip b{font-weight:800}
.pv-strip .pv-grp{display:flex;gap:4px;align-items:center;margin-left:8px}
.pv-strip .hint{color:var(--muted);font-size:12px;margin-right:4px}
.pv-strip button{font:inherit;font-size:12px;font-weight:700;padding:4px 10px;border:1px solid var(--ink);background:var(--paper-2);color:var(--ink);border-radius:0;cursor:pointer}
.pv-strip button[aria-pressed=true]{background:var(--ink);color:var(--paper-2)}
.pv-strip button:focus-visible{outline:3px solid var(--red);outline-offset:2px}
</style>
'''

STRIP = r'''<div class="pv-strip" role="toolbar" aria-label="Preview controls">
  <b>Preview</b>
  <span class="pv-grp"><span class="hint">Camera</span>
    <button type="button" data-cam="sim" aria-pressed="true">Simulated</button>
    <button type="button" data-cam="real" aria-pressed="false">Real</button></span>
  <span class="pv-grp"><span class="hint">Alerts</span>
    <button type="button" data-acc="0" aria-pressed="true">Normal</button>
    <button type="button" data-acc="1" aria-pressed="false">Accident</button>
    <button type="button" data-amb="1" aria-pressed="false">Ambulance</button>
    <button type="button" data-acc="1" data-amb="1" aria-pressed="false">Acc + Amb</button>
    <button type="button" data-stl="1" aria-pressed="false">Stolen</button>
    <button type="button" data-link="0" aria-pressed="false">Link lost</button></span>
</div>
'''

DEMO = r'''<script>
(function(){
  // Preview demo: silence alarms, never prompt for a PIN, never mutate anything.
  snd = false;
  pin = 'preview';
  admin = async function(path){
    const p = String(path);
    const qi = p.indexOf('?');
    const q = new URLSearchParams(qi >= 0 ? p.slice(qi + 1) : '');
    if (p.indexOf('/api/sim?type=accident') === 0) { demo.acc = true; demo.accId++; }
    else if (p.indexOf('/api/sim?type=ambulance') === 0) demo.amb = true;
    else if (p.indexOf('/api/ambclear') === 0) demo.amb = false;
    else if (p.indexOf('/api/amb') === 0) demo.amb = true;
    else if (p.indexOf('/api/resolve?type=acc') === 0 || p === '/api/resolve') demo.acc = false;
    else if (p.indexOf('/api/resolve?type=stl') === 0) demo.stl = false;
    else if (p.indexOf('/api/resolve?type=vio') === 0) { }
    else if (p.indexOf('/api/mute') === 0) demo.mute = !demo.mute;
    else if (p.indexOf('/api/settings') === 0) {
      if (q.get('g')) demo.set.g = +q.get('g');
      if (q.get('r')) demo.set.r = +q.get('r');
      if (q.get('acap')) demo.set.acap = +q.get('acap');
    }
    else if (p.indexOf('/api/list/add') === 0) {
      const t = q.get('t'), v = q.get('n');
      if (t && v && demo.lists[t] !== undefined) {
        const arr = demo.lists[t] ? demo.lists[t].split(',') : [];
        if (arr.indexOf(v) < 0) arr.push(v);
        demo.lists[t] = arr.join(',');
      }
    }
    else if (p.indexOf('/api/list/del') === 0) {
      const t = q.get('t'), v = q.get('n');
      if (t && demo.lists[t] !== undefined)
        demo.lists[t] = demo.lists[t].split(',').filter(function(x){ return x && x !== v; }).join(',');
    }
    else if (p.indexOf('/api/loc') === 0) {
      if (q.get('clear') === '1') demo.loc = null;
      else if (q.get('lat') !== null) demo.loc = { n: q.get('name') || '', lat: +q.get('lat'), lon: +q.get('lon') };
    }
    syncStrip();
    return 'ok';
  };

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

  const demo = { acc: false, amb: false, stl: false, link: true, mute: false, accId: 0,
    lists: { stolen: 'DL8CAF5678', reg: 'RJ14AB1234', puc: 'RJ14AB1234' },
    set: { g: 15000, r: 15000, acap: 45000 },
    loc: { n: 'MG Road junction', lat: 26.9124, lon: 75.7873 } };
  // Fairness: after an axis crosses, the other axis gets priority, so no
  // direction can starve (the vertical cars never moved without this).
  let ticketCounter = 0;

  const cars = [
    { axis: 'h', dir:  1, lane: 196, pos: -80, v: 90, vmax: 175, color: '#eceae3' },
    { axis: 'h', dir: -1, lane: 288, pos: 720, v: 100, vmax: 165, color: '#3a6ea5' },
    { axis: 'v', dir:  1, lane: 276, pos: -70, v: 85, vmax: 155, color: '#9aa3ad' },
    { axis: 'v', dir: -1, lane: 366, pos: 550, v: 95, vmax: 165, color: '#c9cdd2' },
    { axis: 'h', dir: 1, lane: 240, pos: -120, v: 120, vmax: 205, color: '#f4f2ec', amb: true }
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
    g.strokeStyle = 'rgba(255,255,255,.14)'; g.lineWidth = 2;
    g.beginPath();
    g.moveTo(0,162); g.lineTo(238,162); g.moveTo(402,162); g.lineTo(640,162);
    g.moveTo(0,318); g.lineTo(238,318); g.moveTo(402,318); g.lineTo(640,318);
    g.moveTo(242,0); g.lineTo(242,158); g.moveTo(242,322); g.lineTo(242,480);
    g.moveTo(398,0); g.lineTo(398,158); g.moveTo(398,322); g.lineTo(398,480);
    g.stroke();
    g.strokeStyle = MARK; g.lineWidth = 3; g.setLineDash([22, 18]);
    g.beginPath();
    g.moveTo(0,240); g.lineTo(228,240); g.moveTo(412,240); g.lineTo(640,240);
    g.moveTo(320,0); g.lineTo(320,148); g.moveTo(320,332); g.lineTo(320,480);
    g.stroke(); g.setLineDash([]);
    g.fillStyle = MARK;
    g.fillRect(222,170,6,62); g.fillRect(412,248,6,62);
    g.fillRect(250,142,60,6); g.fillRect(330,332,60,6);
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
    g.fillStyle = 'rgba(0,0,0,.35)';
    rr(g, -29, -9, 61, 26, 7); g.fill();
    g.fillStyle = '#0d0f11';
    rr(g, -22, -16, 12, 8, 2); g.fill();
    rr(g,  10, -16, 12, 8, 2); g.fill();
    rr(g, -22,   8, 12, 8, 2); g.fill();
    rr(g,  10,   8, 12, 8, 2); g.fill();
    g.fillStyle = c.color;
    rr(g, -32, -13, 64, 26, 8); g.fill();
    g.strokeStyle = 'rgba(0,0,0,.38)'; g.lineWidth = 1.5; g.stroke();
    g.fillStyle = 'rgba(16,22,30,.88)';
    rr(g, -9, -10, 23, 20, 5); g.fill();
    g.fillStyle = 'rgba(255,255,255,.16)';
    rr(g, -5, -8, 14, 7, 3); g.fill();
    g.fillStyle = 'rgba(150,190,220,.30)';
    rr(g, 15, -9, 8, 18, 3); g.fill();
    g.fillStyle = '#ffe9b0'; g.fillRect(29, -10, 3, 6); g.fillRect(29, 4, 3, 6);
    g.fillStyle = '#ff4d3d'; g.fillRect(-32, -10, 3, 6); g.fillRect(-32, 4, 3, 6);
    if (c.amb){
      g.fillStyle = '#ffffff'; rr(g, -8, -9, 20, 18, 4); g.fill();
      g.fillStyle = '#d4071a';
      g.fillRect(-2, -6, 8, 12);
      g.fillRect(-5, -2, 14, 4);
      const blink = Math.floor(performance.now() / 250) % 2;
      g.fillStyle = blink ? '#ff3b30' : '#2f6bff';
      g.fillRect(-11, -15, 6, 4); g.fillRect(-11, 11, 6, 4);
      g.fillStyle = blink ? '#2f6bff' : '#ff3b30';
      g.fillRect(6, -15, 6, 4); g.fillRect(6, 11, 6, 4);
    }
    g.restore();
  }

  function carBox(c){
    const halfL = 40, halfW = 18;
    const x = c.axis === 'h' ? c.pos : c.lane;
    const y = c.axis === 'h' ? c.lane : c.pos;
    return c.axis === 'h'
      ? { x0: x - halfL, x1: x + halfL, y0: y - halfW, y1: y + halfW }
      : { x0: x - halfW, x1: x + halfW, y0: y - halfL, y1: y + halfL };
  }
  function boxHits(a, z){ return !(a.x1 < z.x0 || a.x0 > z.x1 || a.y1 < z.y0 || a.y0 > z.y1); }
  // Occupied crossing area (junction plus one car length of margin).
  const zone = { x0: 180, x1: 460, y0: 100, y1: 380 };

  function step(dtOverride, atOverride){
    if (demo.amb){
      cars.forEach(function(c){ if (c.amb) c.wasActive = true; });
    } else {
      cars.forEach(function(c){ if (c.amb && c.wasActive){ c.pos = -120; c.crossing = false; c.ticket = undefined; c.wasActive = false; } });
    }
    const active = cars.filter(function(c){ return !c.amb || demo.amb; });
    const now = atOverride === undefined ? performance.now() : atOverride;
    let dt = dtOverride === undefined ? (now - lastT) / 1000 : dtOverride / 1000;
    lastT = now;
    dt = Math.min(0.4, Math.max(0.01, dt));
    const e = engine(atOverride);
    // Effective signal: preview overrides, accident beats ambulance.
    const greenNow = demo.acc ? false : (demo.amb ? true : e.green);

    // A car stops counting as crossing only once its body fully leaves the area.
    for (const c of active){
      if (c.crossing && !boxHits(carBox(c), zone)) { c.crossing = false; c.ticket = undefined; }
    }
    let reserved = active.some(function(c){ return c.crossing; });
    const stopOf = function(c){ return c.axis === 'h' ? (c.dir > 0 ? 200 : 440) : (c.dir > 0 ? 120 : 360); };
    const distOf = function(c){ return (stopOf(c) - c.pos) * c.dir; };
    // Fair admission: at most one car enters, strict FIFO by ticket. A car
    // gets its ticket when it first queues at the line, so no car can starve.
    // d <= 3: a queued car snaps to exactly 3 px before the line.
    if (!reserved && greenNow){
      const elig = active.filter(function(c){ const d = distOf(c); return !c.crossing && d <= 3 && d > -80; });
      if (elig.length){
        elig.forEach(function(c){ if (c.ticket === undefined) c.ticket = ++ticketCounter; });
        elig.sort(function(a,b){ return a.ticket - b.ticket; });
        elig[0].crossing = true; reserved = true;
      }
    }

    for (const c of active){
      const stop = stopOf(c);
      const dist = distOf(c);
      // Otherwise it brakes and queues exactly at the line (also when the
      // light just changed while it was rolling over the line). The lower
      // bound matters: a car that already crossed must never be pulled
      // back to the line (that was the blue-car teleport glitch).
      const holdAtLine = !c.crossing && ( !greenNow || reserved) && dist < 150 && dist > -80;
      if (holdAtLine && c.ticket === undefined) c.ticket = ++ticketCounter;  // FIFO position while queued
      const target = holdAtLine ? Math.min(c.vmax, Math.max(0, dist * 2.2)) : c.vmax;
      c.v += (target - c.v) * Math.min(1, dt * 4);
      if (target === 0 && c.v < 2) c.v = 0;
      c.pos += c.v * dt * c.dir;
      if (holdAtLine){
        const after = (stop - c.pos) * c.dir;
        // 8px: exponential braking is asymptotic and would otherwise creep
        // forever just short of the line, starving this car from admission.
        if (after < 8){ c.pos = stop - 3 * c.dir; c.v = 0; }
      }
      if (c.axis === 'h'){
        if (c.dir > 0 && c.pos > 730){ c.pos = -90; c.crossing = false; }
        if (c.dir < 0 && c.pos < -90){ c.pos = 730; c.crossing = false; }
      } else {
        if (c.dir > 0 && c.pos > 570){ c.pos = -80; c.crossing = false; }
        if (c.dir < 0 && c.pos < -80){ c.pos = 570; c.crossing = false; }
      }
    }
  }

  let lastT = performance.now();
  // Preview self-check: simulate with a virtual clock and return the worst
  // pairwise overlap ratio (0 = cars never touch). Run in the console:
  //   __overlapCheck(4000)
  window.__overlapCheck = function(n){
    const savedT = lastT, savedPos = cars.map(function(c){ return c.pos; }), savedV = cars.map(function(c){ return c.v; });
    const savedCross = cars.map(function(c){ return c.crossing; });
    const savedTicket = cars.map(function(c){ return c.ticket; });
    const savedActive = cars.map(function(c){ return c.wasActive; });
    const savedCounter = ticketCounter;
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
    cars.forEach(function(c, k){ c.pos = savedPos[k]; c.v = savedV[k]; c.crossing = savedCross[k]; c.ticket = savedTicket[k]; c.wasActive = savedActive[k]; });
    ticketCounter = savedCounter;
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
    cars.forEach(function(c){ if (!c.amb || demo.amb) drawCar(ctx, c); });
    const e = engine();
    const greenLamp = demo.acc ? false : (demo.amb ? true : e.green);
    // roadside signal, matching the dashboard state
    g.fillStyle = '#0d0f11'; rr(g, 20, 402, 22, 60, 6); g.fill();
    g.fillStyle = greenLamp ? 'rgba(255,80,70,.22)' : '#ff5046';
    g.beginPath(); g.arc(31, 418, 7, 0, 7); g.fill();
    g.fillStyle = greenLamp ? '#2fe07f' : 'rgba(47,224,127,.22)';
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
    const l = demo.acc ? 'A' : (demo.amb ? 'G' : (e.green ? 'G' : 'R'));
    return JSON.stringify({
      up: Math.floor(performance.now() / 1000), cam: 1, frameAge: 0, stale: 0,
      acc: demo.acc ? 1 : 0, accId: demo.accId, accWhy: demo.acc ? 'Preview accident hold' : '', accAgo: 0,
      amb: demo.amb ? 1 : 0,
      stl: demo.stl ? 1 : 0, stlPlate: demo.stl ? 'DL8CAF5678' : '----', stlId: 0,
      vio: 0, vioPlate: '----', vioMsg: '', vioId: 0,
      nAcc: 2, nAmb: 5, nStl: 1, nVio: 3, mute: demo.mute ? 1 : 0,
      fps: 9.8, ip: '192.168.4.1',
      ctrl: { on: demo.link ? 1 : 0, l: l, t: e.left },
      set: demo.set,
      dem: { veh: 4, mov: 2, stop: 2, wait: 8, fresh: 1 },
      loc: demo.loc,
      stolen: demo.lists.stolen, reg: demo.lists.reg, puc: demo.lists.puc,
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
    respond: function(u, opts){
      if (u.indexOf('/api/state') === 0) return text(stateJson());
      if (u === '/api/s' || u.indexOf('/api/s?') === 0) return text('0,0,0,----,192.168.4.1,0,15000,15000,1,1');
      if (u.indexOf('/capture') === 0)   return simCam ? jpgResponse() : window.__realFetch(u, arguments[1]);
      if (u.indexOf('/evidence.jpg') === 0) return jpgResponse();
      if (u.indexOf('/api/') === 0)      return text('ok');
      return text('?');
    }
  };

  // --- camera source switch: simulated scene <-> the real device feed ---
  let simCam = true;
  const realFrame = frame;
  function setCam(toSim){
    simCam = toSim;
    if (toSim){
      frame = function(){};
    } else {
      const cv0 = document.getElementById('cv');
      cv0.getContext('2d').clearRect(0, 0, cv0.width, cv0.height);
      frame = realFrame;
      realFrame();
    }
    syncStrip();
  }

  // --- preview toggles ---
  function syncStrip(){
    document.querySelectorAll('.pv-strip button').forEach(function(b){
      let on = false;
      if (b.dataset.cam) on = (b.dataset.cam === 'sim') === simCam;
      else if (b.dataset.link !== undefined) on = !demo.link;
      else {
        const wantAcc = b.dataset.acc === '1', wantAmb = b.dataset.amb === '1', wantStl = b.dataset.stl === '1';
        on = demo.acc === wantAcc && demo.amb === wantAmb && demo.stl === wantStl;
      }
      b.setAttribute('aria-pressed', on ? 'true' : 'false');
    });
  }
  document.querySelector('.pv-strip').addEventListener('click', function(ev){
    const b = ev.target.closest('button');
    if (!b) return;
    if (b.dataset.cam) setCam(b.dataset.cam === 'sim');
    else if (b.dataset.link !== undefined) demo.link = !demo.link;
    else {
      demo.acc = b.dataset.acc === '1';
      demo.amb = b.dataset.amb === '1';
      demo.stl = b.dataset.stl === '1';
      if (demo.acc) demo.accId++;
      demo.link = true;
    }
    syncStrip();
  });
  syncStrip();

  // Direct 60 fps renderer: stop the JPEG fetch/encode loop (the next
  // setTimeout frame() resolves to this no-op) and paint the scene straight
  // onto the visible canvas with requestAnimationFrame. No blob encode, no
  // bitmap decode, no AI/OCR work on new frames.
  frame = function(){};
  const live = document.getElementById('cv');
  const lg = live.getContext('2d');
  // Measure after a 180-frame warm-up so startup work does not skew the
  // number, and report the renderer's own cost per frame next to the fps.
  let frames = 0, fpsT0 = 0, framesInWindow = 0, renderMs = 0, fpsLogged = false;
  function paint(){
    if (!simCam){ requestAnimationFrame(paint); return; }
    const t0r = performance.now();
    renderScene(lg);
    renderMs += performance.now() - t0r;
    frames++;
    const now = performance.now();
    if (!fpsLogged){
      if (frames === 180){ fpsT0 = now; framesInWindow = 0; renderMs = 0; }
      else if (frames > 180){
        framesInWindow++;
        if (now - fpsT0 >= 1000){
          fpsLogged = true;
          console.info('[preview] live render fps (after warm-up):', Math.round(framesInWindow * 1000 / (now - fpsT0)),
            '- render cost per frame:', (renderMs / framesInWindow).toFixed(2), 'ms');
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
html = html.replace('</style></head>', '</style>\n' + HEAD_STUB + PVIEW_CSS + '</head>', 1)
assert '<body>' in html
html = html.replace('<body>', '<body>\n' + STRIP, 1)
assert '</script></body>' in html
html = html.replace('</script></body>', '</script>\n' + DEMO + '</body>', 1)

out = root / 'preview_grid.html'
out.write_text(html, encoding='utf-8')
print('wrote', out, len(html), 'chars')
