// web_pages.h - the browser controller (phone / tablet / laptop) and the OTA page.
#pragma once

static const char PAD_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="theme-color" content="#0b0d14">
<meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-capable" content="yes">
<title>Turbo Rush Pad</title>
<style>
:root{--bg:#0b0d14;--panel:#141824;--panel2:#1b2030;--line:#2a3144;--txt:#eef1f8;--dim:#8b94aa;--acc:#ff5a2a;--acc2:#ffb02e;--ok:#3ddc84;--warn:#ffc53d;--bad:#ff4d5e;--blue:#4da3ff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
html,body{margin:0;height:100%;background:var(--bg);color:var(--txt);font:14px/1.25 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;overflow:hidden;touch-action:none}
button{font:inherit;color:inherit;border:0;background:none;cursor:pointer}
#app{height:100%;display:grid;gap:10px;padding:max(8px,env(safe-area-inset-top)) max(12px,env(safe-area-inset-right)) max(10px,env(safe-area-inset-bottom)) max(12px,env(safe-area-inset-left));
 grid-template-columns:1fr minmax(200px,1.05fr) 1fr;grid-template-rows:auto 1fr;grid-template-areas:"top top top" "steer dash pedals"}
@media (orientation:portrait){#app{grid-template-columns:1fr 1fr;grid-template-rows:auto auto 1fr;grid-template-areas:"top top" "dash dash" "steer pedals"}}
header{grid-area:top;display:flex;align-items:center;gap:10px;min-width:0}
.brand{font-weight:800;letter-spacing:.08em;font-style:italic;white-space:nowrap}
.brand b{color:var(--acc)}
.pill{display:flex;align-items:center;gap:6px;padding:4px 10px;border-radius:99px;background:var(--panel);border:1px solid var(--line);font-size:12px;color:var(--dim);white-space:nowrap;overflow:hidden}
.dot{width:8px;height:8px;border-radius:50%;background:var(--bad);flex:none}
.pill.ws .dot{background:var(--ok)} .pill.http .dot{background:var(--warn)}
.sp{flex:1}
.ib{height:34px;min-width:34px;padding:0 10px;border-radius:10px;background:var(--panel);border:1px solid var(--line);display:flex;align-items:center;justify-content:center;font-size:13px;color:var(--dim);text-decoration:none}
.ib.on{color:var(--txt);border-color:var(--acc)}
#dash{grid-area:dash;background:var(--panel);border:1px solid var(--line);border-radius:18px;padding:12px 14px;display:flex;flex-direction:column;gap:10px;min-height:0;transition:box-shadow .15s}
#dash.hit{box-shadow:0 0 0 3px var(--bad) inset}
#dash.cp{box-shadow:0 0 0 3px var(--ok) inset}
.spd{display:flex;align-items:baseline;justify-content:center;gap:6px}
.spd #kmh{font-size:clamp(44px,9vw,76px);font-weight:800;font-variant-numeric:tabular-nums;letter-spacing:-.02em;line-height:1}
.spd small{color:var(--dim);font-weight:600}
.stats{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;text-align:center}
.stats div{background:var(--panel2);border-radius:10px;padding:6px 4px}
.stats span{display:block;font-size:11px;color:var(--dim);letter-spacing:.06em}
.stats b{font-size:18px;font-variant-numeric:tabular-nums}
#tval.low{color:var(--bad)}
.bar{height:10px;border-radius:99px;background:var(--panel2);overflow:hidden;position:relative}
.bar i{position:absolute;inset:0;width:100%;transform-origin:left;background:linear-gradient(90deg,var(--blue),#9fd0ff);transition:transform .12s}
.bar.on i{background:linear-gradient(90deg,var(--acc),var(--acc2))}
.row{display:flex;justify-content:space-between;align-items:center;font-size:12px;color:var(--dim)}
#state{font-weight:700;color:var(--txt);letter-spacing:.06em}
#start{margin-top:auto;height:46px;border-radius:12px;background:var(--panel2);border:1px solid var(--line);font-weight:800;letter-spacing:.12em}
#start:active,#start.on{background:var(--acc);border-color:var(--acc)}
#steer{grid-area:steer;position:relative;border-radius:22px;background:radial-gradient(circle at 50% 55%,#1a2031,#10131c 70%);border:1px solid var(--line);overflow:hidden;display:flex;align-items:center;justify-content:center;min-height:0}
#wheel{width:min(78%,230px);aspect-ratio:1;transition:transform .05s linear;pointer-events:none}
#knob{position:absolute;width:64px;height:64px;margin:-32px 0 0 -32px;border-radius:50%;border:2px solid var(--acc);background:rgba(255,90,42,.18);display:none;pointer-events:none}
.hint{position:absolute;bottom:10px;left:0;right:0;text-align:center;color:var(--dim);font-size:12px;pointer-events:none}
#pedals{grid-area:pedals;display:grid;gap:10px;grid-template-columns:1fr 1.25fr;grid-template-rows:auto 1fr;grid-template-areas:"nitro nitro" "brake gas";min-height:0}
.pd{border-radius:20px;border:1px solid var(--line);background:var(--panel);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:6px;font-weight:800;letter-spacing:.12em;transition:transform .05s,background .05s;min-height:0}
.pd svg{width:34px;height:34px;opacity:.85}
.pd.on{transform:scale(.97)}
#gas{grid-area:gas;background:linear-gradient(180deg,#1d3324,#142019)}
#gas.on{background:linear-gradient(180deg,#2f8f55,#1e5a37)}
#brake{grid-area:brake;background:linear-gradient(180deg,#3a1b20,#221214)}
#brake.on{background:linear-gradient(180deg,#b3333f,#6e1f27)}
#nitro{grid-area:nitro;height:64px;flex-direction:row;background:linear-gradient(90deg,#20263a,#1a1f30)}
#nitro.on{background:linear-gradient(90deg,var(--acc),var(--acc2));color:#1a0d06}
#toast{position:fixed;left:50%;top:56px;transform:translateX(-50%);background:var(--panel2);border:1px solid var(--line);padding:8px 14px;border-radius:10px;font-size:13px;opacity:0;transition:opacity .3s;pointer-events:none;z-index:9}
#toast.show{opacity:1}
#keys{display:none}
#kick{position:fixed;inset:0;background:rgba(6,8,12,.86);display:none;flex-direction:column;align-items:center;justify-content:center;gap:16px;z-index:8;text-align:center;padding:20px}
#kick.show{display:flex}
#kick button{height:52px;padding:0 28px;border-radius:12px;background:var(--acc);font-weight:800;letter-spacing:.1em}
.pill{flex-shrink:1;min-width:0}
@media (max-width:560px){.ib{padding:0 7px;font-size:11px;min-width:0}.brand{font-size:13px}header{gap:6px}}
@media (hover:hover) and (pointer:fine){#keys{display:block}.hint.touch{display:none}}
</style></head><body>
<div id="app">
 <header>
  <div class="brand">TURBO <b>RUSH</b></div>
  <div class="pill" id="conn"><i class="dot"></i><span id="ctext">connecting…</span></div>
  <div class="sp"></div>
  <button class="ib" id="snd" title="Engine sound">SOUND</button>
  <button class="ib" id="tiltb" title="Steer by tilting the phone">TILT</button>
  <button class="ib" id="fs" title="Fullscreen">FULL</button>
  <a class="ib" href="/ota" title="Firmware update">OTA</a>
 </header>
 <section id="steer">
  <svg id="wheel" viewBox="0 0 200 200" aria-hidden="true">
   <circle cx="100" cy="100" r="86" fill="none" stroke="#3a4258" stroke-width="18"/>
   <circle cx="100" cy="100" r="86" fill="none" stroke="#596482" stroke-width="2"/>
   <path d="M100 14 a86 86 0 0 1 14 1.2" stroke="#ff5a2a" stroke-width="18" fill="none"/>
   <circle cx="100" cy="100" r="22" fill="#2a3144"/>
   <path d="M22 108 L78 100 M122 100 L178 108 M100 122 L100 182" stroke="#3a4258" stroke-width="16" stroke-linecap="round"/>
   <text x="100" y="105" fill="#8b94aa" font-size="14" font-weight="800" text-anchor="middle" font-family="sans-serif">TR</text>
  </svg>
  <div id="knob"></div>
  <div class="hint touch">drag left / right to steer</div>
  <div class="hint" id="keys">Keys: ← → / A D steer · ↑ W gas · ↓ S brake · Space nitro · Enter start/pause</div>
 </section>
 <section id="dash">
  <div class="row"><span id="state">CONNECTING</span><span id="best">BEST 0</span></div>
  <div class="spd"><span id="kmh">0</span><small>KM/H</small></div>
  <div class="stats">
   <div><span>TIME</span><b id="tval">--</b></div>
   <div><span>SCORE</span><b id="score">0</b></div>
   <div><span>LAP</span><b id="lap">-</b></div>
  </div>
  <div class="row"><span>NITRO</span><span id="npct">100%</span></div>
  <div class="bar" id="nbar"><i id="nfill"></i></div>
  <button id="start">START / PAUSE</button>
 </section>
 <section id="pedals">
  <button class="pd" id="nitro"><svg viewBox="0 0 24 24"><path fill="currentColor" d="M13 2 4 14h7l-1 8 9-12h-7z"/></svg>NITRO</button>
  <button class="pd" id="brake"><svg viewBox="0 0 24 24"><rect x="5" y="4" width="14" height="16" rx="3" fill="none" stroke="currentColor" stroke-width="2.5"/><path d="M8 9h8M8 13h8" stroke="currentColor" stroke-width="2.5"/></svg>BRAKE</button>
  <button class="pd" id="gas"><svg viewBox="0 0 24 24"><rect x="7" y="2" width="10" height="20" rx="3" fill="none" stroke="currentColor" stroke-width="2.5"/><path d="M10 7v10M14 7v10" stroke="currentColor" stroke-width="2"/></svg>GAS</button>
 </section>
</div>
<div id="toast"></div>
<div id="kick"><div style="font-size:18px;font-weight:700">Another device is driving</div><div style="color:var(--dim)">Only one controller at a time.</div><button id="take">TAKE CONTROL</button></div>
<script>
"use strict";
const $=id=>document.getElementById(id);
const clamp=(v,a,b)=>v<a?a:v>b?b:v;
const ID=(Math.random()*30000|0)+1;
let seq=Math.random()*200|0;
const touch={steer:null,gas:0,brake:0,nitro:0};
const kb={};
let tiltOn=false,tiltSteer=0,tiltSeen=false,gpSteer=0,gpGas=0,gpBrake=0,gpNitro=0,gpStart=false;
let cur={steer:0,gas:0,brake:0,nitro:0};
let T={kmh:0,time:0,score:0,nitro:100,state:-1,lap:0,flags:0,best:0};
let rtt=0;

function toast(t){const e=$('toast');e.textContent=t;e.classList.add('show');clearTimeout(toast.h);toast.h=setTimeout(()=>e.classList.remove('show'),2200);}

/* ---------------- steering: floating stick ---------------- */
const zone=$('steer'),knob=$('knob'),wheel=$('wheel');
let sp=null;
zone.addEventListener('pointerdown',e=>{if(sp)return;audioInit();sp={id:e.pointerId,x0:e.clientX};
 try{zone.setPointerCapture(e.pointerId)}catch(_){}
 const r=zone.getBoundingClientRect();knob.style.display='block';knob.style.left=(e.clientX-r.left)+'px';knob.style.top=(e.clientY-r.top)+'px';
 touch.steer=0;tick();e.preventDefault();});
zone.addEventListener('pointermove',e=>{if(!sp||e.pointerId!==sp.id)return;
 const range=Math.max(55,Math.min(110,zone.clientWidth*0.28));
 touch.steer=clamp((e.clientX-sp.x0)/range,-1,1);
 const r=zone.getBoundingClientRect();knob.style.left=(sp.x0-r.left+touch.steer*range)+'px';tick();});
function endSteer(e){if(sp&&e.pointerId===sp.id){sp=null;touch.steer=null;knob.style.display='none';tick();}}
['pointerup','pointercancel','lostpointercapture'].forEach(t=>zone.addEventListener(t,endSteer));

/* ---------------- pedals & buttons ---------------- */
function hold(id,key){const el=$(id);
 const on=e=>{audioInit();touch[key]=1;el.classList.add('on');try{el.setPointerCapture(e.pointerId)}catch(_){}tick();e.preventDefault();};
 const off=()=>{touch[key]=0;el.classList.remove('on');tick();};
 el.addEventListener('pointerdown',on);['pointerup','pointercancel','lostpointercapture'].forEach(t=>el.addEventListener(t,off));
 el.addEventListener('contextmenu',e=>e.preventDefault());}
hold('gas','gas');hold('brake','brake');hold('nitro','nitro');
function pressStart(){seq=(seq+1)&255;$('start').classList.add('on');setTimeout(()=>$('start').classList.remove('on'),120);audioInit();tick(true);}
$('start').addEventListener('pointerdown',e=>{pressStart();e.preventDefault();});

/* ---------------- keyboard ---------------- */
const KEYMAP={ArrowLeft:'l',KeyA:'l',ArrowRight:'r',KeyD:'r',ArrowUp:'g',KeyW:'g',ArrowDown:'b',KeyS:'b',Space:'n',ShiftLeft:'n',ShiftRight:'n',KeyN:'n'};
addEventListener('keydown',e=>{if(e.code==='Enter'||e.code==='KeyP'||e.code==='Escape'){if(!e.repeat)pressStart();e.preventDefault();return;}
 const k=KEYMAP[e.code];if(k){kb[k]=1;audioInit();tick();e.preventDefault();}});
addEventListener('keyup',e=>{const k=KEYMAP[e.code];if(k){kb[k]=0;tick();e.preventDefault();}});
addEventListener('blur',()=>{for(const k in kb)kb[k]=0;tick();});

/* ---------------- tilt ---------------- */
function onTilt(e){if(e.beta==null)return;tiltSeen=true;
 const a=(screen.orientation&&screen.orientation.angle)||window.orientation||0;
 let v=a===90?e.beta:(a===-90||a===270)?-e.beta:e.gamma;tiltSteer=clamp(v/28,-1,1);}
$('tiltb').addEventListener('click',async()=>{
 if(tiltOn){tiltOn=false;$('tiltb').classList.remove('on');removeEventListener('deviceorientation',onTilt);return;}
 try{if(typeof DeviceOrientationEvent!=='undefined'&&DeviceOrientationEvent.requestPermission){if(await DeviceOrientationEvent.requestPermission()!=='granted')throw 0;}}catch(_){toast('Tilt permission denied');return;}
 tiltOn=true;tiltSeen=false;$('tiltb').classList.add('on');addEventListener('deviceorientation',onTilt);
 setTimeout(()=>{if(tiltOn&&!tiltSeen){toast('No tilt sensor data (browser may block it on http). Use the wheel.');tiltOn=false;$('tiltb').classList.remove('on');}},1500);});

/* ---------------- gamepad ---------------- */
function pollPad(){const gps=navigator.getGamepads?navigator.getGamepads():[];let g=null;for(const p of gps)if(p&&p.connected){g=p;break;}
 if(!g){gpSteer=gpGas=gpBrake=gpNitro=0;return;}
 const b=i=>g.buttons[i]?g.buttons[i].value:0;const ax=g.axes[0]||0;
 gpSteer=Math.abs(ax)>0.12?ax:(b(15)-b(14));
 gpGas=Math.max(b(7),b(0),b(12));gpBrake=Math.max(b(6),b(1),b(13));gpNitro=Math.max(b(2),b(3),b(4),b(5));
 const st=b(9)>0.5;if(st&&!gpStart)pressStart();gpStart=st;}
addEventListener('gamepadconnected',e=>toast('Gamepad: '+e.gamepad.id.slice(0,40)));

/* ---------------- combine & send ---------------- */
function combine(){let s=0;
 if(touch.steer!==null)s=touch.steer;else if(tiltOn)s=tiltSteer;else if(gpSteer)s=gpSteer;else s=(kb.r?1:0)-(kb.l?1:0);
 return{steer:clamp(s,-1,1),gas:Math.max(touch.gas,kb.g?1:0,gpGas),brake:(touch.brake||kb.b||gpBrake>0.3)?1:0,nitro:(touch.nitro||kb.n||gpNitro>0.5)?1:0};}
function msg(){return'c,'+ID+','+Math.round(cur.steer*100)+','+Math.round(cur.gas*100)+','+cur.brake+','+cur.nitro+','+seq;}
let ws=null,wsOpen=false,wsFailed=false,kicked=false,lastMsg='',lastSend=0,httpBusy=false,lastTele=0;
function kick(){if(kicked)return;kicked=true;$('kick').classList.add('show');}
$('take').addEventListener('click',()=>{kicked=false;$('kick').classList.remove('show');audioInit();if(!wsOpen)connect();});
function tick(force){cur=combine();wheel.style.transform='rotate('+(cur.steer*110)+'deg)';
 if(kicked)return;
 const m=msg(),now=performance.now();if(!force&&m===lastMsg&&now-lastSend<90)return;lastMsg=m;lastSend=now;
 if(wsOpen&&ws.readyState===1){try{ws.send(m)}catch(_){}}else if(!wsOpen&&wsFailed)httpSend(m);}
function httpSend(m){if(httpBusy)return;httpBusy=true;const t0=performance.now();
 fetch('/c?m='+encodeURIComponent(m),{cache:'no-store'}).then(r=>r.text()).then(t=>{rtt=Math.round(performance.now()-t0);onData(t);setConn();})
 .catch(()=>{}).finally(()=>{httpBusy=false;});}
function connect(){if(!location.hostname){setConn();return;}
 if(ws&&ws.readyState<2)return;
 try{ws=new WebSocket('ws://'+location.hostname+':81/');}catch(_){wsFailed=true;setTimeout(connect,2000);return;}
 let opened=false;
 ws.onopen=()=>{opened=true;wsOpen=true;setConn();tick(true);};
 ws.onmessage=e=>onData(e.data);
 ws.onclose=e=>{wsOpen=false;if(!opened)wsFailed=true;setConn();if(e.code===4001){kick();return;}if(!kicked)setTimeout(connect,1500);};
 ws.onerror=()=>{try{ws.close()}catch(_){}};}
setInterval(()=>{if(wsOpen&&ws.readyState===1){try{ws.send('p,'+(Date.now()%1e6))}catch(_){}}},2000);
function setConn(){const c=$('conn'),fresh=performance.now()-lastTele<1500;
 c.className='pill'+(wsOpen?' ws':fresh?' http':'');
 $('ctext').textContent=kicked?'taken over':wsOpen?('live · '+rtt+' ms'):fresh?('http · '+rtt+' ms'):'offline';}

/* ---------------- telemetry ---------------- */
const STATES=['TITLE','GET READY','RACING','PAUSED','GAME OVER'];
function onData(txt){lastTele=performance.now();
 for(const line of String(txt).split(';')){const p=line.split(',');
  if(p[0]==='t'&&p.length>=9){T={kmh:+p[1],time:+p[2]/10,score:+p[3],nitro:+p[4],state:+p[5],lap:+p[6],flags:+p[7],best:+p[8]};show();}
  else if(p[0]==='e')events(+p[1]);
  else if(p[0]==='q'){rtt=((Date.now()%1e6)-(+p[1])+1e6)%1e6;setConn();}
  else if(p[0]==='b'&&!wsOpen)kick();}}
function show(){$('kmh').textContent=T.kmh;$('tval').textContent=T.state>=1?Math.ceil(T.time):'--';
 $('tval').classList.toggle('low',T.state===2&&T.time<10);
 $('score').textContent=T.score;$('lap').textContent=T.lap>0?T.lap:'-';$('best').textContent='BEST '+T.best;
 $('state').textContent=STATES[T.state]||'—';$('npct').textContent=T.nitro+'%';
 $('nfill').style.transform='scaleX('+(T.nitro/100)+')';$('nbar').classList.toggle('on',!!(T.flags&1));engine();}
function flash(cls){const d=$('dash');d.classList.add(cls);setTimeout(()=>d.classList.remove(cls),250);}
function events(m){
 if(m&1){flash('hit');sfxCrash();if(navigator.vibrate)navigator.vibrate([90,40,60]);}
 if(m&2){flash('cp');chime([660,880,1320]);}
 if(m&4)sweep(500,1400,.18,'triangle',.18);
 if(m&8)whoosh();
 if(m&16)blip(1500,.04,'sine',.07);
 if(m&32)chime([523,392,262],.22,'triangle');
 if(m&64)blip(440,.16,'square',.12);
 if(m&128)blip(880,.45,'square',.14);
 if(m&256)setTimeout(()=>chime([523,659,784,1047],.12),700);}

/* ---------------- sound (Web Audio) ---------------- */
let ac=null,master=null,eng=null,noiseBuf=null,muted=false;
try{muted=localStorage.getItem('tr_mute')==='1'}catch(_){}
function sndBtn(){$('snd').classList.toggle('on',!muted);$('snd').textContent=muted?'MUTED':'SOUND';}
sndBtn();
$('snd').addEventListener('click',()=>{muted=!muted;try{localStorage.setItem('tr_mute',muted?'1':'0')}catch(_){}sndBtn();audioInit();if(master)master.gain.value=muted?0:.6;});
function audioInit(){if(ac){if(ac.state==='suspended')ac.resume();return;}
 const AC=window.AudioContext||window.webkitAudioContext;if(!AC)return;ac=new AC();
 master=ac.createGain();master.gain.value=muted?0:.6;master.connect(ac.destination);
 noiseBuf=ac.createBuffer(1,ac.sampleRate,ac.sampleRate);const d=noiseBuf.getChannelData(0);for(let i=0;i<d.length;i++)d[i]=Math.random()*2-1;
 const o1=ac.createOscillator(),o2=ac.createOscillator(),f=ac.createBiquadFilter(),g=ac.createGain();
 o1.type='sawtooth';o2.type='square';f.type='lowpass';f.frequency.value=700;f.Q.value=4;g.gain.value=0;
 o1.connect(f);o2.connect(f);f.connect(g);g.connect(master);o1.start();o2.start();
 const n=ac.createBufferSource();n.buffer=noiseBuf;n.loop=true;const nf=ac.createBiquadFilter();nf.type='bandpass';nf.Q.value=.8;const ng=ac.createGain();ng.gain.value=0;
 n.connect(nf);nf.connect(ng);ng.connect(master);n.start();
 eng={o1,o2,f,g,nf,ng};}
const GEARS=[0,45,85,125,165,205,250,330];
function engine(){if(!eng)return;const t=ac.currentTime,k=T.kmh;let gi=0;while(gi<GEARS.length-2&&k>=GEARS[gi+1])gi++;
 const rpm=clamp((k-GEARS[gi])/(GEARS[gi+1]-GEARS[gi]),0,1)*0.8+(cur.gas?0.2:0.05);
 const live=T.state===1||T.state===2,base=34+rpm*62+gi*4;
 eng.o1.frequency.setTargetAtTime(base,t,.05);eng.o2.frequency.setTargetAtTime(base*.501,t,.05);
 eng.f.frequency.setTargetAtTime(380+rpm*1500+(T.flags&1?900:0),t,.08);
 eng.g.gain.setTargetAtTime(live?(.05+.06*cur.gas+.05*rpm):0,t,.12);
 eng.nf.frequency.setTargetAtTime(T.flags&1?2600:350,t,.1);
 eng.ng.gain.setTargetAtTime(live?((T.flags&1?.12:0)+(T.flags&4&&k>20?.1:0)):0,t,.06);}
function blip(fr,dur,type,vol,to){if(!ac||muted)return;const t=ac.currentTime,o=ac.createOscillator(),g=ac.createGain();
 o.type=type||'square';o.frequency.setValueAtTime(fr,t);if(to)o.frequency.exponentialRampToValueAtTime(to,t+dur);
 g.gain.setValueAtTime(vol||.15,t);g.gain.exponentialRampToValueAtTime(.001,t+dur);o.connect(g);g.connect(master);o.start(t);o.stop(t+dur+.02);}
function sweep(a,b,dur,type,vol){blip(a,dur,type,vol,b);}
function chime(notes,step,type){notes.forEach((n,i)=>setTimeout(()=>blip(n,.18,type||'square',.12),i*(step||.09)*1000));}
function noise(dur,fr,vol,q){if(!ac||muted)return;const t=ac.currentTime,s=ac.createBufferSource(),f=ac.createBiquadFilter(),g=ac.createGain();
 s.buffer=noiseBuf;f.type='bandpass';f.frequency.setValueAtTime(fr,t);f.Q.value=q||1;g.gain.setValueAtTime(vol,t);g.gain.exponentialRampToValueAtTime(.001,t+dur);
 s.connect(f);f.connect(g);g.connect(master);s.start(t);s.stop(t+dur+.02);return f;}
function sfxCrash(){noise(.45,700,.5,.6);blip(110,.35,'sawtooth',.25,40);}
function whoosh(){const f=noise(.35,600,.25,2);if(f)f.frequency.exponentialRampToValueAtTime(3000,ac.currentTime+.3);}

/* ---------------- misc ---------------- */
$('fs').addEventListener('click',()=>{const d=document.documentElement;
 if(!document.fullscreenElement){(d.requestFullscreen||d.webkitRequestFullscreen||function(){}).call(d);try{screen.orientation.lock('landscape').catch(()=>{})}catch(_){}}
 else (document.exitFullscreen||document.webkitExitFullscreen).call(document);});
document.addEventListener('visibilitychange',()=>{if(document.hidden){touch.gas=touch.brake=touch.nitro=0;touch.steer=null;for(const k in kb)kb[k]=0;tick(true);}});
document.addEventListener('contextmenu',e=>e.preventDefault());
function loop(){pollPad();tick();requestAnimationFrame(loop);}
setInterval(()=>{tick();setConn();},50);
requestAnimationFrame(loop);
connect();
</script></body></html>)HTML";

static const char OTA_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Turbo Rush OTA</title>
<style>body{font:15px system-ui,sans-serif;background:#0b0d14;color:#eef1f8;max-width:460px;margin:40px auto;padding:0 18px}
.card{background:#141824;border:1px solid #2a3144;border-radius:16px;padding:20px}
h2{margin:0 0 6px}p{color:#8b94aa;margin:0 0 16px}input{width:100%;margin-bottom:14px;color:#eef1f8}
button{width:100%;height:44px;border:0;border-radius:10px;background:#ff5a2a;color:#fff;font-weight:700;font-size:15px}
progress{width:100%;height:14px;margin-top:14px}#m{margin-top:10px;min-height:20px}a{color:#ff8a5a}</style></head>
<body><div class="card"><h2>Firmware update</h2><p>Upload a compiled <b>.bin</b> (Arduino IDE: Sketch &rarr; Export Compiled Binary).</p>
<form id="f" method="POST" action="/update" enctype="multipart/form-data">
<input type="file" name="firmware" accept=".bin" required><button type="submit">Upload &amp; Reboot</button></form>
<progress id="p" max="100" value="0" hidden></progress><div id="m"></div></div>
<p style="margin-top:16px"><a href="/">&larr; Back to the game pad</a></p>
<script>
const f=document.getElementById('f'),p=document.getElementById('p'),m=document.getElementById('m');
f.addEventListener('submit',e=>{e.preventDefault();const x=new XMLHttpRequest();x.open('POST','/update');
x.upload.onprogress=ev=>{if(ev.lengthComputable){p.hidden=false;p.value=ev.loaded*100/ev.total;m.textContent='Uploading '+Math.round(p.value)+'%';}};
x.onload=()=>{m.textContent=x.responseText;if(x.status===200&&/OK/.test(x.responseText)){m.textContent+=' Reconnecting in 10 s...';setTimeout(()=>location.href='/',10000);}};
x.onerror=()=>{m.textContent='Upload failed (connection lost).';};x.send(new FormData(f));});
</script></body></html>)HTML";
