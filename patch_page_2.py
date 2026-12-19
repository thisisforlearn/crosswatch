import re
P = r'firmware\esp32_cam\page.h'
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

# --- small HTML/CSS cleanups ---
rep('.lamp.y.on{background:var(--amber);box-shadow:0 0 20px var(--amber)}\n', '')
rep('<i class="y"></i>', '')
rep('<button id="bLoc">Save location</button></div>', '<button id="bLoc">Save location</button><button id="bLocClear" class="ghost">Clear</button></div>')
rep('id="inT" placeholder="Test plate, e.g. RJ14AB1234" inputmode="numeric"', 'id="inT" placeholder="Test plate, e.g. RJ14AB1234"')
rep('Base cycle. Actual lengths adapt to traffic demand reported by the AI.',
    'Base cycle. Demand adaptation works in Pre-trained AI mode; Teachable Machine mode uses the base cycle.')

# --- toast/beep/siren honesty ---
rex(r"function toast\(m\)\{.*?\}\n", "let toastTo=null;\nfunction toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');clearTimeout(toastTo);toastTo=setTimeout(()=>t.classList.remove('show'),2200)}\n")
rep("function beep(f,d){try{ac=ac||new(window.AudioContext||window.webkitAudioContext)();",
    "function beep(f,d){if(!snd)return;try{ac=ac||new(window.AudioContext||window.webkitAudioContext)();if(ac.state==='suspended')ac.resume();")
rep("function siren(){if(!snd)return;for(let i=0;i<8;i++)setTimeout(()=>beep(i%2?660:900,.22),i*280)}",
    "let sirenTimers=[];function siren(){if(!snd)return;sirenTimers.forEach(clearTimeout);sirenTimers=[];for(let i=0;i<8;i++)sirenTimers.push(setTimeout(()=>beep(i%2?660:900,.22),i*280))}")
rep("$('bSnd').onclick=()=>{snd=!snd;$('bSnd').textContent=snd?'Sound on':'Sound off'};",
    "$('bSnd').onclick=()=>{snd=!snd;if(!snd){sirenTimers.forEach(clearTimeout);sirenTimers=[]}$('bSnd').textContent=snd?'Sound on':'Sound off'};")
rep("S=null,lastAcc=-1,", "S=null,lastAcc=-1,lastSeenKey='',lastLogKey='',")

# --- auth: fetchTimeout + admin(canPrompt) + evidence sequencing ---
rex(r'async function admin\(path\)\{.*?\nconst act=', '''async function fetchTimeout(url,opts,ms){
  const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),ms||5000);
  try{const r=await fetch(url,{...(opts||{}),signal:ctl.signal});const text=await r.text();return {status:r.status,ok:r.ok,text};}
  finally{clearTimeout(to)}
}
async function admin(path,canPrompt){
  if(!pin){if(!canPrompt)throw new Error('nopin');pin=prompt('Admin PIN')||'';if(!pin)throw new Error('nopin');}
  const r=await fetchTimeout(path,{cache:'no-store',headers:{'X-Pin':pin}},6000);
  if(r.status===401||r.status===403){pin='';sessionStorage.removeItem('pin');toast('Wrong PIN');throw new Error('pin')}
  if(r.status===429){pin='';sessionStorage.removeItem('pin');toast('Too many tries, wait a minute');throw new Error('pin')}
  if(!r.ok)throw new Error(r.text||'request failed');
  sessionStorage.setItem('pin',pin);
  return r.text;
}
const authHdr=()=>pin?{'X-Pin':pin}:{};
let evidenceSeq=0;
async function fetchEvidence(){
  const seq=++evidenceSeq;
  try{const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),6000);
    const r=await fetch('/evidence.jpg',{cache:'no-store',headers:authHdr(),signal:ctl.signal});
    if(!r.ok){clearTimeout(to);return}
    const blob=await r.blob();clearTimeout(to);
    if(seq!==evidenceSeq)return;
    const u=URL.createObjectURL(blob);const old=$('evi').src;if(old&&old.startsWith('blob:'))URL.revokeObjectURL(old);$('evi').src=u;
  }catch(e){}
}
const act=''')

# act: prompt allowed (user action), honest errors
rex(r"const act=\(p,m\)=>admin\(p\).*?\.catch\(\(\)=>\{\}\);", "const act=(p,m)=>admin(p,true).then(t=>{if(m)toast(m);setTimeout(poll,150);return t}).catch(e=>{if(e.message!=='pin'&&e.message!=='nopin')toast('Failed — check camera connection')});")

# poll: in-flight guard, timeout, never prompts
rex(r'let pinPrompted=false;\nasync function poll\(\)\{.*?\n\}\n', '''let stateOk=false,pollBusy=false;
async function poll(){
  if(pollBusy)return;pollBusy=true;
  try{
    const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),4000);
    let r;try{r=await fetch('/api/state',{cache:'no-store',headers:authHdr(),signal:ctl.signal});}finally{clearTimeout(to)}
    if(r.status===401||r.status===403){pin='';sessionStorage.removeItem('pin');stateOk=false;$('conn').textContent='PIN needed (click any action button)';$('conn').className='pill bad';return;}
    if(!r.ok)throw new Error('http '+r.status);
    S=await r.json();stateOk=true;render(S);
    if(S.stale){$('conn').textContent='Camera frame stale';$('conn').className='pill bad'}
    else if(S.cam===0){$('conn').textContent='Camera offline (signal API only)';$('conn').className='pill bad'}
    else{$('conn').textContent='Camera online';$('conn').className='pill ok'}
  }catch(e){stateOk=false;$('conn').textContent='Camera offline';$('conn').className='pill bad'}
  finally{pollBusy=false}
}
''')

# render guards + seen/log caching
rep("$('sFps').textContent=s.fps.toFixed(1)+' fps';", "$('sFps').textContent=(s.fps||0).toFixed(1)+' fps';")
rep("$('seen').innerHTML=s.seen.map", "const _sk=JSON.stringify(s.seen||[]);if(_sk!==lastSeenKey){lastSeenKey=_sk;$('seen').innerHTML=(Array.isArray(s.seen)?s.seen:[]).map")
rep(":' - ok')+'</span>'}).join('');", ":' - ok')+'</span>'}).join('');}")
rep("$('log').innerHTML=s.ev.map", "const _lk=JSON.stringify(s.ev||[]);if(_lk!==lastLogKey){lastLogKey=_lk;$('log').innerHTML=(Array.isArray(s.ev)?s.ev:[]).map")
rep("||'<div class=\"hint\">No events yet.</div>';", "||'<div class=\"hint\">No events yet.</div>';}")

# frame loop: gated on stateOk, abort through body, camera frame id, clip-safe close
rex(r'async function frame\(\)\{.*?\n\}\n', '''let camFrameId=0;
async function frame(){
  if(!document.hidden&&stateOk){
    const ctl=new AbortController();const to=setTimeout(()=>ctl.abort(),2500);
    try{
      const r=await fetch('/capture?'+Date.now(),{cache:'no-store',headers:authHdr(),signal:ctl.signal});
      if(r.ok){const blob=await r.blob();const old=lastBmp;lastBmp=await createImageBitmap(blob);camFrameId++;const inRing=ring.some(f=>f.b===old);const inClip=clipFrames&&clipFrames.some(f=>f.b===old);if(old&&old!==lastBmp&&!inRing&&!inClip)old.close();draw();recordClip();}
    }catch(e){}finally{clearTimeout(to)}
  }
  setTimeout(frame,90);
}
''')
rep('let camFrameId=0;', """cv.addEventListener('pointercancel',()=>{if(!drag)return;drag=null;zoneMode=false;cv.style.cursor='';cv.style.touchAction='';$('bZone').textContent='Set plate zone';draw()});
let camFrameId=0;""")

# zone load validation
rep("try{zone=JSON.parse(localStorage.getItem('zone')||'null')}catch(e){}",
    "try{zone=JSON.parse(localStorage.getItem('zone')||'null')}catch(e){}\nif(zone&&!(Array.isArray(zone)&&zone.length===4&&zone.every(v=>Number.isFinite(v))&&zone[0]>=0&&zone[1]>=0&&zone[2]>0.02&&zone[3]>0.02&&zone[0]+zone[2]<=1.01&&zone[1]+zone[3]<=1.01))zone=null;")

# clip lifetime
rex(r'async function recordClip\(\)\{.*?\n\}\nfunction playClip', '''async function recordClip(){
  ring.push({b:lastBmp,t:Date.now()});
  while(ring.length>CLIP_N+CLIP_POST){const ev=ring.shift();if(ev.b!==lastBmp&&!(clipFrames&&clipFrames.some(f=>f.b===ev.b)))try{ev.b.close()}catch(e){}}
  if(postRoll>0&&--postRoll===0){
    const oldClip=clipFrames;clipFrames=ring;ring=[];
    if(oldClip)oldClip.forEach(f=>{if(f.b!==lastBmp&&!clipFrames.some(g=>g.b===f.b))try{f.b.close()}catch(e){}});
    playClip();
  }
}
function playClip''')
rep('g.drawImage(f[k].b,0,0);', 'try{g.drawImage(f[k].b,0,0);}catch(e){}')

# per-type resolve + settings guard + clear location + download anchors
rep("$('bRes').onclick=()=>act('/api/resolve','Resolved');", "$('bRes').onclick=()=>act('/api/resolve?type=acc','Resolved');")
rep("$('bAck').onclick=()=>act('/api/resolve','Dismissed');", "$('bAck').onclick=()=>act('/api/resolve?type=stl','Dismissed');")
rep("$('bAckV').onclick=()=>act('/api/resolve','Dismissed');", "$('bAckV').onclick=()=>act('/api/resolve?type=vio','Dismissed');")
rep("$('bSet').onclick=()=>{const g=parseInt", "$('bSet').onclick=()=>{if(!S||!S.set){toast('Wait for camera data first');return}const g=parseInt")
rep('$(\'bDl\').onclick=', "$('bLocClear').onclick=()=>act('/api/loc?clear=1','Location cleared');\n$('bDl').onclick=")
rep("a.download='crosswatch-evidence.jpg';a.click();", "a.download='crosswatch-evidence.jpg';document.body.appendChild(a);a.click();a.remove();")
rep("a.download='crosswatch-log.csv';a.click();", "a.download='crosswatch-log.csv';document.body.appendChild(a);a.click();a.remove();")
rep("c.toBlob(b=>{const a=document.createElement('a');", "c.toBlob(b=>{if(!b)return;const a=document.createElement('a');")
rep("a.download=lab+'_'+Date.now()+'.png';a.click();", "a.download=lab+'_'+Date.now()+'.png';document.body.appendChild(a);a.click();a.remove();")
rep("await act('/api/list/add?t='+t+'&n='+v,'Added '+v);$('in_'+t).value='';",
    "const res=await act('/api/list/add?t='+t+'&n='+v,'Added '+v);if(res==='ok')$('in_'+t).value='';")
rep("await admin('/api/plate?n='+v);await admin('/api/plate?n='+v);",
    "await admin('/api/plate?n='+v,true);await admin('/api/plate?n='+v,true);")

# loadScript timeout
rex(r"const loadScript=src=>new Promise\(\(ok,no\)=>\{.*?\}\);",
    "const loadScript=src=>new Promise((ok,no)=>{const s=document.createElement('script');const to=setTimeout(()=>no(new Error('timeout')),15000);s.src=src;s.onload=()=>{clearTimeout(to);ok()};s.onerror=()=>{clearTimeout(to);no(new Error('load'))};document.head.appendChild(s)});")

# decide: background admin never prompts; ambclear history-gated
rep("lastAmbClearSent=0,", "lastAmbClearSent=0,ambCursor=0,ambMissStreak=0,")
rep("admin('/api/acc?why='+encodeURIComponent(accWhy))", "admin('/api/acc?why='+encodeURIComponent(accWhy),false)")
rep("admin('/api/amb')", "admin('/api/amb',false)")
rep("if(!ambHit&&t-lastAmbClearSent>5000){lastAmbClearSent=t;admin('/api/ambclear').catch(()=>{});}",
    "if(ambHit)ambMissStreak=0;else ambMissStreak++;\n  if(!ambHit&&ambMissStreak>=6&&t-lastAmbClearSent>5000){lastAmbClearSent=t;admin('/api/ambclear',false).catch(()=>{});}")

# tracking constants + true IoU / min-overlap
rep("const MOVE_PX=6;", "const MOVE_PX=30; // px/sec")
rep("const FLIP_RATIO=0.35;", "const FLIP_RATIO=0.5;")
rep("const FLIP_NEED=5;", "const FLIP_NEED=8;")
rex(r'function overlapFrac\(a,b\)\{.*?\n\}', '''function overlapFrac(a,b){
  const w=Math.min(a[0]+a[2],b[0]+b[2])-Math.max(a[0],b[0]),h=Math.min(a[1]+a[3],b[1]+b[3])-Math.max(a[1],b[1]);
  if(w<=0||h<=0)return 0;const inter=w*h;const uni=a[2]*a[3]+b[2]*b[3]-inter;return uni>0?inter/uni:0;
}
function overlapMin(a,b){
  const w=Math.min(a[0]+a[2],b[0]+b[2])-Math.max(a[0],b[0]),h=Math.min(a[1]+a[3],b[1]+b[3])-Math.max(a[1],b[1]);
  if(w<=0||h<=0)return 0;return w*h/Math.min(a[2]*a[3],b[2]*b[3]);
}''')

# updateTracks: global greedy assignment, predicted motion, px/sec velocities
rex(r'function updateTracks\(ds\)\{.*?\nlet lastDemandSent=0;', '''function updateTracks(ds){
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
      best.speed=.6*best.speed+.4*sp;best.moved=Math.max(best.moved*.97,best.speed);
      best.still=sp<15?(best.still||0)+dt:0;
      best.vx=.6*(best.vx||0)+.4*((cx0-best.cx)/dt);best.vy=.6*(best.vy||0)+.4*((cy0-best.cy)/dt);
    }
    best.ts=nowT;best.cx=cx0;best.cy=cy0;best.bbox=d.bbox;best.cls=d.class;best.matched=true;best.miss=0;best.age++;
  }
  for(const t of tracks)if(!t.matched)t.miss++;
  tracks=tracks.filter(t=>t.miss<=6);
}
let lastDemandSent=0;''')
rep("const mov=cur.filter(t=>t.speed>=6).length;", "const mov=cur.filter(t=>t.speed>=40).length;")
rep("const stop=cur.filter(t=>t.speed<2&&t.age>4).length;", "const stop=cur.filter(t=>t.speed<15&&t.age>4).length;")
rep("admin('/api/demand?veh='+cur.length+'&mov='+mov+'&stop='+stop+'&wait='+Math.round(wait)).catch(()=>{});",
    "admin('/api/demand?veh='+cur.length+'&mov='+mov+'&stop='+stop+'&wait='+Math.round(wait),false).catch(()=>{});")

# collision uses min-overlap + centre proximity
rep("        const o=overlapFrac(A.bbox,B.bbox);",
    "        const o=overlapMin(A.bbox,B.bbox);\n        const cdist=Math.hypot((A.cx-A.bbox[2]/2)-(B.cx-B.bbox[2]/2),(A.cy-A.bbox[3]/2)-(B.cy-B.bbox[3]/2));")
# the cdist above is box-corner distance proxy; centres are stored on tracks as cx/cy (already centres) -> adjust:
rep("const cdist=Math.hypot((A.cx-A.bbox[2]/2)-(B.cx-B.bbox[2]/2),(A.cy-A.bbox[3]/2)-(B.cy-B.bbox[3]/2));",
    "const cdist=Math.hypot(A.cx-B.cx,A.cy-B.cy);")
rep("        if(o>=OVERLAP){hit.add(A.id);hit.add(B.id)}",
    "        if(o>=OVERLAP&&cdist<Math.min(A.bbox[2],B.bbox[2])*1.2){hit.add(A.id);hit.add(B.id)}")

# demand sent from fresh snapshot (before classifications), not stale at end
rep("      overlay=cur.map", "      sendDemand();\n      overlay=cur.map")
rep("      decide(evid>=1,evid>.3,why,ambS>=AMB_TH);sendDemand();", "      decide(evid>=1,evid>.3,why,ambS>=AMB_TH);")

# ambulance: decay + round-robin crops
rep('''      let ambS=ambOf(await mob.classify(g,5)),budget=3;
      for(const t of cur){
        if(budget<=0)break;if(now-t.ambAt<1200)continue;
        budget--;t.ambAt=now;t.amb=ambOf(await mob.classify(cropOf(g,t.bbox),5));
      }''',
    '''      let ambS=ambOf(await mob.classify(g,5));
      cur.forEach(t=>t.amb=(t.amb||0)*0.5);
      if(cur.length){
        for(let k2=0;k2<Math.min(3,cur.length);k2++){
          const t=cur[(ambCursor+k2)%cur.length];
          t.ambAt=now;t.amb=ambOf(await mob.classify(cropOf(g,t.bbox),5));
        }
        ambCursor=(ambCursor+3)%cur.length;
      }''')

# grayDetect reused canvas + grayFull resize guard
rex(r'function grayDetect\(\)\{.*?\n\}\nfunction savePhoto', '''let detectCv=null;
function grayDetect(){
  if(!lastBmp)return null;
  if(!detectCv)detectCv=document.createElement('canvas');
  const W=Math.min(512,lastBmp.width),H=Math.max(1,Math.round(lastBmp.height*W/lastBmp.width));
  if(detectCv.width!==W)detectCv.width=W;
  if(detectCv.height!==H)detectCv.height=H;
  const x=detectCv.getContext('2d',{willReadFrequently:true});x.drawImage(lastBmp,0,0,W,H);
  const im=x.getImageData(0,0,W,H),d=im.data;
  for(let i=0;i<d.length;i+=4){const v=d[i]*.299+d[i+1]*.587+d[i+2]*.114;d[i]=d[i+1]=d[i+2]=v}
  x.putImageData(im,0,0);return detectCv;
}
function savePhoto''')
rep("gf.width=lastBmp.width;gf.height=lastBmp.height;gfx.drawImage(lastBmp,0,0);",
    "if(gf.width!==lastBmp.width)gf.width=lastBmp.width;if(gf.height!==lastBmp.height)gf.height=lastBmp.height;gfx.drawImage(lastBmp,0,0);")

# OCR: pill on failure
rep("}catch(err){$('ocrSt').textContent=", "}catch(err){const op=$('ocrPill');if(op){op.textContent='OCR: error';op.className='pill bad'}$('ocrSt').textContent=")

# OCR: stricter plates + containment suppression
rex(r'function findPlates\(text\)\{.*?\n\}\nasync function startOCR', '''function findPlates(text){
  const out=new Set();
  const add=v=>{const n=String(v).toUpperCase().replace(/[^A-Z0-9]/g,'');const dig=(n.match(/\\d/g)||[]).length;const letc=(n.match(/[A-Z]/g)||[]).length;if(n.length>=5&&n.length<=13&&dig>=3&&letc>=1)out.add(n)};
  for(const line of String(text).split('\\n')){for(const m of line.toUpperCase().match(/[A-Z0-9][A-Z0-9 \\-]{2,}[A-Z0-9]/g)||[])add(m);add(line)}
  const sorted=[...out].sort((a,b)=>b.length-a.length);const kept=[];
  for(const c of sorted){if(!kept.some(k=>k.includes(c)))kept.push(c)}
  return kept;
}
async function startOCR''')

# OCR loop: camera-frame votes, psm-after-success, rect guard, backoff, sane resend
rep("let ocrFrame=0;", "let ocrFrame=0,ocrFailStreak=0;")
rep("if(want!==psm){psm=want;await worker.setParameters({tessedit_pageseg_mode:want})}",
    "if(want!==psm){await worker.setParameters({tessedit_pageseg_mode:want});psm=want}")
rep("      ocrFrame++;\n", "      const fid=camFrameId;\n")
rep("        if(!ocrOn)break;\n", "        if(!ocrOn)break;\n        if(r[2]<8||r[3]<8)continue;\n")
rep("          const words=(res.data.words||[]).filter(w=>!w.confidence||w.confidence>=40).map(w=>w.text).join('\\n');\n          found=findPlates(words||res.data.text);",
    "          const hasWords=Array.isArray(res.data.words)&&res.data.words.length>0;\n          const words=hasWords?res.data.words.filter(w=>w.confidence==null||w.confidence>=40).map(w=>w.text).join(' '):'';\n          found=findPlates(hasWords?words:res.data.text);")
rep("if(!trusted(n,ocrFrame))continue;", "if(!trusted(n,fid))continue;")
rep("while(reads.length&&t-reads[0].t>8000)reads.shift();", "while(reads.length&&t-reads[0].t>15000)reads.shift();")
rep("if(!seenTs[n]||t-seenTs[n]>1500){seenTs[n]=t;admin('/api/plate?n='+encodeURIComponent(n)).catch(()=>{})}",
    "if(!seenTs[n]||t-seenTs[n]>10000){seenTs[n]=t;admin('/api/plate?n='+encodeURIComponent(n),false).catch(()=>{})}")
rep("""  }catch(e){console.log(e)}
  setTimeout(ocrLoop,100);
}""",
    """  ocrFailStreak=0;
  }catch(e){console.log(e);ocrFailStreak++;if(ocrFailStreak>20){ocrOn=false;const op=$('ocrPill');if(op){op.textContent='OCR: error';op.className='pill bad'}$('ocrSt').textContent='Number reader stopped after repeated errors — reload the page.';return;}}
  setTimeout(ocrLoop,Math.min(5000,100*Math.pow(2,Math.min(5,ocrFailStreak))));
}""")

# boot: prompt once (user-load action), no ping gate
rep('''setInterval(poll,800);poll();frame();
(async()=>{try{await admin('/api/ping')}catch(e){}startAI();startOCR()})();''',
    '''if(!pin){pin=prompt('Admin PIN')||'';if(pin)sessionStorage.setItem('pin',pin);}
setInterval(poll,800);poll();frame();startAI();startOCR();''')

open(P, 'w', encoding='utf-8').write(s)
print('page round2 patched OK, lines:', s.count(chr(10)))
