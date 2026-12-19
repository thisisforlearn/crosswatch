#pragma once



const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>CrossWatch</title>
<style>
:root{--road:#101317;--panel:#171b21;--edge:#2b323c;--paint:#f3eee0;--mut:#8d97a6;--amber:#f5b82e;--red:#ff4d4d;--green:#2fd37c;--cyan:#4cc9ff;--violet:#b78cff}
*{box-sizing:border-box}
body{margin:0;background:var(--road);color:var(--paint);font:15px/1.45 "Segoe UI",system-ui,-apple-system,Roboto,sans-serif}
button{font:inherit;cursor:pointer;border:0;border-radius:8px;padding:8px 13px;background:var(--amber);color:#1a1405;font-weight:600}
button.ghost{background:transparent;color:var(--paint);border:1px solid var(--edge)}
button.bad{background:var(--red);color:#fff}
button:focus-visible,input:focus-visible{outline:2px solid var(--cyan);outline-offset:2px}
input[type=text]{font:inherit;background:#0d1014;color:var(--paint);border:1px solid var(--edge);border-radius:8px;padding:8px 10px;min-width:0}
header{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;padding:14px 20px;border-bottom:3px dashed var(--edge)}
.brand{display:flex;gap:14px;align-items:center}
.gantry{display:flex;gap:5px;background:#000;padding:7px 8px;border-radius:10px}
.gantry i{width:13px;height:13px;border-radius:50%;display:block}
.gantry .r{background:var(--red)}.gantry .y{background:var(--amber)}.gantry .g{background:var(--green)}
h1{font-size:21px;margin:0;font-weight:700;letter-spacing:.2px}
.sub{margin:0;color:var(--mut);font-size:13px}
.hd{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.pill{padding:4px 11px;border-radius:99px;font-size:13px;border:1px solid var(--edge);color:var(--mut)}
.pill.ok{color:var(--green);border-color:#1d5a3b}.pill.bad{color:var(--red);border-color:#6b2222}
main{max-width:1200px;margin:0 auto;padding:16px;display:grid;gap:16px;grid-template-columns:minmax(0,1.75fr) minmax(0,1fr)}
@media(max-width:920px){main{grid-template-columns:1fr}}
.col{display:grid;gap:16px;align-content:start}
.panel{background:var(--panel);border:1px solid var(--edge);border-radius:6px;padding:14px}
.panel h2{margin:0 0 10px;font-size:15px;font-weight:700;color:var(--amber)}
.ban{grid-column:1/-1;display:none;border-radius:6px;padding:14px 18px;gap:14px;align-items:center;justify-content:space-between;flex-wrap:wrap;font-size:18px;font-weight:700}
.ban.show{display:flex}
.ban img{height:70px;border-radius:6px;border:2px solid #fff4}
#banAcc{background:#a3142a;animation:pulse 1s infinite}
#banStl{background:#5a2aa8}
#banAmb{background:#0c6e47}
@keyframes pulse{50%{background:#e02a46}}
@media(prefers-reduced-motion:reduce){#banAcc{animation:none}.lamp.blink{animation:none!important}}
canvas{width:100%;height:auto;display:block;background:#000;border-radius:4px}
.row{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px;align-items:center}
.hint{color:var(--mut);font-size:13px}
.signal{display:flex;align-items:center;gap:16px}
.head{background:#000;border-radius:12px;padding:10px;display:flex;flex-direction:column;gap:8px}
.lamp{width:38px;height:38px;border-radius:50%;background:#2a2f36;transition:background .15s,box-shadow .15s}
.lamp.r.on{background:var(--red);box-shadow:0 0 20px var(--red)}
.lamp.g.on{background:var(--green);box-shadow:0 0 20px var(--green)}
.lamp.blink{animation:bl 1s steps(1) infinite}
@keyframes bl{50%{background:#2a2f36;box-shadow:none}}
.big{font-size:26px;font-weight:700;line-height:1.1}
dl{display:grid;grid-template-columns:1fr auto;gap:6px 12px;margin:0}
dt{color:var(--mut)}dd{margin:0;font-weight:700;text-align:right}
.chips{display:flex;flex-wrap:wrap;gap:6px;margin-top:10px}
.chip{display:inline-flex;align-items:center;gap:6px;background:#0d1014;border:1px solid var(--edge);border-radius:6px;padding:4px 6px 4px 10px;font-variant-numeric:tabular-nums;font-weight:700;letter-spacing:1px}
.chip button{padding:0 7px;background:transparent;color:var(--red);font-size:16px;line-height:1.3}
.chip.hit{border-color:var(--violet);color:var(--violet)}
.seen{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}
.seen span{font-variant-numeric:tabular-nums;padding:2px 8px;border-radius:5px;background:#0d1014;border:1px solid var(--edge)}
.seen span.s{background:#3a1d78;border-color:var(--violet)}
#log{max-height:230px;overflow:auto;font-size:14px}
#log div{padding:5px 0;border-bottom:1px dashed var(--edge)}
#log b{color:var(--amber);font-weight:600;margin-right:6px;font-variant-numeric:tabular-nums}
.chip.rg{border-color:#1d5a3b;color:var(--green)}.chip.pc{border-color:#1f4c6b;color:var(--cyan)}
.seen span.u{background:#5a3a0c;border-color:var(--amber)}
.seen span.n{background:#0f3a52;border-color:var(--cyan)}
#banVio{background:#8a4b00}
.ai{display:grid;grid-template-columns:minmax(0,1fr) 2fr 44px;gap:4px 8px;align-items:center;margin-top:10px;font-size:13px}
.ai .n{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ai .b{height:8px;background:#0d1014;border-radius:4px;overflow:hidden}
.ai .b i{display:block;height:100%;width:0;background:var(--cyan);transition:width .15s}
.ai .b i.hot{background:var(--red)}
.ai .v{text-align:right;font-variant-numeric:tabular-nums;color:var(--mut)}
#toast{position:fixed;left:50%;bottom:22px;transform:translateX(-50%);background:#000;border:1px solid var(--amber);padding:9px 16px;border-radius:8px;opacity:0;pointer-events:none;transition:opacity .2s}
#toast.show{opacity:1}
</style></head><body>
<header>
  <div class="brand"><span class="gantry" aria-hidden="true"><i class="r"></i><i class="g"></i></span>
    <div><h1>CrossWatch</h1><p class="sub">Accident, ambulance and stolen-car watch</p></div></div>
  <div class="hd"><span id="conn" class="pill">connecting</span><span id="ctl" class="pill">signal controller: ?</span><span id="aiPill" class="pill">AI: loading</span><span id="ocrPill" class="pill">OCR: loading</span><button id="bSnd" class="ghost">Sound on</button></div>
</header>

<main>
  <section id="banAcc" class="ban"><span id="accTxt"></span><img id="evi" alt="Evidence photo"><button id="bDl" class="ghost">Download evidence</button><button id="bRes" class="ghost">Mark as resolved</button></section>
  <section id="banStl" class="ban"><span id="stlTxt"></span><button id="bAck" class="ghost">Dismiss</button></section>
  <section id="banVio" class="ban"><span id="vioTxt"></span><button id="bAckV" class="ghost">Dismiss</button></section>
  <section id="banAmb" class="ban"><span>Ambulance detected: green corridor is open</span></section>

  <div class="col">
    <div class="panel">
      <h2>Live camera (black and white)</h2>
      <canvas id="cv" width="640" height="480"></canvas>
      <div class="row">
        <button id="bTA" class="ghost">Test accident</button>
        <button id="bTM" class="ghost">Test ambulance</button>
        <button id="bMute" class="ghost">Mute buzzer</button>
      </div>
    </div>
    <div class="panel" id="clipP" style="display:none"><h2>Collision video</h2><canvas id="clipCv" width="640" height="480"></canvas><p class="hint" id="clipHint"></p></div>
    <div class="panel">
      <h2>Traffic light location</h2>
      <div id="locName" style="font-size:18px;font-weight:700">Not set yet</div>
      <iframe id="locMap" title="Map of the traffic light" style="width:100%;height:240px;border:0;border-radius:4px;margin-top:8px;display:none" loading="lazy"></iframe>
      <p class="hint"><a id="locLink" href="#" target="_blank" rel="noopener" style="color:var(--cyan);display:none">Open in Google Maps</a></p>
      <div class="row"><input type="text" id="inLocN" inputmode="text" placeholder="Name, e.g. MG Road junction" style="flex:1 1 150px"><input type="text" id="inLocC" inputmode="text" placeholder="Latitude, longitude  e.g. 26.9124, 75.7873" style="flex:1 1 200px"><button id="bLoc">Save location</button><button id="bLocClear" class="ghost">Clear</button></div>
      <p class="hint">Tip: in Google Maps, right-click the spot and click the numbers to copy them. The map needs internet.</p>
    </div>
    <div class="panel"><h2>Event log</h2><div class="row" style="margin:0 0 8px"><button id="bCsv" class="ghost">Export log (CSV)</button></div><div id="log"></div></div>
  </div>

  <div class="col">
    <div class="panel">
      <h2>Traffic signal</h2>
      <div class="signal">
        <div class="head"><div id="lR" class="lamp r"></div><div id="lG" class="lamp g"></div></div>
        <div><div class="big" id="sigTxt">no data</div><div class="hint" id="sigSub"></div></div>
      </div>
    </div>

    <div class="panel"><h2>Signal timings</h2><div class="row"><label>Green (s) <input type="text" id="inSetG" inputmode="numeric" style="width:70px"></label><label>Red (s) <input type="text" id="inSetR" inputmode="numeric" style="width:70px"></label><button id="bSet">Save timings</button></div><p class="hint" id="setMsg">Base cycle. Demand adaptation works in Pre-trained AI mode; Teachable Machine mode uses the base cycle.</p></div>
    <div class="panel">
      <h2>AI detector (runs in this browser)</h2>
      <div class="hint" id="aiSt">Starting...</div>
      <div class="ai" id="aiBars"></div>
      <div class="row"><input type="text" id="inM" placeholder="Own Teachable Machine model link (optional)" style="flex:1"><button id="bLoadU" class="ghost">Use it</button><button id="bPre" class="ghost">Pre-trained</button></div>
      <div class="row"><input type="text" id="inL" placeholder="class name, e.g. accident" style="flex:1"><button id="bSave" class="ghost">Save photo</button><button id="bBurst" class="ghost">Save 10</button></div>
      <p class="hint">Saves 224x224 black-and-white photos to this PC (only needed if you train your own model).</p>
    </div>

    <div class="panel">
      <h2>Today</h2>
      <dl>
        <dt>Accidents</dt><dd id="sAcc">0</dd>
        <dt>Ambulance priority runs</dt><dd id="sAmb">0</dd>
        <dt>Stolen-car alerts</dt><dd id="sStl">0</dd>
        <dt>Registration / pollution flags</dt><dd id="sVio">0</dd>
        <dt>Camera speed</dt><dd id="sFps">-</dd>
        <dt>Device address</dt><dd id="sIp">-</dd>
      </dl>
    </div>

    <div id="lists"></div>

    <div class="panel">
      <h2>Number reader</h2>
      <p class="hint" id="ocrSt">Starting...</p>
      <div class="seen" id="seen"></div>
      <div class="row"><button id="bZone" class="ghost">Set plate zone</button><button id="bZoneX" class="ghost">Clear zone</button></div>
      <label class="hint" style="display:block;margin-top:8px">Join broken digits: <b id="jnVal">4</b><input type="range" id="join" min="0" max="8" step="1" value="4" style="width:100%"></label>
      <p class="hint" id="zoneHint">Tip: drag a box on the live picture where plates pass. The reader then enlarges and sharpens only that part, which helps a lot with a blurry camera.</p>
      <div class="row"><input type="text" id="inT" inputmode="text" placeholder="Test plate, e.g. RJ14AB1234" style="flex:1"><button id="bSim" class="ghost">Simulate sighting</button></div>
    </div>
  </div>
</main>
<div id="toast"></div>

<script>



const MODEL_URL='';          
const AI_MS=200;             
const READ_VOTES=2;          


const VEHICLES=/^(car|truck|bus|motorcycle|bicycle)$/;  
const MIN_SCORE=0.30;        
const OVERLAP=0.20;          
const MOVE_PX=30; // px/sec             
const FLIP_RATIO=0.5;       
const FLIP_NEED=8;           
const AMB_TH=0.25;           
const PRE_WIN=4, PRE_ACC=3, PRE_AMB=2;   


const TH_ACC=0.85, TH_AMB=0.85;          
const TM_WIN=6, TM_ACC=4, TM_AMB=3;

const $=id=>document.getElementById(id);
let pin=(function(){try{return sessionStorage.getItem('pin')}catch(e){return ''}})()||'',pinGen=0,inGDirty=false,inRDirty=false,S=null,lastAcc=-1,lastSeenKey='',lastLogKey='',lastStl=-1,lastVio=-1,lastLists='',lastLoc='',lastClipAcc=-1,lastBmp=null,snd=true,ac=null;
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
let toastTo=null;
function toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');clearTimeout(toastTo);toastTo=setTimeout(()=>t.classList.remove('show'),2200)}
function beep(f,d){if(!snd)return;try{ac=ac||new(window.AudioContext||window.webkitAudioContext)();if(ac.state==='suspended')ac.resume();const o=ac.createOscillator(),g=ac.createGain();o.type='square';o.frequency.value=f;g.gain.value=.07;o.connect(g);g.connect(ac.destination);o.start();o.stop(ac.currentTime+d)}catch(e){}}
let sirenTimers=[];function siren(){if(!snd)return;sirenTimers.forEach(clearTimeout);sirenTimers=[];for(let i=0;i<8;i++)sirenTimers.push(setTimeout(()=>beep(i%2?660:900,.22),i*280))}
document.addEventListener('click',()=>{try{ac=ac||new(window.AudioContext||window.webkitAudioContext)();if(ac.state==='suspended')ac.resume()}catch(e){}});

async function fetchTimeout(url,opts,ms){
  const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),ms||5000);
  try{const r=await fetch(url,{...(opts||{}),signal:ctl.signal});const text=await r.text();return {status:r.status,ok:r.ok,text};}
  finally{clearTimeout(to)}
}
function setPin(v,genUsed){
  if(genUsed!==undefined&&genUsed!==pinGen)return false;
  pin=v;pinGen++;
  try{if(v)sessionStorage.setItem('pin',v);else sessionStorage.removeItem('pin')}catch(e){}
  return true;
}
async function adminDirect(path,canPrompt){
  if(!pin){if(!canPrompt)throw new Error('nopin');const entered=(prompt('Admin PIN')||'').trim();if(!entered)throw new Error('nopin');setPin(entered);}
  const usedPin=pin,usedGen=pinGen;
  const r=await fetchTimeout(path,{cache:'no-store',headers:{'X-Pin':usedPin}},6000);
  if(r.status===401||r.status===403){if(pin===usedPin)setPin('',usedGen);toast('Wrong PIN');throw new Error('pin')}
  if(r.status===429){if(pin===usedPin)setPin('',usedGen);toast('Too many tries, wait a minute');throw new Error('pin')}
  if(!r.ok)throw new Error(r.text||'request failed');
  return r.text;
}
let adminChain=Promise.resolve();
function admin(path,canPrompt){
  const run=()=>adminDirect(path,canPrompt);
  const p=adminChain.then(run,run);
  adminChain=p.then(()=>{},()=>{});
  return p;
}
const authHdr=()=>pin?{'X-Pin':pin}:{};
let evidenceSeq=0,evidenceCtl=null,evidBusy=false,evidForId=-1;
async function fetchEvidence(forId){
  if(evidBusy&&forId!==undefined&&forId!==evidForId&&evidenceCtl)evidenceCtl.abort();
  if(evidBusy)return false;
  evidBusy=true;
  const seq=++evidenceSeq;
  if(evidenceCtl)evidenceCtl.abort();
  const ctl=new AbortController();evidenceCtl=ctl;
  const to=setTimeout(()=>ctl.abort(),6000);
  try{
    if(forId!==undefined&&forId!==evidForId){const old0=$('evi').src;if(old0&&old0.startsWith('blob:'))URL.revokeObjectURL(old0);$('evi').removeAttribute('src');}
    const r=await fetch('/evidence.jpg',{cache:'no-store',headers:authHdr(),signal:ctl.signal});
    if(!r.ok)return false;
    const blob=await r.blob();
    if(seq!==evidenceSeq)return false;
    const old=$('evi').src;if(old&&old.startsWith('blob:'))URL.revokeObjectURL(old);
    if(forId!==undefined&&forId!==lastAcc)return false;
    $('evi').src=URL.createObjectURL(blob);if(forId!==undefined)evidForId=forId;return true;
  }catch(e){return false}
  finally{clearTimeout(to);if(evidenceCtl===ctl){evidenceCtl=null;evidBusy=false}}
}
const act=(p,m)=>admin(p,true).then(t=>{if(m)toast(m);setTimeout(poll,150);return t}).catch(e=>{if(e.message!=='pin'&&e.message!=='nopin')toast('Failed — check camera connection')});

let stateOk=false,pollBusy=false;
async function poll(){
  if(pollBusy)return;pollBusy=true;
  const usedPin=pin,usedGen=pinGen;
  const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),4000);
  try{
    const r=await fetch('/api/state',{cache:'no-store',headers:usedPin?{'X-Pin':usedPin}:{},signal:ctl.signal});
    if(r.status===401||r.status===403||r.status===429){
      if(pin===usedPin)setPin('',usedGen);
      stateOk=false;$('conn').textContent=r.status===429?'Too many tries — wait a minute':'PIN needed (click any action button)';$('conn').className='pill bad';return;
    }
    if(!r.ok)throw new Error('http '+r.status);
    const text=await r.text();
    S=JSON.parse(text);stateOk=true;render(S);
    if(S.stale){$('conn').textContent='Camera frame stale';$('conn').className='pill bad'}
    else if(S.cam===0){$('conn').textContent='Camera offline (signal API only)';$('conn').className='pill bad'}
    else{$('conn').textContent='Camera online';$('conn').className='pill ok'}
  }catch(e){stateOk=false;$('conn').textContent='Camera offline';$('conn').className='pill bad'}
  finally{clearTimeout(to);pollBusy=false}
}

function render(s){
  const acc=!!s.acc;
  $('banAcc').classList.toggle('show',acc);
  if(acc){
    $('accTxt').textContent='Accident detected: '+s.accWhy+' ('+s.accAgo+' s ago)';
    if(s.accId!==lastAcc){lastAcc=s.accId;fetchEvidence(s.accId);siren();if(navigator.vibrate)navigator.vibrate([300,150,300,150,600])}
  }
  if(acc&&evidForId!==s.accId)fetchEvidence(s.accId);
  document.title=acc?'ACCIDENT - CrossWatch':'CrossWatch';

  const stl=!!s.stl;
  $('banStl').classList.toggle('show',stl);
  if(stl){$('stlTxt').textContent='Stolen vehicle spotted: '+s.stlPlate;
    if(s.stlId!==lastStl){lastStl=s.stlId;if(snd)[0,1,2].forEach(i=>setTimeout(()=>beep(520,.5),i*700))}}
  $('banAmb').classList.toggle('show',!!s.amb);

  const c=s.ctrl||{on:0},L=c.on?c.l:'';
  $('lR').className='lamp r'+((L==='R'||L==='A')?' on':'')+(L==='A'?' blink':'');
  $('lG').className='lamp g'+(L==='G'?' on':'');
  const nm={R:'Red',G:'Green',A:'Red (accident hold)'};
  $('sigTxt').textContent=c.on?nm[L]||L:'Controller offline';
  $('sigSub').textContent=c.on?(L==='A'?'Road blocked, buzzer sounding':(s.amb?'Ambulance priority':'Auto cycle, '+c.t+' s left')):'Check the ESP8266 power and WiFi';
  if(s.dem&&s.dem.fresh)$('sigSub').textContent+=' · '+s.dem.veh+' vehicles, '+s.dem.stop+' waiting';
  if(s.set){const gIn=$('inSetG'),rIn=$('inSetR');if(document.activeElement!==gIn&&!inGDirty)gIn.value=Math.round(s.set.g/1000);if(document.activeElement!==rIn&&!inRDirty)rIn.value=Math.round(s.set.r/1000);}
  $('ctl').textContent='signal controller: '+(c.on?'online':'offline');$('ctl').className='pill '+(c.on?'ok':'bad');

  $('sAcc').textContent=s.nAcc;$('sAmb').textContent=s.nAmb;$('sStl').textContent=s.nStl;
  $('sFps').textContent=(s.fps||0).toFixed(1)+' fps';$('sIp').textContent=s.ip;
  $('bMute').textContent=s.mute?'Unmute buzzer':'Mute buzzer';

  const vio=!!s.vio;
  $('banVio').classList.toggle('show',vio);
  if(vio){$('vioTxt').textContent=s.vioMsg+': '+s.vioPlate;
    if(s.vioId!==lastVio){lastVio=s.vioId;if(snd)[0,1].forEach(i=>setTimeout(()=>beep(380,.45),i*600))}}
  $('sVio').textContent=s.nVio;
  renderLists(s);
  renderLoc(s);
  if(acc&&s.accId!==lastClipAcc){lastClipAcc=s.accId;postRoll=CLIP_POST}
  const _sk=JSON.stringify(s.seen||[]);if(_sk!==lastSeenKey){lastSeenKey=_sk;$('seen').innerHTML=(Array.isArray(s.seen)?s.seen:[]).map(p=>{const f=p[1],t=[];if(f&1)t.push('stolen');if(f&2)t.push('unregistered');if(f&4)t.push('no pollution cert');
    return '<span class="'+(f&1?'s':(f&2?'u':(f&4?'n':'')))+'">'+esc(p[0])+(t.length?' - '+t.join(', '):' - ok')+'</span>'}).join('');}
  const _lk=JSON.stringify(s.ev||[]);if(_lk!==lastLogKey){lastLogKey=_lk;$('log').innerHTML=(Array.isArray(s.ev)?s.ev:[]).map(e=>'<div><b>'+esc(e[0])+'</b>'+esc(e[1])+'</div>').join('')||'<div class="hint">No events yet.</div>';}
}


const cv=$('cv'),cx=cv.getContext('2d');
let overlay=[],zone=null,drag=null,zoneMode=false;
try{zone=JSON.parse(localStorage.getItem('zone')||'null')}catch(e){}
if(zone&&!(Array.isArray(zone)&&zone.length===4&&zone.every(v=>Number.isFinite(v))&&zone[0]>=0&&zone[1]>=0&&zone[2]>0.02&&zone[3]>0.02&&zone[0]+zone[2]<=1.01&&zone[1]+zone[3]<=1.01))zone=null;
function draw(){
  if(!lastBmp)return;
  if(cv.width!==lastBmp.width)cv.width=lastBmp.width;if(cv.height!==lastBmp.height)cv.height=lastBmp.height;cx.drawImage(lastBmp,0,0);
  cx.lineWidth=2;cx.font='bold 14px sans-serif';
  for(const o of overlay){
    cx.strokeStyle=o.hit?'#ff4d4d':(o.amb?'#4cc9ff':'#2fd37c');
    cx.strokeRect(o.b[0],o.b[1],o.b[2],o.b[3]);cx.fillStyle=cx.strokeStyle;
    cx.fillText('#'+o.id+' '+o.cls+(o.amb?' AMBULANCE':''),o.b[0]+3,Math.max(14,o.b[1]-4));
  }
  const z=drag||zone;
  if(z){cx.strokeStyle='#f5b82e';cx.setLineDash([8,5]);cx.strokeRect(z[0]*cv.width,z[1]*cv.height,z[2]*cv.width,z[3]*cv.height);cx.setLineDash([]);
    cx.fillStyle='#f5b82e';cx.fillText('plate zone',z[0]*cv.width+4,Math.max(14,z[1]*cv.height-5))}
}
const fpos=e=>{const r=cv.getBoundingClientRect();return[Math.min(1,Math.max(0,(e.clientX-r.left)/r.width)),Math.min(1,Math.max(0,(e.clientY-r.top)/r.height))]};
cv.addEventListener('pointerdown',e=>{if(!zoneMode)return;const p=fpos(e);drag=[p[0],p[1],0,0];drag.o=p;drag.id=e.pointerId;try{cv.setPointerCapture(e.pointerId)}catch(x){}e.preventDefault()});
cv.addEventListener('pointermove',e=>{if(!drag||e.pointerId!==drag.id)return;const p=fpos(e),o=drag.o;const did=drag.id;drag=[Math.min(o[0],p[0]),Math.min(o[1],p[1]),Math.abs(p[0]-o[0]),Math.abs(p[1]-o[1])];drag.o=o;drag.id=did;draw()});
cv.addEventListener('pointerup',e=>{
  if(!drag||e.pointerId!==drag.id)return;const d=drag;drag=null;zoneMode=false;cv.style.cursor='';cv.style.touchAction='';$('bZone').textContent='Set plate zone';
  if(d[2]<.03||d[3]<.03){toast('Zone too small, drag a bigger box');draw();return}
  zone=[d[0],d[1],d[2],d[3]];try{localStorage.setItem('zone',JSON.stringify(zone))}catch(x){}
  toast('Plate zone saved');draw();
});
const cancelDrag=e=>{if(!drag||(e&&e.pointerId!==undefined&&e.pointerId!==drag.id))return;drag=null;zoneMode=false;cv.style.cursor='';cv.style.touchAction='';$('bZone').textContent='Set plate zone';draw()};
cv.addEventListener('pointercancel',cancelDrag);
cv.addEventListener('lostpointercapture',cancelDrag);
let camFrameId=0,ocrSnapBmp=null;
async function frame(){
  if(!document.hidden&&stateOk){
    const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),2500);
    try{
      const r=await fetch('/capture?'+Date.now(),{cache:'no-store',headers:authHdr(),signal:ctl.signal});
      if(r.ok){const blob=await r.blob();const old=lastBmp;lastBmp=await createImageBitmap(blob);camFrameId++;frameSnap={bmp:lastBmp,fid:camFrameId,ts:Date.now()};const inRing=ring.some(f=>f.b===old);const inClip=clipFrames&&clipFrames.some(f=>f.b===old);if(old&&old!==lastBmp&&!inRing&&!inClip&&old!==ocrSnapBmp)old.close();draw();recordClip();}
    }catch(e){}finally{clearTimeout(to)}
  }
  setTimeout(frame,90);
}


$('bSnd').onclick=()=>{snd=!snd;if(!snd){sirenTimers.forEach(clearTimeout);sirenTimers=[]}$('bSnd').textContent=snd?'Sound on':'Sound off'};
$('bTA').onclick=()=>act('/api/sim?type=accident','Test accident sent');
$('bTM').onclick=()=>act('/api/sim?type=ambulance','Test ambulance sent (15 s)');
$('bRes').onclick=()=>act('/api/resolve?type=acc','Resolved');
$('bAck').onclick=()=>act('/api/resolve?type=stl','Dismissed');
$('bMute').onclick=()=>act('/api/mute?v='+(S&&S.mute?0:1));
$('inSetG').addEventListener('input',()=>inGDirty=true);$('inSetR').addEventListener('input',()=>inRDirty=true);
$('bSet').onclick=()=>{if(!S||!S.set){toast('Wait for camera data first');return}const g=parseInt($('inSetG').value),r=parseInt($('inSetR').value);if(!(g>=3&&g<=120&&r>=3&&r<=120)){toast('Enter 3-120 seconds');return}act('/api/settings?g='+(g*1000)+'&r='+(r*1000)+'&acap='+S.set.acap,'Timings saved').then(t=>{if(t==='ok'){inGDirty=false;inRDirty=false}})};
$('bLocClear').onclick=()=>act('/api/loc?clear=1','Location cleared').then(t=>{if(t==='ok'){$('inLocN').value='';$('inLocC').value=''}});
$('bDl').onclick=async()=>{const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),6000);try{const r=await fetch('/evidence.jpg',{cache:'no-store',headers:authHdr(),signal:ctl.signal});if(!r.ok){toast('No evidence photo');return}const blob=await r.blob();const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='crosswatch-evidence.jpg';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),3000);}catch(e){toast('Download failed')}finally{clearTimeout(to)}};
$('bCsv').onclick=()=>{const rows=(S&&S.ev)?S.ev.slice().reverse().map(e=>'"'+String(e[0]).replace(/"/g,'""')+'","'+String(e[1]).replace(/"/g,'""')+'"').join('\n'):'';const a=document.createElement('a');a.href=URL.createObjectURL(new Blob(['time,event\n'+rows],{type:'text/csv'}));a.download='crosswatch-log.csv';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),3000)};
$('bAckV').onclick=()=>act('/api/resolve?type=vio','Dismissed');
$('bZone').onclick=()=>{zoneMode=!zoneMode;cv.style.cursor=zoneMode?'crosshair':'';cv.style.touchAction=zoneMode?'none':'';$('bZone').textContent=zoneMode?'Drag on the picture...':'Set plate zone'};
$('bZoneX').onclick=()=>{zone=null;try{localStorage.removeItem('zone')}catch(e){}toast('Plate zone cleared');draw()};
const normP=v=>String(v).toUpperCase().replace(/[^A-Z0-9]/g,'');
const LISTS=[['stolen','Stolen vehicles','Add stolen: full plate','chip','No stolen vehicles listed yet.'],
             ['reg','Registered vehicles','Add registered: full plate','chip rg','Nobody is registered yet: every car will be flagged as unregistered.'],
             ['puc','Pollution-certified vehicles','Add pollution-certified: full plate','chip pc','Nobody has a certificate yet: every car will be flagged.']];
$('lists').innerHTML=LISTS.map(l=>'<div class="panel" style="margin-bottom:16px"><h2>'+l[1]+'</h2><div class="row" style="margin-top:0"><input type="text" id="in_'+l[0]+'" placeholder="'+l[2]+'" style="flex:1"><button data-add="'+l[0]+'">Add</button></div><div class="chips" id="ls_'+l[0]+'"></div><p class="hint" id="le_'+l[0]+'">'+l[4]+'</p></div>').join('');
function renderLists(s){
  const key=s.stolen+'|'+s.reg+'|'+s.puc;if(key===lastLists)return;lastLists=key;
  for(const l of LISTS){const a=s[l[0]]?s[l[0]].split(','):[];
    $('ls_'+l[0]).innerHTML=a.map(n=>'<span class="'+l[3]+'">'+esc(n)+'<button data-t="'+l[0]+'" data-n="'+esc(n)+'" title="Remove" aria-label="Remove '+esc(n)+'">&times;</button></span>').join('');
    $('le_'+l[0]).style.display=a.length?'none':'block'}
}
async function addPlate(t){
  const v=normP($('in_'+t).value);
  if(v.length<4){toast('Enter a full plate');return}
  const res=await act('/api/list/add?t='+t+'&n='+encodeURIComponent(v),'Added '+v);if(res==='ok')$('in_'+t).value='';
}
$('lists').addEventListener('click',e=>{
  const a=e.target.getAttribute&&e.target.getAttribute('data-add');if(a){addPlate(a);return}
  const t=e.target.getAttribute&&e.target.getAttribute('data-t'),n=e.target.getAttribute&&e.target.getAttribute('data-n');
  if(t&&n)act('/api/list/del?t='+t+'&n='+encodeURIComponent(n),'Removed '+n);
});
$('lists').addEventListener('keydown',e=>{if(e.key==='Enter'&&e.target.id&&e.target.id.startsWith('in_'))addPlate(e.target.id.slice(3))});
$('bSim').onclick=async()=>{
  const v=normP($('inT').value);
  if(v.length<4){toast('Enter a full plate');return}
  try{await admin('/api/plate?n='+v,true);await admin('/api/plate?n='+v,true);toast('Sighting sent: '+v);setTimeout(poll,200)}catch(e){}
};


const CLIP_N=36, CLIP_POST=10;
let ring=[],postRoll=0,clipFrames=null,clipRun=0;
async function recordClip(){
  ring.push({b:lastBmp,t:Date.now()});
  while(ring.length>CLIP_N+CLIP_POST){const ev=ring.shift();if(ev.b!==lastBmp&&ev.b!==ocrSnapBmp&&!(clipFrames&&clipFrames.some(f=>f.b===ev.b)))try{ev.b.close()}catch(e){}}
  if(postRoll>0&&--postRoll===0){
    const oldClip=clipFrames;clipFrames=ring;ring=[];
    if(oldClip)oldClip.forEach(f=>{if(f.b!==lastBmp&&!clipFrames.some(g=>g.b===f.b))try{f.b.close()}catch(e){}});
    playClip();
  }
}
function playClip(){
  const id=++clipRun,cc=$('clipCv'),g=cc.getContext('2d'),f=clipFrames;
  $('clipP').style.display='block';cc.width=f[0].b.width;cc.height=f[0].b.height;
  $('clipHint').textContent='Last collision: '+f.length+' pictures, looping';
  let k=0;
  (function next(){
    if(id!==clipRun)return;
    if(document.hidden){setTimeout(next,500);return}
    try{g.drawImage(f[k].b,0,0);}catch(e){}
    const dt=k+1<f.length?Math.min(400,Math.max(60,f[k+1].t-f[k].t)):900;
    k=(k+1)%f.length;setTimeout(next,dt);
  })();
}


function renderLoc(s){
  const L=s.loc,key=L?L.n+'|'+L.lat+'|'+L.lon:'none';
  if(key===lastLoc)return;lastLoc=key;
  if(!L){$('locName').textContent='Not set yet';$('locMap').style.display='none';$('locLink').style.display='none';return}
  $('locName').textContent=L.n||'Traffic light';
  const dx=.004,dy=.0025,bb=[L.lon-dx,L.lat-dy,L.lon+dx,L.lat+dy].map(v=>v.toFixed(6)).join('%2C');
  $('locMap').src='https://www.openstreetmap.org/export/embed.html?bbox='+bb+'&layer=mapnik&marker='+encodeURIComponent(L.lat+','+L.lon);
  $('locMap').style.display='block';
  $('locLink').href='https://www.google.com/maps?q='+L.lat+','+L.lon;$('locLink').style.display='inline';
}
$('bLoc').onclick=()=>{
  const n=($('inLocN').value||'').trim(),c=($('inLocC').value||'').match(/-?\d+(\.\d+)?/g);
  if(!c||c.length<2){toast('Enter latitude and longitude');return}
  const lat=parseFloat(c[0]),lon=parseFloat(c[1]);
  if(Math.abs(lat)>90||Math.abs(lon)>180){toast('Those numbers are not a valid location');return}
  act('/api/loc?name='+encodeURIComponent(n)+'&lat='+lat+'&lon='+lon,'Location saved');
};

const withTimeout=(p,ms)=>Promise.race([p,new Promise((_,rej)=>setTimeout(()=>rej(new Error('ai timeout')),ms))]);
const loadScript=src=>new Promise((ok,no)=>{const s=document.createElement('script');const to=setTimeout(()=>{s.remove();no(new Error('timeout'))},15000);s.src=src;s.onload=()=>{clearTimeout(to);ok()};s.onerror=()=>{clearTimeout(to);no(new Error('load'))};document.head.appendChild(s)});


const gc=document.createElement('canvas');gc.width=gc.height=224;
const gg=gc.getContext('2d',{willReadFrequently:true});
function grayFrame(src){
  const bmp=src||lastBmp;if(!bmp)return null;
  gg.drawImage(bmp,0,0,224,224);
  const im=gg.getImageData(0,0,224,224),d=im.data;
  for(let i=0;i<d.length;i+=4){const v=d[i]*.299+d[i+1]*.587+d[i+2]*.114;d[i]=d[i+1]=d[i+2]=v}
  gg.putImageData(im,0,0);return gc;
}
const gf=document.createElement('canvas');
const gfx=gf.getContext('2d',{willReadFrequently:true});
function grayFull(src){
  const bmp=src||lastBmp;if(!bmp)return null;
  if(gf.width!==bmp.width)gf.width=bmp.width;if(gf.height!==bmp.height)gf.height=bmp.height;gfx.drawImage(bmp,0,0);
  const im=gfx.getImageData(0,0,gf.width,gf.height),d=im.data;
  for(let i=0;i<d.length;i+=4){const v=d[i]*.299+d[i+1]*.587+d[i+2]*.114;d[i]=d[i+1]=d[i+2]=v}
  gfx.putImageData(im,0,0);return gf;
}
let detectCv=null;
function grayDetect(g){
  if(!g)return null;
  if(!detectCv)detectCv=document.createElement('canvas');
  const W=Math.min(512,g.width),H=Math.max(1,Math.round(g.height*W/g.width));
  if(detectCv.width!==W)detectCv.width=W;
  if(detectCv.height!==H)detectCv.height=H;
  const x=detectCv.getContext('2d',{willReadFrequently:true});x.drawImage(g,0,0,W,H);
  return detectCv;
}
function savePhoto(){
  const c=grayFrame();if(!c){toast('No camera picture yet');return}
  const lab=($('inL').value.toLowerCase().replace(/[^a-z0-9_-]/g,'')||'photo');
  c.toBlob(b=>{if(!b)return;const a=document.createElement('a');a.href=URL.createObjectURL(b);a.download=lab+'_'+Date.now()+'.png';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),3000)},'image/png');
}
$('bSave').onclick=savePhoto;
$('bBurst').onclick=()=>{for(let i=0;i<10;i++)setTimeout(savePhoto,i*400);toast('Saving 10 photos, 0.4 s apart')};


let tm=null,labels=[],iAcc=-1,iAmb=-1,hAcc=[],hAmb=[],accArmed=true,lastAmbSent=0,lastAmbClearSent=0,ambCursor=0,ambMissStreak=0,ambActiveSent=false,accPending=false,ambPending=false,ambClearPending=false,cfg={win:PRE_WIN,acc:PRE_ACC,amb:PRE_AMB};
function aiMsg(t,state){$('aiSt').textContent=t;$('aiPill').textContent='AI: '+(state||'loading');$('aiPill').className='pill '+(state==='running'?'ok':(state==='error'?'bad':''))}
function makeBars(names){$('aiBars').innerHTML=names.map((l,i)=>'<span class="n">'+esc(l)+'</span><span class="b"><i id="bar'+i+'"></i></span><span class="v" id="val'+i+'">0%</span>').join('')}
function setBar(i,f,hot){const b=$('bar'+i);if(!b)return;f=Math.max(0,Math.min(1,f));b.style.width=(f*100).toFixed(0)+'%';b.className=hot?'hot':'';$('val'+i).textContent=(f*100).toFixed(0)+'%'}
function push(a,v){a.push(v);if(a.length>cfg.win)a.shift()}

function decide(accHit,accNow,accWhy,ambHit){
  push(hAcc,accHit);push(hAmb,ambHit);
  const nA=hAcc.filter(Boolean).length,nM=hAmb.filter(Boolean).length,t=Date.now();
  if(nA>=cfg.acc&&accArmed&&!accPending){
    accPending=true;
    admin('/api/acc?why='+encodeURIComponent(accWhy),false).then(()=>{accPending=false;accArmed=false;setTimeout(poll,150)}).catch(()=>{accPending=false});
  }
  if(nA===0&&!accNow)accArmed=true;
  if(ambHit)ambMissStreak=0;else ambMissStreak++;
  if(nM>=cfg.amb&&t-lastAmbSent>1000&&!ambPending){
    ambPending=true;
    lastAmbSent=t;
    admin('/api/amb',false).then(()=>{ambPending=false;ambActiveSent=true;setTimeout(poll,150)}).catch(()=>{ambPending=false;lastAmbSent=0});
  }
  if(ambActiveSent&&!ambClearPending&&!ambHit&&ambMissStreak>=6&&t-lastAmbClearSent>5000){ambClearPending=true;lastAmbClearSent=t;admin('/api/ambclear',false).then(()=>{ambClearPending=false;ambActiveSent=false}).catch(()=>{ambClearPending=false});}
}
async function startAI(){
  let savedUrl='';try{savedUrl=localStorage.getItem('modelUrl')||''}catch(e){}
  const url=MODEL_URL||savedUrl||'';
  try{ if(url)await loadTM(url); else await startPre(); }
  catch(e){console.log(e);aiMsg('Could not start the AI (no internet?). The Test buttons still work.','error')}
}
$('bLoadU').onclick=()=>{const u=$('inM').value.trim();if(!u){toast('Paste the model link');return}try{localStorage.setItem('modelUrl',u)}catch(e){}location.reload()};
$('bPre').onclick=()=>{try{localStorage.removeItem('modelUrl')}catch(e){}location.reload()};


let det=null,mob=null,tracks=[],nextId=1,lastAiFid=-1,lastTmFid=-1,lastOcrFid=-1,frameSnap=null,ambIter=0;const pairPrevDist=new Map();
async function startPre(){
  aiMsg('Loading pre-trained AI (internet needed the first time)...');
  await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow/tfjs@4.22.0/dist/tf.min.js');
  await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow-models/coco-ssd@2.2.3/dist/coco-ssd.min.js');
  await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow-models/mobilenet@2.1.1/dist/mobilenet.min.js');
  aiMsg('Loading models...');
  det=await cocoSsd.load({base:'mobilenet_v2'});
  mob=await mobilenet.load({version:2,alpha:1.0});
  makeBars(['Ambulance','Accident']);
  aiMsg('Pre-trained AI watching the road (black and white).','running');
  preLoop();
}
function overlapFrac(a,b){
  const w=Math.min(a[0]+a[2],b[0]+b[2])-Math.max(a[0],b[0]),h=Math.min(a[1]+a[3],b[1]+b[3])-Math.max(a[1],b[1]);
  if(w<=0||h<=0)return 0;const inter=w*h;const uni=a[2]*a[3]+b[2]*b[3]-inter;return uni>0?inter/uni:0;
}
function overlapMin(a,b){
  const w=Math.min(a[0]+a[2],b[0]+b[2])-Math.max(a[0],b[0]),h=Math.min(a[1]+a[3],b[1]+b[3])-Math.max(a[1],b[1]);
  if(w<=0||h<=0)return 0;return w*h/Math.min(a[2]*a[3],b[2]*b[3]);
}
function updateTracks(ds){
  tracks.forEach(t=>t.matched=false);
  const nowT=performance.now();
  const gatePx=lastBmp?Math.max(60,lastBmp.width*0.15):120;
  const pairs=[];
  for(let di=0;di<ds.length;di++){const d=ds[di];const cx0=d.bbox[0]+d.bbox[2]/2,cy0=d.bbox[1]+d.bbox[3]/2;
    for(let ti=0;ti<tracks.length;ti++){const t=tracks[ti];if(t.matched)continue;
      const dtp=Math.min(2,Math.max(0,(nowT-(t.ts||nowT))/1000));
      const px=t.cx+(t.vx||0)*dtp,py=t.cy+(t.vy||0)*dtp;
      const pb=[px-t.bbox[2]/2,py-t.bbox[3]/2,t.bbox[2],t.bbox[3]];
      const iou=overlapFrac(pb,d.bbox);
      const dd=Math.hypot(px-cx0,py-cy0);
      if(iou>0.03||dd<gatePx)pairs.push({di,ti,sc:iou*1000-dd});
    }
  }
  pairs.sort((a,b)=>b.sc-a.sc);
  const usedD=new Set(),usedT=new Set(),assign=new Map();
  for(const p of pairs){if(usedD.has(p.di)||usedT.has(p.ti))continue;usedD.add(p.di);usedT.add(p.ti);assign.set(p.di,p.ti)}
  for(let di=0;di<ds.length;di++){
    const d=ds[di];const cx0=d.bbox[0]+d.bbox[2]/2,cy0=d.bbox[1]+d.bbox[3]/2;
    let best=assign.has(di)?tracks[assign.get(di)]:null;
    if(!best){best={id:nextId++,age:0,miss:0,speed:0,moved:0,amb:0,ambAt:0,flipCnt:0,vx:0,vy:0,still:0,ts:nowT};tracks.push(best)}
    else{
      const dt=Math.min(2,Math.max(0.05,(nowT-(best.ts||nowT))/1000));
      const sp=Math.hypot(cx0-best.cx,cy0-best.cy)/dt;
      best.speed=.6*best.speed+.4*sp;best.moved=Math.max(best.moved*Math.exp(-dt/1.5),best.speed);best.ageSec=(best.ageSec||0)+dt;
      best.still=sp<15?(best.still||0)+dt:0;
      best.vx=.6*(best.vx||0)+.4*((cx0-best.cx)/dt);best.vy=.6*(best.vy||0)+.4*((cy0-best.cy)/dt);
    }
    best.ts=nowT;best.cx=cx0;best.cy=cy0;best.bbox=d.bbox;best.cls=d.class;best.matched=true;best.miss=0;best.age++;
  }
  for(const t of tracks)if(!t.matched)t.miss++;
  tracks=tracks.filter(t=>t.miss<=6);
}
let lastDemandSent=0,demandBusy=false;
function sendDemand(){
  const now=Date.now();if(now-lastDemandSent<2000||!pin||demandBusy)return;lastDemandSent=now;demandBusy=true;
  const cur=tracks.filter(t=>t.matched);
  const mov=cur.filter(t=>t.speed>=40).length;
  const stop=cur.filter(t=>t.speed<15&&(t.ageSec||0)>2).length;
  const wait=cur.reduce((m,t)=>Math.max(m,t.still||0),0);
  admin('/api/demand?veh='+cur.length+'&mov='+mov+'&stop='+stop+'&wait='+Math.round(wait),false).then(()=>demandBusy=false).catch(()=>{demandBusy=false});
}
let cropCv=null;
function cropOf(src,b){
  if(!cropCv)cropCv=document.createElement('canvas');
  cropCv.width=cropCv.height=224;
  const px=b[2]*.15,py=b[3]*.15,x=Math.max(0,b[0]-px),y=Math.max(0,b[1]-py);
  const w=Math.min(src.width-x,b[2]+2*px),h=Math.min(src.height-y,b[3]+2*py);
  cropCv.getContext('2d').drawImage(src,x,y,Math.max(8,w),Math.max(8,h),0,0,224,224);return cropCv;
}
const ambOf=r=>r.reduce((m,x)=>/ambulance/i.test(x.className)?Math.max(m,x.probability):m,0);
async function preLoop(){
  if(document.hidden){setTimeout(preLoop,AI_MS);return}
  try{
    const snap=frameSnap;
    if(!snap||snap.fid===lastAiFid){setTimeout(preLoop,AI_MS);return}
    lastAiFid=snap.fid;
    const g=grayFull(snap.bmp);
    if(g){
      const now=Date.now();
      const dg=grayDetect(g);const sc=g.width/dg.width;
      const raw=await withTimeout(det.detect(dg,20),8000);
      updateTracks(raw.filter(d=>VEHICLES.test(d.class)&&d.score>=MIN_SCORE).map(d=>({class:d.class,score:d.score,bbox:[d.bbox[0]*sc,d.bbox[1]*sc,d.bbox[2]*sc,d.bbox[3]*sc]})));
      const cur=tracks.filter(t=>t.matched);

      
      let ov=0;const hit=new Set();
      for(let i=0;i<cur.length;i++)for(let j=i+1;j<cur.length;j++){
        const A=cur[i],B=cur[j];
        if((A.ageSec||0)<1||(B.ageSec||0)<1||Math.max(A.moved,B.moved)<MOVE_PX)continue;
        const o=overlapMin(A.bbox,B.bbox);
        const iou=overlapFrac(A.bbox,B.bbox);
        const cdist=Math.hypot(A.cx-B.cx,A.cy-B.cy);
        const pkey=A.id<B.id?A.id+'-'+B.id:B.id+'-'+A.id;
        const prevD=pairPrevDist.get(pkey);pairPrevDist.set(pkey,cdist);
        const closing=prevD!==undefined&&cdist<prevD;
        if(o>=OVERLAP&&iou>0.08&&closing&&cdist<Math.min(A.bbox[2],B.bbox[2])*1.2){hit.add(A.id);hit.add(B.id);if(o>ov)ov=o}
      }
      if(pairPrevDist.size>200){
        const alive=new Set(tracks.map(t=>t.id));
        for(const kk of [...pairPrevDist.keys()]){const parts=kk.split('-');if(!alive.has(+parts[0])||!alive.has(+parts[1]))pairPrevDist.delete(kk)}
        if(pairPrevDist.size>200)pairPrevDist.clear();
      }
      
      let flip=0;
      for(const t of cur){
        const r=t.bbox[2]/t.bbox[3];
        if(t.r0===undefined)t.r0=r;
        else if((t.ageSec||0)<1.2)t.r0+=.3*(r-t.r0);
        else if(Math.abs(r/t.r0-1)>FLIP_RATIO&&t.speed<10)t.flipCnt++;
        else t.flipCnt=Math.max(0,t.flipCnt-1);
        if(t.flipCnt>=FLIP_NEED)hit.add(t.id);
        if(t.flipCnt>flip)flip=t.flipCnt;
      }
      const evid=Math.max(ov/OVERLAP,flip/FLIP_NEED);
      const why=flip>=FLIP_NEED&&ov<OVERLAP?'AI: vehicle overturned':'AI: vehicles collided';

      
      ambIter++;let ambS=ambIter%2===0?ambOf(await withTimeout(mob.classify(g,5),8000)):0;
      cur.forEach(t=>{if(now-(t.ambAt||0)>3000)t.amb=0;else t.amb=(t.amb||0)*0.5});
      if(cur.length){
        try{
          for(let k2=0;k2<Math.min(3,cur.length);k2++){
            const t=cur[(ambCursor+k2)%cur.length];
            t.ambAt=now;t.amb=ambOf(await withTimeout(mob.classify(cropOf(g,t.bbox),5),8000));
          }
        }catch(e){console.log(e)}
        finally{ambCursor=(ambCursor+3)%cur.length}
      }
      for(const t of cur)if(t.amb>ambS)ambS=t.amb;

      sendDemand();
      overlay=cur.map(t=>({b:t.bbox,id:t.id,cls:t.cls,hit:hit.has(t.id),amb:t.amb>=AMB_TH}));
      setBar(0,ambS/AMB_TH>1?1:ambS/AMB_TH*.85,ambS>=AMB_TH);
      setBar(1,evid>1?1:evid*.85,evid>=1);
      $('aiSt').textContent='Pre-trained AI watching. Vehicles seen: '+cur.length+'.';
      decide(evid>=1,evid>.3,why,ambS>=AMB_TH);
    }
  }catch(e){console.log(e)}
  setTimeout(preLoop,AI_MS);
}


async function loadTM(src){
  cfg={win:TM_WIN,acc:TM_ACC,amb:TM_AMB};
  aiMsg('Loading AI libraries (internet needed the first time)...');
  await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow/tfjs@1.3.1/dist/tf.min.js');
  await loadScript('https://cdn.jsdelivr.net/npm/@teachablemachine/image@0.8.5/dist/teachablemachine-image.min.js');
  aiMsg('Loading model...');
  const b=src.endsWith('/')?src:src+'/';
  tm=await tmImage.load(b+'model.json',b+'metadata.json');
  labels=tm.getClassLabels();
  iAcc=labels.findIndex(l=>/accident|crash|collision/i.test(l));
  iAmb=labels.findIndex(l=>/ambulance/i.test(l));
  makeBars(labels);
  if(iAcc<0&&iAmb<0){aiMsg('Model loaded, but no class is named "accident" or "ambulance". Rename the classes in Teachable Machine.','error');return}
  aiMsg('Your model is watching the road (black and white).','running');
  tmLoop();
}
async function tmLoop(){
  if(document.hidden){setTimeout(tmLoop,AI_MS);return}
  try{
    const snap=frameSnap;
    if(!snap||snap.fid===lastTmFid){setTimeout(tmLoop,AI_MS);return}
    lastTmFid=snap.fid;
    const c=grayFrame(snap.bmp);
    if(c){
      const pr=(await withTimeout(tm.predict(c),8000)).map(x=>x.probability);
      pr.forEach((v,i)=>setBar(i,v,(i===iAcc&&v>=TH_ACC)||(i===iAmb&&v>=TH_AMB)));
      const a=iAcc>=0?pr[iAcc]:0,m=iAmb>=0?pr[iAmb]:0;
      decide(a>=TH_ACC,a>=0.3,'AI: '+(iAcc>=0?labels[iAcc]:'accident')+' '+Math.round(a*100)+'%',m>=TH_AMB);
    }
  }catch(e){console.log(e)}
  setTimeout(tmLoop,AI_MS);
}


let ocrOn=false,worker=null,seenTs={};

function findPlates(text){
  const out=new Set();
  const add=v=>{const n=String(v).toUpperCase().replace(/[^A-Z0-9]/g,'');if(/^[A-Z]{1,3}\d{1,3}[A-Z]{0,3}\d{2,5}$/.test(n))out.add(n)};
  for(const line of String(text).split('\n')){
    const toks=line.toUpperCase().match(/[A-Z0-9]+/g)||[];
    for(let i=0;i<toks.length;i++){let joined='';for(let j=i;j<Math.min(toks.length,i+5);j++){joined+=toks[j];if(joined.length>13)break;add(joined)}}
    add(line);
  }
  const sorted=[...out].sort((a,b)=>b.length-a.length);const kept=[];
  for(const c of sorted){if(!kept.some(k=>k.includes(c)))kept.push(c)}
  return kept;
}
async function startOCR(){
  try{
    $('ocrSt').textContent='Loading number reader (internet needed the first time)...';
    if(!window.Tesseract)await loadScript('https://cdn.jsdelivr.net/npm/tesseract.js@5.1.1/dist/tesseract.min.js');
    worker=await Tesseract.createWorker('eng');
    await worker.setParameters({tessedit_char_whitelist:'0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ',tessedit_pageseg_mode:'11'});
    ocrOn=true;const op=$('ocrPill');if(op){op.textContent='OCR: running';op.className='pill ok'}$('ocrSt').textContent='Reading full number plates. Keep this tab open.';ocrLoop();
  }catch(err){const op=$('ocrPill');if(op){op.textContent='OCR: error';op.className='pill bad'}$('ocrSt').textContent='Could not start the number reader (no internet?). Use "Simulate sighting" instead.'}
}
let JOINPX=4;
try{const v=parseFloat(localStorage.getItem('join'));if(v>=0&&v<=8)JOINPX=v}catch(e){}
$('join').value=JOINPX;$('jnVal').textContent=JOINPX;
$('join').oninput=e=>{JOINPX=parseFloat(e.target.value);$('jnVal').textContent=JOINPX;try{localStorage.setItem('join',JOINPX)}catch(x){}};

function joinGaps(L,w,h,r){
  const t=new Float32Array(L.length);
  for(let y=0;y<h;y++){const o=y*w;for(let x=0;x<w;x++){let m=9;for(let j=-r;j<=r;j++){let xx=x+j;xx=xx<0?0:xx>=w?w-1:xx;const v=L[o+xx];if(v<m)m=v}t[o+x]=m}}
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){let m=9;for(let j=-r;j<=r;j++){let yy=y+j;yy=yy<0?0:yy>=h?h-1:yy;const v=t[yy*w+x];if(v<m)m=v}L[y*w+x]=m}
}
let prepCv=null,invCv=null;
function prep(sx,sy,sw,sh,target,srcBmp){
  let k=Math.min(6,Math.max(1,target/Math.max(sw,sh)));
  if(sw*sh*k*k>2500000)k=Math.sqrt(2500000/(sw*sh));
  if(!prepCv)prepCv=document.createElement('canvas');const c=prepCv;c.width=Math.round(sw*k);c.height=Math.round(sh*k);
  const g=c.getContext('2d');g.imageSmoothingEnabled=true;g.imageSmoothingQuality='high';g.drawImage(srcBmp||lastBmp,sx,sy,sw,sh,0,0,c.width,c.height);
  const im=g.getImageData(0,0,c.width,c.height),d=im.data,w=c.width,h=c.height,n=w*h;
  let L=new Float32Array(n),mn=255,mx=0;
  for(let i=0;i<n;i++){const v=d[4*i]*.3+d[4*i+1]*.59+d[4*i+2]*.11;L[i]=v;if(v<mn)mn=v;if(v>mx)mx=v}
  const rng=Math.max(40,mx-mn);
  for(let i=0;i<n;i++)L[i]=(L[i]-mn)/rng*.98+.01;             
  if(JOINPX>0){const r=Math.min(14,Math.round(JOINPX*k/2));if(r>=1)joinGaps(L,w,h,r)}
  let lo=1e9,hi=-1e9;for(let i=0;i<n;i++){if(L[i]<lo)lo=L[i];if(L[i]>hi)hi=L[i]}
  const r2=Math.max(.05,hi-lo);
  for(let i=0;i<n;i++){let v=(L[i]-lo)/r2*255;v=v<128?v*.8:255-(255-v)*.8;d[4*i]=d[4*i+1]=d[4*i+2]=v;d[4*i+3]=255}
  g.putImageData(im,0,0);return c;
}
function invertCanvas(c){
  if(!invCv)invCv=document.createElement('canvas');const o=invCv;o.width=c.width;o.height=c.height;const g=o.getContext('2d');g.drawImage(c,0,0);
  const im=g.getImageData(0,0,o.width,o.height),d=im.data;
  for(let i=0;i<d.length;i+=4){d[i]=d[i+1]=d[i+2]=255-d[i]}
  g.putImageData(im,0,0);return o;
}
function ocrRects(W,H){
  if(W===undefined){W=lastBmp.width;H=lastBmp.height}
  const r=[];
  if(zone)return [[zone[0]*W,zone[1]*H,zone[2]*W,zone[3]*H,1100]];     
  for(const o of overlay.slice(0,4)){
    const px=o.b[2]*.2,py=o.b[3]*.2,x=Math.max(0,o.b[0]-px),y=Math.max(0,o.b[1]-py);
    r.push([x,y,Math.min(W-x,o.b[2]+2*px),Math.min(H-y,o.b[3]+2*py),700]);
  }
  if(!r.length){
    const th=H*.55;
    for(const fy of [0,1])r.push([0,fy*(H-th),W,th,1200]);
  }
  return r;
}
let reads=[],psm='11';
function trusted(n,frameId){
  const t=Date.now();reads.push({n,t,f:frameId});
  while(reads.length&&t-reads[0].t>15000)reads.shift();
  const frames=new Set(reads.filter(r=>r.n===n).map(r=>r.f));
  return frames.size>=READ_VOTES;
}
let ocrFrame=0,ocrFailStreak=0;
async function ocrLoop(){
  if(!ocrOn)return;
  try{
    const snap=frameSnap;
    if(snap&&snap.fid!==lastOcrFid&&!document.hidden){
      lastOcrFid=snap.fid;ocrSnapBmp=snap.bmp;
      const want=zone?'7':'11';
      if(want!==psm){await worker.setParameters({tessedit_pageseg_mode:want});psm=want}
      const fid=snap.fid;
      const candidates=new Set();
      for(const r of ocrRects(snap.bmp.width,snap.bmp.height)){
        if(!ocrOn)break;
        if(r[2]<8||r[3]<8)continue;
        let found=[];
        const base=prep(r[0],r[1],r[2],r[3],r[4],snap.bmp);
        for(const inv of [false,true]){
          const c=inv?invertCanvas(base):base;
          const res=await withTimeout(worker.recognize(c),15000);
          const hasWords=Array.isArray(res.data.words)&&res.data.words.length>0;
          const words=hasWords?res.data.words.filter(w=>w.confidence!=null&&w.confidence>=40).map(w=>w.text).join(' '):'';
          found=findPlates(hasWords?words:res.data.text);
          if(found.length)break;
        }
        for(const n of found)candidates.add(n);
      }
      for(const n of candidates){
        const t=Date.now();
        if(!trusted(n,fid))continue;
        if(!seenTs[n]||t-seenTs[n]>10000){seenTs[n]=t;admin('/api/plate?n='+encodeURIComponent(n),false).catch(()=>{})}
      }
    }
  ocrSnapBmp=null;ocrFailStreak=0;
  }catch(e){ocrSnapBmp=null;console.log(e);ocrFailStreak++;if(ocrFailStreak>20){ocrOn=false;const op=$('ocrPill');if(op){op.textContent='OCR: error';op.className='pill bad'}$('ocrSt').textContent='Number reader stopped after repeated errors — reload the page.';return;}}
  setTimeout(ocrLoop,Math.min(5000,100*Math.pow(2,Math.min(5,ocrFailStreak))));
}

setInterval(poll,800);poll();frame();startAI();startOCR();   
</script></body></html>
)rawliteral";
