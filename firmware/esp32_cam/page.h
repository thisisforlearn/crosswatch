#pragma once



const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="description" content="CrossWatch traffic junction dashboard: live camera, signal state, accident and ambulance alerts, plate watch.">
<title>CrossWatch</title>
<style>
/* Hallmark · v2.0.0 · Grid (by request) · genre: modern-minimal · scope: app · theme: Grid · redesign: full */
/* Critique: the old dashboard spread equal-weight dark cards; Grid makes the signal state and alerts the loudest thing on white paper, with black rules doing the grouping. */
/* waive 24b: dense operator dashboard keeps its compact 4/8/12 rhythm · waive 29: none used */
:root{
  --paper:#f6f6f3; --paper-2:#ffffff; --ink:#121212; --ink-2:#2e2e2c;
  --muted:#63635e; --rule:#121212; --rule-soft:#d6d6cf;
  --red:#d4071a; --red-ink:#ffffff; --green:#0a6b38;
  --lamp-green:#1fbf6b;
  --font:"Helvetica Neue",Helvetica,Arial,sans-serif;
  --sp-1:4px; --sp-2:8px; --sp-3:12px; --sp-4:16px; --sp-5:24px; --sp-6:32px; --sp-7:48px;
  --bw:2px; --bw-thin:1px;
}
html{overflow-x:clip}
body{overflow-x:clip;margin:0;background:var(--paper);color:var(--ink);font:16px/1.5 var(--font)}
*{box-sizing:border-box}
::selection{background:var(--ink);color:var(--paper-2)}
h1,h2,h3{margin:0;text-wrap:balance;overflow-wrap:break-word;min-width:0}
p{margin:0;text-wrap:pretty}
button{font:inherit;cursor:pointer;border-radius:0}
button:focus-visible,input:focus-visible,a:focus-visible,iframe:focus-visible{outline:3px solid var(--red);outline-offset:2px}
.btn{background:var(--ink);color:var(--paper-2);border:var(--bw) solid var(--ink);padding:10px 18px;font-weight:700;font-size:14px}
.btn:hover{background:var(--red);border-color:var(--red)}
.btn:active{transform:translateY(1px)}
.btn:disabled{opacity:.55;cursor:not-allowed;background:var(--paper-2);border-color:var(--rule-soft);color:var(--ink-2)}
.btn.ghost{background:transparent;color:var(--ink)}
.btn.ghost:hover{background:var(--ink);color:var(--paper-2);border-color:var(--ink)}
.btn.inv{background:var(--paper-2);color:var(--ink);border-color:var(--paper-2)}
.btn.inv:hover{background:var(--red);color:var(--red-ink);border-color:var(--red)}
.btn.ghost.inv{background:transparent;color:var(--paper-2);border-color:var(--paper-2)}
.btn.ghost.inv:hover{background:var(--paper-2);color:var(--ink)}
input[type=text],input[type=password]{font:inherit;background:var(--paper-2);color:var(--ink);border:var(--bw) solid var(--ink);padding:10px 12px;min-width:0}
.mast{display:flex;justify-content:space-between;align-items:flex-end;gap:var(--sp-5);flex-wrap:wrap;padding:var(--sp-5) var(--sp-5) var(--sp-4);border-bottom:var(--bw) solid var(--rule);max-width:1440px;margin:0 auto}
.wordmark{font-size:28px;font-weight:800;letter-spacing:-.03em;line-height:1}
.sub{color:var(--muted);font-size:14px;margin-top:var(--sp-1)}
.mast-side{display:flex;gap:var(--sp-2);align-items:center;flex-wrap:wrap}
.pill{font-size:13px;color:var(--muted);border:var(--bw-thin) solid var(--rule-soft);padding:4px 10px;background:var(--paper-2)}
.pill.ok{color:var(--green);border-color:var(--green)}
.pill.bad{color:var(--red);border-color:var(--red)}
main{max-width:1440px;margin:0 auto;padding:0 var(--sp-5) var(--sp-7)}
.ban{display:none;gap:var(--sp-4);align-items:center;justify-content:space-between;flex-wrap:wrap;font-size:18px;font-weight:700;padding:var(--sp-3) var(--sp-4);margin-top:var(--sp-4);border:var(--bw) solid var(--ink)}
.ban.show{display:flex}
.ban-acc{background:var(--red);color:var(--red-ink);border-color:var(--red)}
.ban-stl{background:var(--ink);color:var(--paper-2)}
.ban-vio{background:var(--paper-2);color:var(--ink);border-color:var(--red)}
.ban-amb{background:var(--paper-2);color:var(--ink);border-color:var(--green)}
.ban-actions{display:flex;gap:var(--sp-2);align-items:center;flex-wrap:wrap}
.ban img{height:64px;border:var(--bw) solid currentColor}
.layout{display:grid;grid-template-columns:minmax(0,7fr) minmax(0,5fr);gap:0;margin-top:var(--sp-5)}
@media(max-width:960px){.layout{grid-template-columns:minmax(0,1fr)}}
.col{display:grid;align-content:start}
.col-a{border-right:var(--bw) solid var(--rule);padding-right:var(--sp-5)}
.col-b{padding-left:var(--sp-5)}
@media(max-width:960px){.col-a{border-right:0;padding-right:0}.col-b{padding-left:0;order:-1}}
.panel{padding:var(--sp-4) 0 var(--sp-5);border-bottom:var(--bw-thin) solid var(--rule-soft)}
.panel:last-child{border-bottom:0}
.panel h2{font-size:15px;font-weight:800;text-transform:none;border-top:0;margin-bottom:var(--sp-3)}
.panel-signal h2{font-size:15px}
.signal{display:flex;gap:var(--sp-5);align-items:center}
.head{display:flex;flex-direction:column;gap:var(--sp-2);background:var(--paper-2);border:var(--bw) solid var(--ink);padding:var(--sp-2)}
.lamp{width:44px;height:44px;border-radius:50%;background:var(--paper-2);border:var(--bw) solid var(--ink)}
.lamp.r.on{background:var(--red)}
.lamp.g.on{background:var(--lamp-green)}
.lamp.blink{animation:lampblink 1s steps(1) infinite}
@keyframes lampblink{50%{background:var(--paper-2)}}
.sigtxt{font-size:clamp(28px,4vw,56px);font-weight:800;letter-spacing:-.04em;line-height:1.02;text-transform:uppercase;overflow-wrap:anywhere}
.sigsub{color:var(--muted);font-size:13px;margin-top:var(--sp-1)}
.hint{color:var(--muted);font-size:13px}
canvas#cv{width:100%;height:auto;display:block;background:var(--ink);border:var(--bw) solid var(--ink)}
.row{display:flex;gap:var(--sp-2);flex-wrap:wrap;margin-top:var(--sp-3);align-items:center}
.ai{display:grid;grid-template-columns:minmax(0,1fr) 2fr 44px;gap:var(--sp-1) var(--sp-2);align-items:center;font-size:13px;margin-top:var(--sp-2)}
.ai .b{height:10px;background:var(--paper-2);border:var(--bw-thin) solid var(--ink);overflow:hidden}
.ai .b i{display:block;height:100%;width:100%;background:var(--ink);transform:scaleX(0);transform-origin:left;transition:transform .18s linear}
.ai .b i.hot{background:var(--red)}
.ai .v{text-align:right;font-variant-numeric:tabular-nums;color:var(--muted)}
dl.kv{display:grid;grid-template-columns:1fr auto;gap:var(--sp-1) var(--sp-3);margin:0;font-size:14px}
dl.kv dt{color:var(--muted)}
dl.kv dd{margin:0;font-weight:700;text-align:right;font-variant-numeric:tabular-nums}
#log{max-height:240px;overflow:auto;font-size:14px}
#log div{padding:6px 0;border-bottom:var(--bw-thin) solid var(--rule-soft)}
#log b{color:var(--ink);font-weight:800;margin-right:var(--sp-2);font-variant-numeric:tabular-nums}
.chips{display:flex;flex-wrap:wrap;gap:var(--sp-1);margin-top:var(--sp-2)}
.chip{display:inline-flex;align-items:center;gap:var(--sp-1);background:var(--paper-2);border:var(--bw-thin) solid var(--ink);padding:2px 4px 2px 8px;font-weight:700;font-variant-numeric:tabular-nums}
.chip.rg{border-color:var(--green);color:var(--green)}
.chip.pc{border-color:var(--ink)}
.chip button{padding:0 6px;background:transparent;color:var(--muted);font-size:15px;border:0}
.seen{display:flex;gap:var(--sp-1);flex-wrap:wrap;margin-top:var(--sp-2)}
.seen span{font-variant-numeric:tabular-nums;padding:2px 8px;background:var(--paper-2);border:var(--bw-thin) solid var(--ink)}
.seen span.s{background:var(--red);color:var(--red-ink);border-color:var(--red)}
.seen span.u{border-color:var(--red)}
.seen span.n{border-style:dotted;border-color:var(--red)}
#toast{position:fixed;left:50%;bottom:24px;transform:translateX(-50%);background:var(--ink);color:var(--paper-2);border:var(--bw) solid var(--ink);padding:10px 18px;opacity:0;pointer-events:none;transition:opacity .2s;font-weight:700}
#toast.show{opacity:1}
iframe#locMap{width:100%;height:240px;border:var(--bw) solid var(--ink);margin-top:var(--sp-2);display:none}
a{color:var(--ink)}
label{font-size:14px;color:var(--ink-2)}
input[type=range]{accent-color:var(--ink);width:100%}
@media(prefers-reduced-motion:reduce){
  .lamp.blink{animation:none;background:var(--red)}
  .ai .b i{transition:none}
  #toast{transition:none}
  .btn:active{transform:none}
}
</style></head><body>
<header class="mast">
  <div class="mast-brand">
    <h1 class="wordmark">CrossWatch</h1>
    <p class="sub">Accident, ambulance and plate watch</p>
  </div>
  <div class="mast-side">
    <span id="conn" class="pill">connecting</span>
    <span id="ctl" class="pill">signal controller: ?</span>
    <span id="aiPill" class="pill">AI: loading</span>
    <span id="ocrPill" class="pill">OCR: loading</span>
    <input type="password" id="inPin" placeholder="Admin PIN" autocomplete="current-password" aria-label="Admin PIN" style="width:130px">
    <button id="bUnlock" class="btn ghost" type="button">Unlock</button>
    <button id="bSnd" class="btn ghost" type="button" aria-pressed="true">Browser alerts on</button>
  </div>
</header>

<main>
  <section id="banAcc" class="ban ban-acc" role="alert"><span id="accTxt"></span><span class="ban-actions"><img id="evi" alt="No evidence photo yet" width="96" height="64" src="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7"><span id="eviSt" class="hint"></span><button id="bDl" class="btn ghost inv" type="button">Download evidence</button><button id="bRes" class="btn inv" type="button">Mark resolved</button></span></section>
  <section id="banStl" class="ban ban-stl" role="alert"><span id="stlTxt"></span><button id="bAck" class="btn inv" type="button">Dismiss</button></section>
  <section id="banVio" class="ban ban-vio" role="alert"><span id="vioTxt"></span><button id="bAckV" class="btn ghost" type="button">Dismiss</button></section>
  <section id="banAmb" class="ban ban-amb" role="alert"><span>Ambulance detected: green corridor is open</span></section>
  <section id="banAi" class="ban ban-acc" role="alert"><span id="aiBanTxt"></span><button id="bAckAi" class="btn inv" type="button">Dismiss</button></section>

  <div class="layout">
    <div class="col col-a">
      <div class="panel">
        <h2>Live camera</h2>
        <canvas id="cv" width="640" height="480" aria-label="Live camera picture"></canvas>
        <div class="row">
          <button id="bTA" class="btn ghost" type="button">Test accident</button>
          <button id="bTM" class="btn ghost" type="button">Test ambulance</button>
          <button id="bMute" class="btn ghost" type="button" aria-pressed="false">Mute device buzzer</button>
        </div>
      </div>
      <div class="panel" id="clipP" style="display:none">
        <h2>Collision clip</h2>
        <canvas id="clipCv" width="640" height="480" aria-label="Collision clip playback"></canvas>
        <p class="hint" id="clipHint"></p>
      </div>
      <div class="panel">
        <h2>Traffic light location</h2>
        <div id="locName" style="font-size:20px;font-weight:800">Not set yet</div>
        <iframe id="locMap" title="Map of the traffic light" loading="lazy" style="display:none"></iframe>
        <p class="hint" style="margin-top:8px"><a id="locLink" href="#" target="_blank" rel="noopener" style="display:none">Open in Google Maps</a></p>
        <div class="row">
          <input type="text" id="inLocN" placeholder="Name, e.g. MG Road junction" style="flex:1 1 160px">
          <input type="text" id="inLocC" placeholder="Latitude, longitude" style="flex:1 1 200px">
          <button id="bLoc" class="btn" type="button">Save location</button>
          <button id="bLocClear" class="btn ghost" type="button">Clear</button>
        </div>
        <p class="hint" style="margin-top:8px">In Google Maps, right-click the spot and click the numbers to copy them. The map needs internet.</p>
      </div>
      <div class="panel">
        <h2>Recent events</h2>
        <div class="row" style="margin:0 0 8px"><button id="bCsv" class="btn ghost" type="button" disabled>Export log (CSV)</button></div>
        <div id="log"><div class="hint">No events yet.</div></div>
      </div>
    </div>

    <div class="col col-b">
      <div class="panel panel-signal">
        <h2>Traffic signal</h2>
        <div class="signal">
          <div class="head"><div id="lR" class="lamp r"></div><div id="lG" class="lamp g"></div></div>
          <div><div class="sigtxt" id="sigTxt">NO DATA</div><div class="sigsub" id="sigSub"></div></div>
        </div>
      </div>

      <div class="panel">
        <h2>Signal timings</h2>
        <div class="row" style="margin-top:0">
          <label>Green (s) <input type="text" id="inSetG" inputmode="numeric" style="width:72px"></label>
          <label>Red (s) <input type="text" id="inSetR" inputmode="numeric" style="width:72px"></label>
          <button id="bSet" class="btn" type="button">Save timings</button>
        </div>
        <p class="hint" id="setMsg" style="margin-top:8px">Base cycle. Actual lengths adapt to traffic demand from the pre-trained AI; Teachable Machine mode uses the base cycle.</p>
      </div>

      <div class="panel">
        <h2>AI detector</h2>
        <div class="hint" id="aiSt">Starting…</div>
        <div class="ai" id="aiBars"></div>
        <div class="row"><input type="text" id="inM" placeholder="Own Teachable Machine model link" style="flex:1"><button id="bLoadU" class="btn ghost" type="button">Use it</button><button id="bPre" class="btn ghost" type="button">Pre-trained</button></div>
        <div class="row"><input type="text" id="inL" placeholder="class name, e.g. accident" style="flex:1"><button id="bSave" class="btn ghost" type="button">Save photo</button><button id="bBurst" class="btn ghost" type="button">Save 10</button></div>
        <p class="hint" style="margin-top:8px">Saves 224x224 black-and-white photos to this PC, only needed if you train your own model.</p>
      </div>

      <div class="panel">
        <h2>Totals</h2>
        <dl class="kv">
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
        <p class="hint" id="ocrSt">Starting…</p>
        <div class="seen" id="seen"></div>
        <div class="row"><button id="bZone" class="btn ghost" type="button" aria-pressed="false">Set plate zone</button><button id="bZoneX" class="btn ghost" type="button">Clear zone</button><button id="bOcr" class="btn ghost" type="button" aria-pressed="true">Turn reader off</button></div>
        <label style="display:block;margin-top:8px">Join broken digits: <b id="jnVal">4</b><input type="range" id="join" min="0" max="8" step="1" value="4" aria-label="Join broken digits"></label>
        <p class="hint" id="zoneHint">Drag a box on the live picture where plates pass. The reader then enlarges and sharpens only that part, which helps with a blurry camera.</p>
        <div class="row"><input type="text" id="inT" inputmode="text" placeholder="Test plate, e.g. RJ14AB1234" style="flex:1"><button id="bSim" class="btn ghost" type="button">Simulate sighting</button></div>
      </div>
    </div>
  </div>
</main>
<div id="toast" role="status" aria-live="polite"></div>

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
let pin=(function(){try{return sessionStorage.getItem('pin')}catch(e){return ''}})()||'',pinGen=0,inGDirty=false,inRDirty=false,locNDirty=false,locCDirty=false,S=null,lastAcc=-1,lastSeenKey='',lastLogKey='',lastStl=-1,lastVio=-1,lastLists='',lastLoc='',lastClipAcc=-1,lastBmp=null,snd=true,ac=null;
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
let toastTo=null;
function toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');clearTimeout(toastTo);toastTo=setTimeout(()=>t.classList.remove('show'),2200)}
const timers={};
function later(name,fn,ms){clearTimeout(timers[name]);timers[name]=setTimeout(()=>{delete timers[name];fn()},ms)}
function clearTimers(){for(const k in timers){clearTimeout(timers[k]);delete timers[k]}}
function beep(f,d){if(!snd)return;try{ac=ac||new(window.AudioContext||window.webkitAudioContext)();if(ac.state==='suspended')ac.resume();const o=ac.createOscillator(),g=ac.createGain();o.type='square';o.frequency.value=f;g.gain.value=.07;o.connect(g);g.connect(ac.destination);o.start();o.stop(ac.currentTime+d)}catch(e){}}
let sirenTimers=[];function siren(){if(!snd)return;sirenTimers.forEach(clearTimeout);sirenTimers=[];for(let i=0;i<8;i++)sirenTimers.push(setTimeout(()=>beep(i%2?660:900,.22),i*280))}
document.addEventListener('click',()=>{try{ac=ac||new(window.AudioContext||window.webkitAudioContext)();if(ac.state==='suspended')ac.resume()}catch(e){}});

async function fetchTimeout(url,opts,ms){
  const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),ms||5000);
  try{const r=await fetch(url,{...(opts||{}),signal:ctl.signal});const text=await r.text();return {status:r.status,ok:r.ok,text};}
  catch(e){if(e&&(e.name==='AbortError'||e.code===20))throw new Error('No response from camera (timeout)');throw e}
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
let evidenceSeq=0,evidBusy=false,evidForId=-1;
async function fetchEvidence(forId){
  if(forId!==undefined&&forId===evidForId)return false;
  if(evidBusy)return false;
  evidBusy=true;if(forId!==undefined)evidForId=forId;
  const seq=++evidenceSeq;
  const img=$('evi'),st=$('eviSt');
  const stale=()=>seq!==evidenceSeq||(forId!==undefined&&forId!==lastAcc);
  const dropLoading=()=>{img.alt='Evidence photo';if(st)st.textContent=''};
  try{
    img.alt='Evidence photo loading';if(st)st.textContent='loading…';
    let blob=null;
    for(let attempt=0;attempt<2;attempt++){
      const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),6000);
      try{
        const r=await fetch('/evidence.jpg',{cache:'no-store',headers:authHdr(),signal:ctl.signal});
        if(!r.ok){const err=new Error('http '+r.status);err.status=r.status;throw err}
        blob=await r.blob();
        break;
      }catch(e){
        const transient=e&&(e.name==='AbortError'||e.name==='TypeError'||(e.status>=500));
        if(attempt||!transient)throw e;
        await new Promise(r=>setTimeout(r,400));
      }finally{clearTimeout(to)}
    }
    if(stale()){dropLoading();return false}
    if(!blob||!blob.size)throw new Error('empty');
    const url=URL.createObjectURL(blob);
    const old=img.src;
    img.src=url;
    img.alt='Evidence photo for accident '+(forId===undefined?'':forId);
    if(st)st.textContent='';
    if(old&&old.startsWith('blob:'))URL.revokeObjectURL(old);
    return true;
  }catch(e){
    if(seq===evidenceSeq&&(forId===undefined||forId===lastAcc)){img.alt='Evidence photo unavailable';if(st)st.textContent='evidence unavailable'}
    else dropLoading();
    // Auth and not-found failures will not fix themselves by retrying, so keep
    // the "already tried" marker; transient failures may retry on a later poll.
    if(!(e&&(e.status===401||e.status===403||e.status===404)))evidForId=-1;
    return false;
  }
  finally{evidBusy=false}
}
const act=(p,m)=>admin(p,true).then(t=>{if(m)toast(m);setTimeout(poll,150);return t}).catch(e=>{if(e.message!=='pin'&&e.message!=='nopin')toast(e.message&&e.message!=='request failed'?e.message:'Failed — check camera connection')});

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
    const accWhy=String(s.accWhy||'').replace(/^AI:\s*/i,'');
    $('accTxt').textContent='Accident detected: '+accWhy+' ('+s.accAgo+' s ago)';
    if(s.accId!==lastAcc){lastAcc=s.accId;fetchEvidence(s.accId);siren();if(snd&&navigator.vibrate)navigator.vibrate([300,150,300,150,600])}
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
  $('bMute').textContent=s.mute?'Unmute device buzzer':'Mute device buzzer';
  $('bMute').setAttribute('aria-pressed',String(!!s.mute));

  const hasReg=!!(s.reg&&String(s.reg).trim()),hasPuc=!!(s.puc&&String(s.puc).trim());
  // While a list is empty every car would be flagged, so hide that flag; the
  // list hints in LISTS say so until an entry is added.
  const maskFlags=f=>(f&1)|(hasReg?f&2:0)|(hasPuc?f&4:0);
  const seenArr=Array.isArray(s.seen)?s.seen:[];
  const vioRec=seenArr.find(p=>normP(p[0])===normP(s.vioPlate||''));
  const vioFlags=vioRec?maskFlags(vioRec[1]):((hasReg||hasPuc)?1:0);
  const vio=!!s.vio&&vioFlags!==0;
  $('banVio').classList.toggle('show',vio);
  if(vio){$('vioTxt').textContent=s.vioMsg+': '+s.vioPlate;
    if(s.vioId!==lastVio){lastVio=s.vioId;if(snd)[0,1].forEach(i=>setTimeout(()=>beep(380,.45),i*600))}}
  $('sVio').textContent=s.nVio;
  renderLists(s);
  renderLoc(s);
  if(acc&&s.accId!==lastClipAcc){lastClipAcc=s.accId;stopClip();postRoll=CLIP_POST;clipGen++}
  const _sk=JSON.stringify([hasReg,hasPuc,s.seen||[]]);if(_sk!==lastSeenKey){lastSeenKey=_sk;$('seen').innerHTML=seenArr.map(p=>{const f=maskFlags(p[1]),t=[];if(f&1)t.push('stolen');if(f&2)t.push('unregistered');if(f&4)t.push('no pollution cert');
    return '<span class="'+(f&1?'s':(f&2?'u':(f&4?'n':'')))+'">'+esc(p[0])+(t.length?' - '+t.join(', '):' - ok')+'</span>'}).join('');}
  const _lk=JSON.stringify(s.ev||[]);if(_lk!==lastLogKey){lastLogKey=_lk;$('log').innerHTML=(Array.isArray(s.ev)?s.ev:[]).map(e=>'<div><b>'+esc(e[0])+'</b>'+esc(e[1])+'</div>').join('')||'<div class="hint">No events yet.</div>';}
  $('bCsv').disabled=!(Array.isArray(s.ev)&&s.ev.length);
  startOCR();
}


const cv=$('cv'),cx=cv.getContext('2d');
let overlay=[],zone=null,drag=null,zoneMode=false;
try{zone=JSON.parse(localStorage.getItem('zone')||'null')}catch(e){}
const zoneAr=Array.isArray(zone)&&zone.length===4?zone[2]*cv.width/Math.max(1,zone[3]*cv.height):0;
if(zone&&!(Array.isArray(zone)&&zone.length===4&&zone.every(v=>Number.isFinite(v))&&zone[0]>=0&&zone[1]>=0&&zone[2]>0.02&&zone[3]>0.02&&zone[0]+zone[2]<=1.01&&zone[1]+zone[3]<=1.01&&zoneAr>=0.2&&zoneAr<=10))zone=null;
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
  if(!drag||e.pointerId!==drag.id)return;const d=drag;drag=null;zoneMode=false;cv.style.cursor='';cv.style.touchAction='';$('bZone').textContent='Set plate zone';$('bZone').setAttribute('aria-pressed','false');
  if(d[2]<.03||d[3]<.03){toast('Zone too small, drag a bigger box');draw();return}
  const ar=(d[2]*cv.width)/Math.max(1,d[3]*cv.height);
  if(ar<0.2||ar>10){toast('That box is too '+(ar<0.2?'tall':'wide')+' for a plate: drag around just the plate');draw();return}
  zone=[d[0],d[1],d[2],d[3]];try{localStorage.setItem('zone',JSON.stringify(zone))}catch(x){}
  toast('Plate zone saved');draw();startOCR();
});
const cancelDrag=e=>{if(!drag||(e&&e.pointerId!==undefined&&e.pointerId!==drag.id))return;drag=null;zoneMode=false;cv.style.cursor='';cv.style.touchAction='';$('bZone').textContent='Set plate zone';$('bZone').setAttribute('aria-pressed','false');draw()};
cv.addEventListener('pointercancel',cancelDrag);
cv.addEventListener('lostpointercapture',cancelDrag);
let camFrameId=0;
// Bitmap pins are per owner, not single globals: concurrent loop invocations
// can hold the same frame, so closing it when the first one unpins would break
// the others. Count the owners pinning each bitmap.
const bmpPins=new Map(); // bitmap -> number of owners pinning it
function pinBmp(b){if(b)bmpPins.set(b,(bmpPins.get(b)||0)+1);return b}
function unpinBmp(b){const n=bmpPins.get(b);if(!n)return;if(n>1)bmpPins.set(b,n-1);else bmpPins.delete(b)}
function releaseBmp(b){
  if(!b)return;
  if(b===lastBmp||bmpPins.has(b))return;
  if(encPins.has(b))return;
  try{b.close()}catch(e){}
}
let frameBusy=false;
async function frame(){
  if(frameBusy)return;
  frameBusy=true;
  try{
    if(!document.hidden&&stateOk){
      const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),2500);
      try{
        const r=await fetch('/capture?'+Date.now(),{cache:'no-store',headers:authHdr(),signal:ctl.signal});
        if(r.ok){const blob=await r.blob();const old=lastBmp;lastBmp=await createImageBitmap(blob);camFrameId++;frameSnap={bmp:lastBmp,fid:camFrameId};releaseBmp(old);draw();recordClip();}
      }catch(e){}finally{clearTimeout(to)}
    }
  }finally{
    frameBusy=false;
    if(!document.hidden)later('frame',frame,90);
  }
}


$('bSnd').onclick=()=>{snd=!snd;if(!snd){sirenTimers.forEach(clearTimeout);sirenTimers=[]}$('bSnd').textContent='Browser alerts '+(snd?'on':'off');$('bSnd').setAttribute('aria-pressed',String(snd))};
$('bUnlock').onclick=()=>{const v=($('inPin').value||'').trim();if(!v){toast('Enter the admin PIN');return}setPin(v);evidForId=-1;$('inPin').value='';toast('PIN set, checking…');poll()};
$('inPin').addEventListener('keydown',e=>{if(e.key==='Enter')$('bUnlock').click()});
$('bAckAi').onclick=()=>{clearTimeout(aiBanTo);$('banAi').classList.remove('show')};
$('bTA').onclick=()=>act('/api/sim?type=accident','Test accident sent');
$('bTM').onclick=()=>act('/api/sim?type=ambulance','Test ambulance sent (15 s)');
$('bRes').onclick=()=>act('/api/resolve?type=acc','Resolved').then(t=>{if(t==='ok'){evidForId=-1;evidenceSeq++}});
$('bAck').onclick=()=>act('/api/resolve?type=stl','Dismissed');
$('bMute').onclick=()=>act('/api/mute?v='+(S&&S.mute?0:1));
$('inSetG').addEventListener('input',()=>inGDirty=true);$('inSetR').addEventListener('input',()=>inRDirty=true);
$('bSet').onclick=()=>{if(!S||!S.set){toast('Wait for camera data first');return}const g=parseInt($('inSetG').value),r=parseInt($('inSetR').value);if(!(g>=3&&g<=120&&r>=3&&r<=120)){toast('Enter 3-120 seconds');return}act('/api/settings?g='+(g*1000)+'&r='+(r*1000)+'&acap='+S.set.acap,'Timings saved').then(t=>{if(t==='ok'){inGDirty=false;inRDirty=false}})};
$('bLocClear').onclick=()=>{
  $('locMap').style.display='none';$('locLink').style.display='none';$('locName').textContent='Not set yet';lastLoc='none';
  act('/api/loc?clear=1','Location cleared').then(t=>{if(t==='ok'){$('inLocN').value='';$('inLocC').value='';locNDirty=false;locCDirty=false}});
};
$('bDl').onclick=async()=>{const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),6000);try{const r=await fetch('/evidence.jpg',{cache:'no-store',headers:authHdr(),signal:ctl.signal});if(!r.ok){toast('No evidence photo');return}const blob=await r.blob();const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='crosswatch-evidence.jpg';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),3000);}catch(e){toast('Download failed')}finally{clearTimeout(to)}};
$('bCsv').onclick=()=>{const rows=(S&&S.ev)?S.ev.slice().reverse().map(e=>'"'+String(e[0]).replace(/"/g,'""')+'","'+String(e[1]).replace(/"/g,'""')+'"').join('\n'):'';const a=document.createElement('a');a.href=URL.createObjectURL(new Blob(['time,event\n'+rows],{type:'text/csv'}));a.download='crosswatch-log.csv';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),3000)};
$('bAckV').onclick=()=>act('/api/resolve?type=vio','Dismissed');
$('bZone').onclick=()=>{zoneMode=!zoneMode;cv.style.cursor=zoneMode?'crosshair':'';cv.style.touchAction=zoneMode?'none':'';$('bZone').textContent=zoneMode?'Drag on the picture...':'Set plate zone';$('bZone').setAttribute('aria-pressed',String(zoneMode))};
$('bZoneX').onclick=()=>{zone=null;zoneMode=false;cv.style.cursor='';cv.style.touchAction='';$('bZone').textContent='Set plate zone';$('bZone').setAttribute('aria-pressed','false');try{localStorage.removeItem('zone')}catch(e){}toast('Plate zone cleared');draw()};
$('bOcr').onclick=()=>{
  ocrEnabled=!ocrEnabled;
  if(!ocrEnabled){ocrOn=false;setOcrUi();$('ocrSt').textContent='Number reader off.'}
  else{setOcrUi();startOCR()}
};
const normP=v=>String(v).toUpperCase().replace(/[^A-Z0-9]/g,'');
const LISTS=[['stolen','Stolen vehicles','Add stolen: full plate','chip','No stolen vehicles listed yet.'],
             ['reg','Registered vehicles','Add registered: full plate','chip rg','No registered vehicles yet: unregistered flags are hidden until you add one.'],
             ['puc','Pollution-certified vehicles','Add pollution-certified: full plate','chip pc','No pollution certificates yet: no-certificate flags are hidden until you add one.']];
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
  try{await admin('/api/plate?n='+v,true);await new Promise(r=>setTimeout(r,600));await admin('/api/plate?n='+v,true);toast('Sighting sent: '+v);setTimeout(poll,200)}catch(e){}
};


const CLIP_N=36, CLIP_POST=10, CLIP_LOOPS=3;
let ring=[],postRoll=0,clipFrames=null,clipRun=0,clipDecoded=null,clipEncChain=Promise.resolve(),clipGen=0;
const encCv=document.createElement('canvas'),encCx=encCv.getContext('2d'),encPins=new Set();
function stopClip(id){
  if(id!==undefined&&id!==clipRun)return;
  clipRun++;
  clearTimeout(timers.clip);delete timers.clip;
  releaseBmp(clipDecoded);clipDecoded=null;
  clipFrames=null;postRoll=0;
  const h=$('clipHint');if(h)h.textContent='Collision clip finished';
}
function recordClip(){
  const b=lastBmp;if(!b)return;
  const t=Date.now(),end=postRoll>0&&--postRoll===0;
  const gen=clipGen;   // a newer accident recording must not be wiped by this encode chain
  encPins.add(b);
  clipEncChain=clipEncChain.then(async()=>{
    let blob=null;
    try{
      if(encCv.width!==b.width)encCv.width=b.width;
      if(encCv.height!==b.height)encCv.height=b.height;
      encCx.drawImage(b,0,0);
      blob=await new Promise(res=>encCv.toBlob(res,'image/jpeg',.55));
    }catch(e){}
    if(gen===clipGen&&blob){ring.push({blob,t});while(ring.length>CLIP_N+CLIP_POST)ring.shift();}
    encPins.delete(b);releaseBmp(b);
    if(end&&gen===clipGen){clipGen++;clipFrames=ring;ring=[];if(clipFrames.length)playClip();}
  }).catch(()=>{});
}
async function playClip(){
  if(!clipFrames||!clipFrames.length)return;
  const id=++clipRun,cc=$('clipCv'),g=cc.getContext('2d'),f=clipFrames;
  $('clipP').style.display='block';
  $('clipHint').textContent='Last collision: '+f.length+' pictures, playing';
  let k=0,loops=0;
  const step=async()=>{
    if(id!==clipRun)return;
    if(document.hidden||$('clipP').style.display==='none'){stopClip();return}
    const fr=f[k];
    try{
      const bmp=await createImageBitmap(fr.blob);
      if(id!==clipRun){releaseBmp(bmp);return}
      releaseBmp(clipDecoded);clipDecoded=bmp;
      cc.width=bmp.width;cc.height=bmp.height;g.drawImage(bmp,0,0);
    }catch(e){}
    const dt=k+1<f.length?Math.min(400,Math.max(60,f[k+1].t-fr.t)):900;
    k++;
    if(k>=f.length){k=0;loops++;}
    if(loops>=CLIP_LOOPS){later('clip',()=>stopClip(id),dt);return}
    later('clip',step,dt);
  };
  step();
}


function renderLoc(s){
  const L=s.loc,key=L?L.n+'|'+L.lat+'|'+L.lon:'none';
  if(key===lastLoc)return;lastLoc=key;
  if(!L){
    $('locName').textContent='Not set yet';$('locMap').style.display='none';$('locLink').style.display='none';
    if(!locNDirty&&document.activeElement!==$('inLocN'))$('inLocN').value='';
    if(!locCDirty&&document.activeElement!==$('inLocC'))$('inLocC').value='';
    return;
  }
  $('locName').textContent=L.n||'Traffic light';
  if(!locNDirty&&document.activeElement!==$('inLocN'))$('inLocN').value=L.n||'';
  if(!locCDirty&&document.activeElement!==$('inLocC'))$('inLocC').value=(L.lat!==undefined&&L.lon!==undefined)?(L.lat+', '+L.lon):'';
  if(!(Number.isFinite(L.lat)&&Number.isFinite(L.lon))){$('locMap').style.display='none';$('locLink').style.display='none';return}
  const dx=.004,dy=.0025,bb=[L.lon-dx,L.lat-dy,L.lon+dx,L.lat+dy].map(v=>v.toFixed(6)).join('%2C');
  $('locMap').src='https://www.openstreetmap.org/export/embed.html?bbox='+bb+'&layer=mapnik&marker='+encodeURIComponent(L.lat+','+L.lon);
  $('locMap').style.display='block';
  $('locLink').href='https://www.google.com/maps?q='+L.lat+','+L.lon;$('locLink').style.display='inline';
}
$('inLocN').addEventListener('input',()=>locNDirty=true);
$('inLocC').addEventListener('input',()=>locCDirty=true);
$('bLoc').onclick=()=>{
  const n=($('inLocN').value||'').trim(),c=($('inLocC').value||'').match(/-?\d+(\.\d+)?/g);
  if(!c||c.length<2){toast('Enter latitude and longitude');return}
  const lat=parseFloat(c[0]),lon=parseFloat(c[1]);
  if(Math.abs(lat)>90||Math.abs(lon)>180){toast('Those numbers are not a valid location');return}
  act('/api/loc?name='+encodeURIComponent(n)+'&lat='+lat+'&lon='+lon,'Location saved').then(t=>{if(t==='ok'){locNDirty=false;locCDirty=false}});
};

function withTimeout(p,ms){
  let to;
  const t=new Promise((_,rej)=>{to=setTimeout(()=>rej(new Error('ai timeout')),ms)});
  return Promise.race([p,t]).finally(()=>clearTimeout(to));
}
const busy={};
function runBusy(name,fn,ms,onTimeout){
  if(busy[name])return Promise.reject(new Error('busy'));
  busy[name]=true;
  let released=false;
  const release=()=>{if(released)return;released=true;busy[name]=false};
  let p;
  try{p=Promise.resolve().then(fn)}catch(e){release();return Promise.reject(e)}
  // Release on the underlying promise, and also when the timeout wins: a hung
  // recognize/detect must not keep the busy flag (and the "running" pill) forever.
  p.then(release,release);
  return withTimeout(p,ms).catch(e=>{
    if(e&&e.message==='ai timeout'){release();if(onTimeout)try{onTimeout()}catch(x){console.log(x)}}
    throw e;
  });
}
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
const colorCv=document.createElement('canvas');colorCv.width=colorCv.height=224;
const colorCx=colorCv.getContext('2d',{willReadFrequently:true});
function colorFrame(src){
  const bmp=src||lastBmp;if(!bmp)return null;
  colorCx.drawImage(bmp,0,0,224,224);return colorCv;
}
let detectCv=null;
function colorDetect(src){
  const bmp=src||lastBmp;if(!bmp)return null;
  if(!detectCv)detectCv=document.createElement('canvas');
  const W=Math.min(512,bmp.width),H=Math.max(1,Math.round(bmp.height*W/bmp.width));
  if(detectCv.width!==W)detectCv.width=W;
  if(detectCv.height!==H)detectCv.height=H;
  const x=detectCv.getContext('2d',{willReadFrequently:true});x.drawImage(bmp,0,0,W,H);
  return detectCv;
}
function savePhoto(){
  const c=grayFrame();if(!c){toast('No camera picture yet');return}
  const lab=($('inL').value.toLowerCase().replace(/[^a-z0-9_-]/g,'')||'photo');
  c.toBlob(b=>{if(!b)return;const a=document.createElement('a');a.href=URL.createObjectURL(b);a.download=lab+'_'+Date.now()+'.png';document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),3000)},'image/png');
}
$('bSave').onclick=savePhoto;
$('bBurst').onclick=()=>{for(let i=0;i<10;i++)setTimeout(savePhoto,i*400);toast('Saving 10 photos, 0.4 s apart')};


let tm=null,labels=[],iAcc=-1,iAmb=-1,hAcc=[],ambVotes=[],accArmed=true,lastAmbSent=0,ambCursor=0,ambActiveSent=false,ambLastMiss=0,accPending=false,ambPending=false,aiBanTo=null,accBannerShown=false,accRetryAt=0,accLastHit=0,accContact=false,ambRetryAt=0,cfg={win:PRE_WIN,acc:PRE_ACC,amb:PRE_AMB};
function aiMsg(t,state){$('aiSt').textContent=t;$('aiPill').textContent='AI: '+(state||'loading');$('aiPill').className='pill '+(state==='running'?'ok':(state==='error'?'bad':''))}
function makeBars(names){$('aiBars').innerHTML=names.map((l,i)=>'<span class="n">'+esc(l)+'</span><span class="b"><i id="bar'+i+'"></i></span><span class="v" id="val'+i+'">0%</span>').join('')}
function setBar(i,f,hot){const b=$('bar'+i);if(!b)return;f=Math.max(0,Math.min(1,f));b.style.transform='scaleX('+f.toFixed(3)+')';b.className=hot?'hot':'';$('val'+i).textContent=(f*100).toFixed(0)+'%'}
function push(a,v){a.push(v);if(a.length>cfg.win)a.shift()}

function decide(accHit,accNow,accWhy,ambHit,ambFreshHit){
  push(hAcc,accHit);
  const nA=hAcc.filter(Boolean).length,t=Date.now();
  // Re-arm from the contact event, not from a per-frame "no hit" sample: the
  // event stays open while the detection lingers and closes 1.5 s after the
  // last hit, so a retry backoff is not cancelled every frame.
  const accIn=accNow||nA>0;
  if(accIn){accContact=true;accLastHit=t}
  else if(accContact&&t-accLastHit>1500){accContact=false;accArmed=true;accBannerShown=false;accRetryAt=0}
  if(nA>=cfg.acc&&accArmed&&!accPending&&t>=accRetryAt){
    accPending=true;
    // Show the banner once per contact event: a failed admin call must not
    // re-arm it and undo Dismiss or reset the auto-hide timer every frame.
    if(!accBannerShown){
      accBannerShown=true;
      const bt=$('banAi'),tx=$('aiBanTxt');
      if(bt&&tx){tx.textContent='AI detected a collision'+(accWhy?': '+String(accWhy).replace(/^AI:\s*/i,''):'');bt.classList.add('show');clearTimeout(aiBanTo);aiBanTo=setTimeout(()=>bt.classList.remove('show'),15000)}
    }
    admin('/api/acc?why='+encodeURIComponent(accWhy),false).then(()=>{accPending=false;accArmed=false;setTimeout(poll,150)}).catch(()=>{accPending=false;accRetryAt=t+3000});
  }
  ambVotes=ambVotes.filter(v=>t-v<5000);
  if(ambFreshHit)ambVotes.push(t);
  else if(!ambHit&&ambVotes.length&&t-ambVotes[ambVotes.length-1]>2000)ambVotes=[];
  // Only a recent hit may send: the 5 s vote window alone would re-send for a
  // stale sighting. Clear the votes on send and back off after a failure (the
  // corridor cap answers 409), instead of resetting lastAmbSent and retrying
  // every frame.
  const ambRecent=ambVotes.length>0&&t-ambVotes[ambVotes.length-1]<=1000;
  if(ambRecent&&ambVotes.length>=cfg.amb&&t-lastAmbSent>1000&&t>=ambRetryAt&&!ambPending){
    ambPending=true;
    lastAmbSent=t;
    ambVotes=[];
    admin('/api/amb',false).then(()=>{ambPending=false;ambActiveSent=true;ambLastMiss=0;ambRetryAt=0;setTimeout(poll,150)}).catch(()=>{ambPending=false;ambRetryAt=t+5000});
  }
  // A4: never call /api/ambclear from the client; it would reset the server's corridor cap.
  if(ambActiveSent&&!ambHit){if(!ambLastMiss)ambLastMiss=t;if(t-ambLastMiss>=10000){ambActiveSent=false;ambLastMiss=0;ambVotes=[]}}
  else if(ambHit)ambLastMiss=0;
}
let aiStarting=false,preRunning=false,preBusy=false,tmRunning=false,tmBusy=false;
async function startAI(){
  // Guard on a running loop, not on the model objects: a partial start (COCO
  // loaded, MobileNet failed) leaves det set and must still be retried.
  if(aiStarting||preRunning||tmRunning)return;
  aiStarting=true;
  let savedUrl='';try{savedUrl=localStorage.getItem('modelUrl')||''}catch(e){}
  const url=MODEL_URL||savedUrl||'';
  try{ if(url)await loadTM(url); else await startPre(); aiFails=0; }
  catch(e){
    console.log(e);
    aiFails++;
    det=null;mob=null;tm=null;  // drop half-loaded models so the retry starts clean
    aiMsg('Could not start the AI (no internet?). Retrying.','error');
    later('aiStart',startAI,AI_MS*Math.min(8,Math.pow(2,Math.min(3,aiFails))));
  }
  finally{aiStarting=false}
}
$('bLoadU').onclick=()=>{const u=$('inM').value.trim();if(!u){toast('Paste the model link');return}try{localStorage.setItem('modelUrl',u)}catch(e){}location.reload()};
$('bPre').onclick=()=>{try{localStorage.removeItem('modelUrl')}catch(e){}location.reload()};


let det=null,mob=null,tracks=[],nextId=1,lastAiFid=-1,lastTmFid=-1,lastOcrFid=-1,frameSnap=null,ambIter=0,aiFails=0,mobRetryAt=0,mobFails=0;const pairState=new Map();
async function startPre(){
  aiMsg('Loading pre-trained AI (internet needed the first time)...');
  if(!window.tf)await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow/tfjs@4.22.0/dist/tf.min.js');
  if(!window.cocoSsd)await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow-models/coco-ssd@2.2.3/dist/coco-ssd.min.js');
  if(!window.mobilenet)await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow-models/mobilenet@2.1.1/dist/mobilenet.min.js');
  aiMsg('Loading models...');
  if(!det)det=await withTimeout(cocoSsd.load({base:'mobilenet_v2'}),20000);
  if(!mob)mob=await withTimeout(mobilenet.load({version:2,alpha:1.0}),20000);
  makeBars(['Ambulance','Accident']);
  aiMsg('Pre-trained AI watching the road.','running');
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
    if(!best){best={id:nextId++,miss:0,speed:0,moved:0,amb:0,ambAt:0,flipCnt:0,vx:0,vy:0,still:0,ts:nowT};tracks.push(best)}
    else{
      const dt=Math.min(2,Math.max(0.05,(nowT-(best.ts||nowT))/1000));
      const sp=Math.hypot(cx0-best.cx,cy0-best.cy)/dt;
      best.speed=.6*best.speed+.4*sp;best.moved=Math.max(best.moved*Math.exp(-dt/1.5),best.speed);best.ageSec=(best.ageSec||0)+dt;
      best.still=sp<15?(best.still||0)+dt:0;
      best.vx=.6*(best.vx||0)+.4*((cx0-best.cx)/dt);best.vy=.6*(best.vy||0)+.4*((cy0-best.cy)/dt);
    }
    best.ts=nowT;best.cx=cx0;best.cy=cy0;best.bbox=d.bbox;best.cls=d.class;best.matched=true;best.miss=0;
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
const mobBackoff=e=>{
  if(e&&e.message==='ai timeout'){mobFails=Math.min(4,mobFails+1);mobRetryAt=Date.now()+2000*Math.pow(2,mobFails-1)}
  else if(!e||e.message!=='busy')console.log(e);
};
const approachVel=(a,b)=>{
  const dx=a.cx-b.cx,dy=a.cy-b.cy,d=Math.hypot(dx,dy)||1;
  return ((a.vx-b.vx)*dx+(a.vy-b.vy)*dy)/d;
};
async function preLoop(){
  if(document.hidden){preRunning=false;return}
  if(!det||!mob){preRunning=false;return}
  if(preBusy)return;
  preBusy=true;preRunning=true;
  const snap=frameSnap;let delay=AI_MS,pinned=null;
  try{
    if(!snap||snap.fid===lastAiFid)return;
    lastAiFid=snap.fid;
    pinned=pinBmp(snap.bmp);
    const now=Date.now();
    if(!busy.det){
      const dcv=colorDetect(snap.bmp);
      if(dcv){
        const sc=snap.bmp.width/dcv.width;
        const raw=await runBusy('det',()=>det.detect(dcv,20,MIN_SCORE),8000);
        updateTracks(raw.filter(d=>VEHICLES.test(d.class)&&d.score>=MIN_SCORE).map(d=>({class:d.class,score:d.score,bbox:[d.bbox[0]*sc,d.bbox[1]*sc,d.bbox[2]*sc,d.bbox[3]*sc]})));
      }
    }
    const cur=tracks.filter(t=>t.matched);

    let ov=0;const hit=new Set();
    for(let i=0;i<cur.length;i++)for(let j=i+1;j<cur.length;j++){
      const A=cur[i],B=cur[j];
      const o=overlapMin(A.bbox,B.bbox);
      const iou=overlapFrac(A.bbox,B.bbox);
      const pkey=A.id<B.id?A.id+'-'+B.id:B.id+'-'+A.id;
      let ps=pairState.get(pkey);if(!ps){ps={o:0,until:0};pairState.set(pkey,ps)}
      if((A.ageSec||0)>=1&&(B.ageSec||0)>=1&&Math.max(A.moved,B.moved)>=MOVE_PX){
        const relv=approachVel(A,B);
        if(o>=OVERLAP&&ps.o<OVERLAP&&relv<-3&&iou<=0.6)ps.until=now+3000;
        if(ps.until>now&&o>=OVERLAP*0.5&&iou<=0.6){hit.add(A.id);hit.add(B.id);if(o>ov)ov=o}
      }
      ps.o=o;
    }
    if(pairState.size>200){
      const alive=new Set(tracks.map(t=>t.id));
      for(const [kk,ps] of pairState){const parts=kk.split('-');if(!alive.has(+parts[0])||!alive.has(+parts[1])||ps.until<now-5000)pairState.delete(kk)}
      if(pairState.size>200)pairState.clear();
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

    ambIter++;let ambS=0,ambFresh=0;
    if(ambIter%2===0&&!busy.mob&&Date.now()>=mobRetryAt){
      try{ambFresh=ambOf(await runBusy('mob',()=>mob.classify(colorFrame(snap.bmp)),8000));mobFails=0;mobRetryAt=0}catch(e){mobBackoff(e)}
    }
    cur.forEach(t=>{if(now-(t.ambAt||0)>3000)t.amb=0;else t.amb=(t.amb||0)*0.5});
    if(cur.length&&!busy.mob&&Date.now()>=mobRetryAt){
      let done=0;
      for(let k2=0;k2<Math.min(3,cur.length);k2++){
        if(Date.now()<mobRetryAt)break;
        const t=cur[(ambCursor+k2)%cur.length];
        try{
          const p=ambOf(await runBusy('mob',()=>mob.classify(cropOf(snap.bmp,t.bbox)),8000));
          t.ambAt=now;t.amb=p;done++;if(p>ambFresh)ambFresh=p;mobFails=0;mobRetryAt=0;
        }catch(e){mobBackoff(e)}
      }
      ambCursor=(ambCursor+done)%cur.length;
    }
    for(const t of cur)if(t.amb>ambS)ambS=t.amb;

    sendDemand();
    overlay=cur.map(t=>({b:t.bbox,id:t.id,cls:t.cls,hit:hit.has(t.id),amb:t.amb>=AMB_TH}));
    setBar(0,ambS/AMB_TH>1?1:ambS/AMB_TH*.85,ambS>=AMB_TH);
    setBar(1,evid>1?1:evid*.85,evid>=1);
    $('aiSt').textContent='Pre-trained AI watching. Vehicles seen: '+cur.length+'.';
    decide(evid>=1,evid>.3,why,ambS>=AMB_TH,ambFresh>=AMB_TH);
    if(aiFails){aiFails=0;const p=$('aiPill');p.textContent='AI: running';p.className='pill ok'}
  }catch(e){
    console.log(e);
    if(e.message!=='busy'){aiFails++;aiMsg('AI error: '+(e&&e.message?e.message:e)+'. Retrying.','error');delay=AI_MS*Math.min(8,Math.pow(2,Math.min(3,aiFails)))}
  }finally{if(pinned){unpinBmp(pinned);releaseBmp(pinned)}preBusy=false;if(!document.hidden)later('pre',preLoop,delay);else preRunning=false}
}


async function loadTM(src){
  cfg={win:TM_WIN,acc:TM_ACC,amb:TM_AMB};
  aiMsg('Loading AI libraries (internet needed the first time)...');
  if(!window.tf)await loadScript('https://cdn.jsdelivr.net/npm/@tensorflow/tfjs@1.3.1/dist/tf.min.js');
  if(!window.tmImage)await loadScript('https://cdn.jsdelivr.net/npm/@teachablemachine/image@0.8.5/dist/teachablemachine-image.min.js');
  aiMsg('Loading model...');
  const b=src.endsWith('/')?src:src+'/';
  tm=await withTimeout(tmImage.load(b+'model.json',b+'metadata.json'),20000);
  labels=tm.getClassLabels();
  const negLabel=/^no\b|\bnot\b|\bnormal\b|\bclear\b|\bsafe\b/i;
  const pickLabel=re=>{
    const ids=labels.map((l,i)=>i).filter(i=>!negLabel.test(labels[i])&&re.test(labels[i]));
    ids.sort((a,b)=>labels[a].replace(re,'').length-labels[b].replace(re,'').length);
    return ids.length?ids[0]:-1;
  };
  iAcc=pickLabel(/accident|crash|collision/i);
  iAmb=pickLabel(/ambulance/i);
  makeBars(labels);
  if(iAcc<0&&iAmb<0){aiMsg('Model loaded, but no class is named "accident" or "ambulance". Rename the classes in Teachable Machine.','error');return}
  aiMsg('Your model is watching the road.','running');
  tmLoop();
}
async function tmLoop(){
  if(document.hidden){tmRunning=false;return}
  if(!tm){tmRunning=false;return}
  if(tmBusy)return;
  tmBusy=true;tmRunning=true;
  const snap=frameSnap;let delay=AI_MS,pinned=null;
  try{
    if(!snap||snap.fid===lastTmFid)return;
    lastTmFid=snap.fid;
    pinned=pinBmp(snap.bmp);
    if(!busy.tm){
      const c=colorFrame(snap.bmp);
      const pr=(await runBusy('tm',()=>tm.predict(c),8000)).map(x=>x.probability);
      pr.forEach((v,i)=>setBar(i,v,(i===iAcc&&v>=TH_ACC)||(i===iAmb&&v>=TH_AMB)));
      const a=iAcc>=0?pr[iAcc]:0,m=iAmb>=0?pr[iAmb]:0;
      decide(a>=TH_ACC,a>=0.3,'AI: '+(iAcc>=0?labels[iAcc]:'accident')+' '+Math.round(a*100)+'%',m>=TH_AMB,m>=TH_AMB);
    }
    if(aiFails){aiFails=0;const p=$('aiPill');p.textContent='AI: running';p.className='pill ok'}
  }catch(e){
    console.log(e);
    if(e.message!=='busy'){aiFails++;aiMsg('AI error: '+(e&&e.message?e.message:e)+'. Retrying.','error');delay=AI_MS*Math.min(8,Math.pow(2,Math.min(3,aiFails)))}
  }finally{if(pinned){unpinBmp(pinned);releaseBmp(pinned)}tmBusy=false;if(!document.hidden)later('tm',tmLoop,delay);else tmRunning=false}
}


let ocrOn=false,ocrEnabled=true,ocrStarting=false,worker=null,seenTs={},ocrReadIds=new Set(),ocrRectIdx=0,ocrFailStreak=0,ocrSent=0,ocrFailed=0,ocrLast='',ocrPsm='7',ocrRebuild=false;

const PLATE_RE=/^(?:[A-Z]{2}\d{1,2}[A-Z]{1,3}\d{3,4}|\d{2}BH\d{4}[A-Z]{1,2})$/;
const PLATE_FIX={O:'0',0:'O',I:'1',1:'I',S:'5',5:'S',B:'8',8:'B'};
function plateVariants(n){
  let vs=[n];
  for(let i=0;i<n.length&&vs.length<64;i++){
    const a=PLATE_FIX[n[i]];
    if(a)vs=vs.concat(vs.map(v=>v.slice(0,i)+a+v.slice(i+1)));
  }
  return [...new Set(vs)];
}
function findPlates(text){
  const out=new Set();
  const add=v=>{
    const n=String(v).toUpperCase().replace(/[^A-Z0-9]/g,'');
    if(n.length<6||n.length>11)return;
    // Keep only the closest corrected variants: an exact read wins, and a
    // token is not inflated into several different "valid" plates.
    let best=99;const ok=[];
    for(const c of plateVariants(n)){
      if(!PLATE_RE.test(c))continue;
      let d=0;for(let i=0;i<n.length;i++)if(c[i]!==n[i])d++;
      if(d<best){best=d;ok.length=0;ok.push(c)}
      else if(d===best)ok.push(c);
    }
    for(const c of ok)out.add(c);
  };
  for(const line of String(text).split('\n')){
    const toks=line.toUpperCase().match(/[A-Z0-9]+/g)||[];
    for(let i=0;i<toks.length;i++){let joined='';for(let j=i;j<Math.min(toks.length,i+5);j++){joined+=toks[j];if(joined.length>11)break;add(joined)}}
    add(line);
  }
  const sorted=[...out].sort((a,b)=>b.length-a.length);const kept=[];
  for(const c of sorted){if(!kept.some(k=>k.includes(c)))kept.push(c)}
  return kept;
}
function setOcrUi(){
  const op=$('ocrPill');if(op){op.textContent=ocrOn?'OCR: running':(ocrEnabled?'OCR: idle':'OCR: off');op.className='pill '+(ocrOn?'ok':(ocrEnabled?'':'bad'))}
  const b=$('bOcr');if(b){b.textContent=ocrEnabled?'Turn reader off':'Turn reader on';b.setAttribute('aria-pressed',String(ocrEnabled))}
}
function ocrStatus(note){
  const st=$('ocrSt');if(!st)return;
  st.textContent=(note?note+' · ':'')+'sent '+ocrSent+' · failed '+ocrFailed+(ocrLast?' · last '+ocrLast:'');
}
async function startOCR(){
  if(!ocrEnabled||ocrOn||ocrStarting)return;
  if(!zone&&!overlay.length)return;
  // Never build or reconfigure the worker while a recognize is in flight.
  if(busy.ocr){later('ocrStart',startOCR,300);return}
  ocrStarting=true;
  try{
    $('ocrSt').textContent='Loading number reader (internet needed the first time)...';
    if(!window.Tesseract)await loadScript('https://cdn.jsdelivr.net/npm/tesseract.js@5.1.1/dist/tesseract.min.js');
    if(!ocrEnabled)return;   // the toggle may have changed while we awaited
    if(!worker)worker=await withTimeout(Tesseract.createWorker('eng'),20000);
    if(!ocrEnabled)return;
    await withTimeout(worker.setParameters({tessedit_char_whitelist:'0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ',tessedit_pageseg_mode:'7'}),5000);
    ocrPsm='7';
    if(!ocrEnabled)return;
    ocrOn=true;setOcrUi();
    $('ocrSt').textContent='Reading number plates. Keep this tab open.';
    ocrLoop();
  }catch(err){
    // A dead worker must not stay referenced, or every retry reuses it.
    try{if(worker)worker.terminate()}catch(x){}
    worker=null;ocrPsm='7';ocrOn=false;
    ocrEnabled=false;setOcrUi();
    const op=$('ocrPill');if(op){op.textContent='OCR: error';op.className='pill bad'}
    $('ocrSt').textContent='Could not start the number reader (no internet?). Use "Simulate sighting" instead.';
  }finally{
    ocrStarting=false;
    // A wedged recognize asks for a rebuild while this start is still in
    // flight; run it now that ocrStarting is clear instead of dropping it.
    if(ocrRebuild){ocrRebuild=false;startOCR()}
  }
}
let JOINPX=4;
try{const v=parseFloat(localStorage.getItem('join'));if(v>=0&&v<=8)JOINPX=v}catch(e){}
$('join').value=JOINPX;$('jnVal').textContent=JOINPX;
$('join').oninput=e=>{JOINPX=parseFloat(e.target.value);$('jnVal').textContent=JOINPX;try{localStorage.setItem('join',JOINPX)}catch(x){}};

let joinTmp=null;
function joinGaps(L,w,h,r){
  if(!joinTmp||joinTmp.length!==L.length)joinTmp=new Float32Array(L.length);
  const t=joinTmp;
  for(let y=0;y<h;y++){const o=y*w;for(let x=0;x<w;x++){let m=9;for(let j=-r;j<=r;j++){let xx=x+j;xx=xx<0?0:xx>=w?w-1:xx;const v=L[o+xx];if(v<m)m=v}t[o+x]=m}}
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){let m=9;for(let j=-r;j<=r;j++){let yy=y+j;yy=yy<0?0:yy>=h?h-1:yy;const v=t[yy*w+x];if(v<m)m=v}L[y*w+x]=m}
}
let prepCv=null,prepL=null,prepN=0;
function prep(sx,sy,sw,sh,target,srcBmp){
  const bmp=srcBmp||lastBmp;if(!bmp)return null;
  let k=Math.min(6,Math.max(1,target/Math.max(sw,sh)),600/sw,200/sh);
  if(!(k>0))k=Math.min(1,600/sw,200/sh);
  if(!prepCv)prepCv=document.createElement('canvas');const c=prepCv;c.width=Math.max(1,Math.round(sw*k));c.height=Math.max(1,Math.round(sh*k));
  const g=c.getContext('2d');g.imageSmoothingEnabled=true;g.imageSmoothingQuality='high';g.drawImage(bmp,sx,sy,sw,sh,0,0,c.width,c.height);
  const im=g.getImageData(0,0,c.width,c.height),d=im.data,w=c.width,h=c.height,n=w*h;
  if(!prepL||prepN!==n){prepL=new Float32Array(n);prepN=n}
  const L=prepL;let mn=255,mx=0;
  for(let i=0;i<n;i++){const v=d[4*i]*.3+d[4*i+1]*.59+d[4*i+2]*.11;L[i]=v;if(v<mn)mn=v;if(v>mx)mx=v}
  const rng=Math.max(40,mx-mn);
  for(let i=0;i<n;i++)L[i]=(L[i]-mn)/rng*.98+.01;
  if(JOINPX>0){const r=Math.min(14,Math.round(JOINPX*k/2));if(r>=1)joinGaps(L,w,h,r)}
  let lo=1e9,hi=-1e9;for(let i=0;i<n;i++){if(L[i]<lo)lo=L[i];if(L[i]>hi)hi=L[i]}
  const r2=Math.max(.05,hi-lo);
  for(let i=0;i<n;i++){let v=(L[i]-lo)/r2*255;v=v<128?v*.8:255-(255-v)*.8;d[4*i]=d[4*i+1]=d[4*i+2]=v;d[4*i+3]=255}
  g.putImageData(im,0,0);return c;
}
function ocrRects(W,H){
  if(W===undefined){if(!lastBmp)return [];W=lastBmp.width;H=lastBmp.height}
  const r=[];
  if(zone){
    const w=zone[2]*W,h=zone[3]*H,ar=w/Math.max(1,h);
    // Tall boxes are accepted too: a plate can be drawn portrait on the frame.
    if(w>=8&&h>=8&&ar>=0.2&&ar<=10)r.push([zone[0]*W,zone[1]*H,w,h,1100,'zone']);
    return r;
  }
  for(const o of overlay){
    if(r.length>=4)break;
    if(ocrReadIds.has(o.id))continue;
    const px=o.b[2]*.2,py=o.b[3]*.2,x=Math.max(0,o.b[0]-px),y=Math.max(0,o.b[1]-py);
    const w=Math.min(W-x,o.b[2]+2*px),h=Math.min(H-y,o.b[3]+2*py),ar=w/Math.max(1,h);
    if(w<24||h<10||ar<1.2||ar>8)continue;
    r.push([x,y,w,h,700,o.id]);
  }
  return r;
}
const READ_WIN=8, CONF_TOL=20;
let reads=[];
function trusted(n,frameId,conf){
  reads.push({n,f:frameId,c:conf});
  if(reads.length>400)reads=reads.slice(-200);
  const recent=reads.filter(r=>r.f>frameId-READ_WIN&&r.n===n&&Math.abs(r.c-conf)<=CONF_TOL);
  return new Set(recent.map(r=>r.f)).size>=READ_VOTES;
}
// hPlate only confirms a plate after CONFIRM_READS=2 reads that are >=400 ms
// apart and no more than 6 s apart, so a single request per plate can never
// confirm. Send each trusted plate twice, 450 ms apart, without waiting for the
// first response: the admin queue is serial, so awaiting it would push the
// second read far past the firmware's 6 s window. seenTs keeps the pair from
// repeating for 10 s.
async function reportPlate(n){
  const u='/api/plate?n='+encodeURIComponent(n);
  const second=new Promise((ok,no)=>setTimeout(()=>admin(u,false).then(ok,no),450));
  second.catch(()=>{});   // the second read is best-effort
  await admin(u,false);
}
async function ocrLoop(){
  if(!ocrOn)return;
  let pinned=null;
  try{
    const snap=frameSnap;
    if(snap&&snap.fid!==lastOcrFid&&!document.hidden){
      lastOcrFid=snap.fid;pinned=pinBmp(snap.bmp);
      const fid=snap.fid;
      const rects=ocrRects(snap.bmp.width,snap.bmp.height);
      if(rects.length){
        const r=rects[ocrRectIdx++%rects.length];
        if(r[2]>=8&&r[3]>=8&&!busy.ocr){
          const base=prep(r[0],r[1],r[2],r[3],r[4],snap.bmp);
          if(base){
            // A zone is one plate line; a whole-vehicle crop is sparse text.
            const psm=r[5]==='zone'?'7':'11';
            const res=await runBusy('ocr',async()=>{
              if(psm!==ocrPsm){await worker.setParameters({tessedit_pageseg_mode:psm});ocrPsm=psm}
              return worker.recognize(base);
            },15000,()=>{
              // Tesseract can wedge on a bad crop: drop it so startOCR builds a fresh worker.
              try{if(worker)worker.terminate()}catch(x){}
              worker=null;ocrPsm='7';ocrOn=false;setOcrUi();
              if(ocrStarting)ocrRebuild=true;else startOCR();
            });
            if(!ocrOn)return;
            ocrFailStreak=0;
            const hasWords=Array.isArray(res.data.words)&&res.data.words.length>0;
            const words=hasWords?res.data.words.filter(w=>w.confidence!=null&&w.confidence>=40).map(w=>w.text).join(' '):'';
            const conf=hasWords?res.data.words.reduce((a,w)=>a+(w.confidence||0),0)/Math.max(1,res.data.words.length):(res.data.confidence||0);
            const found=findPlates(hasWords?words:res.data.text);
            const alive=new Set(tracks.map(t=>t.id));
            for(const id of ocrReadIds)if(!alive.has(id))ocrReadIds.delete(id);
            for(const n of found){
              const t=Date.now();
              if(!trusted(n,fid,conf))continue;
              if(seenTs[n]&&t-seenTs[n]<=10000)continue;
              seenTs[n]=t;
              try{
                await reportPlate(n);ocrSent++;ocrLast=n;
                // One read per track only after a trusted report: adding it
                // before the gate left a track with a single vote, so OCR
                // could never confirm without a zone.
                if(r[5]!=='zone')ocrReadIds.add(r[5]);
                ocrStatus('Plate reported');
              }
              catch(e){delete seenTs[n];ocrFailed++;ocrStatus(e.message==='nopin'||e.message==='pin'?'PIN needed':'Send failed')}
            }
          }
        }
      }
      const tv=Date.now();for(const k in seenTs)if(tv-seenTs[k]>300000)delete seenTs[k];
    }
  }catch(e){
    console.log(e);
    if(e.message!=='busy'){ocrFailStreak++;if(ocrFailStreak>20){ocrOn=false;ocrEnabled=false;setOcrUi();const op=$('ocrPill');if(op){op.textContent='OCR: error';op.className='pill bad'}$('ocrSt').textContent='Number reader stopped after repeated errors. Press "Turn reader on" to retry.';return}}
  }finally{if(pinned){unpinBmp(pinned);releaseBmp(pinned)}}
  if(ocrOn&&!document.hidden)later('ocr',ocrLoop,Math.min(5000,100*Math.pow(2,Math.min(5,ocrFailStreak))));
}

function pollTick(){poll();later('poll',pollTick,800)}
document.addEventListener('visibilitychange',()=>{
  if(document.hidden){clearTimers();stopClip();sirenTimers.forEach(clearTimeout);sirenTimers=[];preRunning=false;tmRunning=false}
  else{pollTick();frame();if(tm)tmLoop();else if(det&&mob)preLoop();else startAI();if(ocrOn)ocrLoop();startOCR()}
});
window.addEventListener('pagehide',e=>{
  if(e.persisted)return;
  clearTimers();stopClip();
  try{if(worker)worker.terminate()}catch(x){}
  worker=null;ocrOn=false;
  const lb=lastBmp;lastBmp=null;bmpPins.clear();encPins.clear();releaseBmp(lb);
  ring=[];clipFrames=null;
});
setOcrUi();
if(!document.hidden){pollTick();frame();startAI()}
</script></body></html>
)rawliteral";
