// สร้างจาก host/dashboard.html (ฟอนต์ระบบล้วน ไม่มี CDN) — regen เมื่อแก้ dashboard
const char INDEX_HTML[] PROGMEM = R"HTMLDOC(
<!DOCTYPE html>
<html lang="th">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#16a34a">
<title>เรียกคิว</title>
<style>
  :root{
    --bg:#f5f5f4; --surface:#ffffff; --surface-2:#fafaf9;
    --border:#e7e5e4; --border-2:#eceae8;
    --ink:#1c1917; --muted:#78716c; --faint:#a8a29e;
    --accent:#16a34a; --accent-ink:#ffffff; --accent-soft:#dcfce7; --accent-line:#bbf7d0;
    --warn:#d97706; --warn-soft:#fef3c7;
    --danger:#e11d48;
    --shadow:0 1px 2px rgba(28,25,23,.04), 0 8px 24px -12px rgba(28,25,23,.12);
    --font:system-ui,-apple-system,"Segoe UI",Roboto,"Noto Sans Thai","Thonburi","Helvetica Neue",Arial,sans-serif;
    --r:16px; --r-sm:11px;
  }
  @media (prefers-color-scheme: dark){
    :root{
      --bg:#17171a; --surface:#212124; --surface-2:#1b1b1e;
      --border:#333338; --border-2:#2b2b2f;
      --ink:#f4f4f5; --muted:#a1a1aa; --faint:#71717a;
      --accent:#22c55e; --accent-ink:#052e16; --accent-soft:#14351f; --accent-line:#1f5133;
      --warn:#f59e0b; --warn-soft:#3a2c0c;
      --danger:#fb7185;
      --shadow:0 1px 2px rgba(0,0,0,.3), 0 10px 30px -14px rgba(0,0,0,.6);
    }
  }
  *{box-sizing:border-box;margin:0;padding:0}
  html{-webkit-text-size-adjust:100%}
  body{
    font-family:var(--font); color:var(--ink); background:var(--bg);
    -webkit-font-smoothing:antialiased; line-height:1.45; font-size:16px;
    padding:max(16px,env(safe-area-inset-top)) 16px calc(24px + env(safe-area-inset-bottom));
  }
  .wrap{max-width:1080px;margin:0 auto}

  /* header */
  header{display:flex;align-items:center;gap:12px;padding:6px 2px 18px}
  .mark{width:38px;height:38px;border-radius:11px;flex:none;display:grid;place-items:center;
    background:var(--accent);color:var(--accent-ink);font-size:19px;font-weight:600}
  .htext h1{font-size:1.15rem;font-weight:650;letter-spacing:-.01em;line-height:1.1}
  .htext p{font-size:.78rem;color:var(--faint);margin-top:1px}
  .grow{flex:1}
  .status{display:inline-flex;align-items:center;gap:7px;padding:7px 12px;border-radius:100px;
    background:var(--surface);border:1px solid var(--border);font-size:.8rem;font-weight:500;color:var(--muted);white-space:nowrap}
  .status .dot{width:8px;height:8px;border-radius:50%;background:var(--danger);flex:none}
  .status.ok{color:var(--ink)}
  .status.ok .dot{background:var(--accent)}
  .ghost{width:38px;height:38px;border-radius:10px;border:1px solid var(--border);background:var(--surface);
    color:var(--muted);font-size:1.05rem;cursor:pointer;display:grid;place-items:center;transition:.15s;flex:none}
  .ghost:hover{color:var(--ink);border-color:var(--faint)}
  .ghost:active{transform:scale(.93)}

  .offline{margin:0 2px 14px;padding:11px 14px;border-radius:var(--r-sm);font-size:.85rem;
    background:var(--warn-soft);color:var(--warn);display:none;align-items:center;gap:8px}
  .offline.show{display:flex}

  /* layout */
  .grid{display:grid;gap:16px;grid-template-columns:1fr}
  @media (min-width:760px){ .grid{grid-template-columns:320px 1fr;align-items:start} }
  @media (min-width:1000px){ .grid{grid-template-columns:360px 1fr;gap:20px} }

  .card{background:var(--surface);border:1px solid var(--border);border-radius:var(--r);box-shadow:var(--shadow)}
  .pad{padding:18px}
  @media (min-width:1000px){ .pad{padding:22px} }
  .caption{font-size:.72rem;font-weight:600;letter-spacing:.08em;text-transform:uppercase;color:var(--faint)}

  /* keypad panel */
  @media (min-width:760px){ .callpanel{position:sticky;top:14px} }
  .readout{margin:14px 0 16px;height:84px;border-radius:12px;background:var(--surface-2);border:1px solid var(--border-2);
    display:flex;align-items:center;justify-content:center;position:relative}
  .readout .n{font-size:3rem;font-weight:680;letter-spacing:.01em;font-variant-numeric:tabular-nums;line-height:1}
  .readout .n.empty{color:var(--faint)}
  .keys{display:grid;grid-template-columns:repeat(3,1fr);gap:9px}
  .key{height:60px;border:1px solid var(--border);border-radius:12px;background:var(--surface);color:var(--ink);
    font-family:inherit;font-size:1.45rem;font-weight:500;cursor:pointer;transition:transform .07s,background .12s,border-color .12s;
    font-variant-numeric:tabular-nums}
  .key:hover{background:var(--surface-2)}
  .key:active{transform:scale(.95);background:var(--border-2)}
  .key.util{font-size:1.15rem;color:var(--muted)}
  .call-btn{margin-top:11px;width:100%;height:56px;border:none;border-radius:13px;cursor:pointer;
    background:var(--accent);color:var(--accent-ink);font-family:inherit;font-size:1.05rem;font-weight:600;letter-spacing:.01em;
    display:flex;align-items:center;justify-content:center;gap:8px;transition:transform .1s,filter .15s}
  .call-btn:hover{filter:brightness(1.05)}
  .call-btn:active{transform:translateY(1px)}
  .call-btn:disabled{opacity:.45;cursor:not-allowed}
  .hint{margin-top:12px;font-size:.76rem;color:var(--faint);text-align:center;line-height:1.5}

  /* monitor */
  .stack{display:flex;flex-direction:column;gap:16px}
  @media (min-width:1000px){ .stack{gap:20px} }
  .sec-head{display:flex;align-items:center;justify-content:space-between;margin-bottom:14px}
  .count{font-size:.82rem;font-weight:600;color:var(--accent);background:var(--accent-soft);
    border:1px solid var(--accent-line);padding:2px 10px;border-radius:100px}

  .queue{display:grid;gap:10px;grid-template-columns:repeat(auto-fill,minmax(96px,1fr))}
  .qcard{position:relative;border:1px solid var(--border);border-radius:13px;padding:14px 12px 11px;background:var(--surface-2);
    animation:pop .28s cubic-bezier(.2,.9,.3,1.2) both}
  .qcard .qn{font-size:2rem;font-weight:680;line-height:1;font-variant-numeric:tabular-nums}
  .qcard .qt{margin-top:6px;font-size:.74rem;color:var(--muted);font-variant-numeric:tabular-nums}
  .qcard .x{position:absolute;top:6px;right:6px;width:24px;height:24px;border-radius:7px;border:1px solid var(--border);
    background:var(--surface);color:var(--faint);font-size:.8rem;cursor:pointer;display:grid;place-items:center;transition:.15s;line-height:1}
  .qcard .x:hover{color:var(--danger);border-color:var(--danger)}
  .qcard.warn{border-color:var(--warn);background:var(--warn-soft)}
  .qcard.warn .qt,.qcard.warn .qn{color:var(--warn)}
  .qcard.leaving{animation:leave .4s forwards}

  .empty{padding:30px 14px;text-align:center;color:var(--faint);font-size:.9rem}
  .empty .big{font-size:1.6rem;display:block;margin-bottom:6px;opacity:.7}

  .feed{display:flex;flex-direction:column}
  .ev{display:flex;align-items:center;gap:11px;padding:11px 2px;border-top:1px solid var(--border-2);font-size:.9rem}
  .ev:first-child{border-top:none}
  .ev .ico{width:9px;height:9px;border-radius:50%;flex:none}
  .ev.ack .ico{background:var(--accent)}
  .ev.call .ico{background:var(--faint)}
  .ev.cancel .ico{background:var(--danger)}
  .ev .txt{flex:1}
  .ev .txt b{font-weight:650;font-variant-numeric:tabular-nums}
  .ev .ago{color:var(--faint);font-size:.76rem;font-variant-numeric:tabular-nums;white-space:nowrap}

  /* toast */
  #toasts{position:fixed;left:50%;bottom:calc(20px + env(safe-area-inset-bottom));transform:translateX(-50%);
    z-index:50;display:flex;flex-direction:column;gap:9px;align-items:center;pointer-events:none;width:calc(100% - 32px);max-width:380px}
  .toast{width:100%;display:flex;align-items:center;gap:11px;padding:13px 16px;border-radius:13px;
    background:var(--accent);color:var(--accent-ink);box-shadow:0 12px 34px -10px rgba(22,163,74,.5);
    font-weight:550;animation:tin .35s cubic-bezier(.2,.9,.3,1.2)}
  .toast .b{width:26px;height:26px;border-radius:8px;display:grid;place-items:center;background:rgba(255,255,255,.22);font-size:.95rem;flex:none}
  .toast b{font-weight:700}
  .toast.out{animation:tout .35s forwards}

  @keyframes pop{from{opacity:0;transform:scale(.9)}to{opacity:1;transform:none}}
  @keyframes leave{to{opacity:0;transform:scale(.85)}}
  @keyframes tin{from{opacity:0;transform:translateY(16px)}to{opacity:1;transform:none}}
  @keyframes tout{to{opacity:0;transform:translateY(8px)}}
  @media (prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="mark">◉</div>
    <div class="htext"><h1>เรียกคิว</h1><p>ร้าน #<span id="shop">1</span></p></div>
    <div class="grow"></div>
    <div class="status" id="conn"><span class="dot"></span><span id="conntxt">เชื่อมต่อ…</span></div>
    <button class="ghost" id="mute" title="เสียงแจ้งเตือน">🔔</button>
  </header>

  <div class="offline" id="offline">ไม่พบ base station — ตรวจการเชื่อมต่อ</div>

  <div class="grid">
    <!-- call -->
    <section class="card pad callpanel">
      <div class="caption">เรียกคิวใหม่</div>
      <div class="readout"><span class="n empty" id="readout">—</span></div>
      <div class="keys" id="keys"></div>
      <button class="call-btn" id="callBtn" disabled>เรียกคิว</button>
      <p class="hint">พิมพ์เลข 1–255 แล้วกดเรียก · base ยิงซ้ำให้จนส่งถึง</p>
    </section>

    <!-- monitor -->
    <div class="stack">
      <section class="card pad">
        <div class="sec-head"><div class="caption">กำลังรอ</div><span class="count" id="qcount">0</span></div>
        <div class="queue" id="queue"></div>
      </section>
      <section class="card pad">
        <div class="caption" style="margin-bottom:6px">กิจกรรมล่าสุด</div>
        <div class="feed" id="feed"></div>
      </section>
    </div>
  </div>
</div>
<div id="toasts"></div>

<script>
const $=s=>document.querySelector(s);
let typed="", muted=localStorage.getItem("qmute")==="1", lastEid=0, firstLoad=true;

/* keypad */
["1","2","3","4","5","6","7","8","9","C","0","⌫"].forEach(k=>{
  const b=document.createElement("button");
  b.className="key"+(k==="C"||k==="⌫"?" util":""); b.textContent=k;
  b.onclick=()=>press(k); $("#keys").appendChild(b);
});
function press(k){
  if(k==="C")typed="";
  else if(k==="⌫")typed=typed.slice(0,-1);
  else{ let n=(typed+k).replace(/^0+/,""); if(n.length<=3 && parseInt(n||"0",10)<=255) typed=n; }
  const r=$("#readout"); r.textContent=typed===""?"—":typed; r.classList.toggle("empty",typed==="");
  $("#callBtn").disabled = typed==="" || parseInt(typed,10)<1;
}
document.addEventListener("keydown",e=>{
  if(e.key>="0"&&e.key<="9")press(e.key);
  else if(e.key==="Backspace")press("⌫");
  else if(e.key==="Escape")press("C");
  else if(e.key==="Enter")doCall();
});

/* actions */
async function post(path,id){
  try{ const r=await fetch(path,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({id})}); return await r.json(); }
  catch(e){ return {ok:false}; }
}
async function doCall(){ const n=parseInt(typed,10); if(!(n>=1&&n<=255))return; await post("/call",n); press("C"); poll(); }
async function cancel(id){ const el=document.querySelector('.qcard[data-id="'+id+'"]'); if(el)el.classList.add("leaving"); await post("/cancel",id); setTimeout(poll,200); }
$("#callBtn").onclick=doCall;

/* mute + chime */
function renderMute(){ $("#mute").textContent=muted?"🔕":"🔔"; $("#mute").style.opacity=muted?.5:1; }
$("#mute").onclick=()=>{ muted=!muted; localStorage.setItem("qmute",muted?"1":"0"); renderMute(); if(!muted)chime(); };
renderMute();
let actx;
function chime(){ if(muted)return;
  try{ actx=actx||new (window.AudioContext||window.webkitAudioContext)(); const t=actx.currentTime;
    [[880,0],[1320,.11]].forEach(([f,d])=>{ const o=actx.createOscillator(),g=actx.createGain();
      o.type="sine";o.frequency.value=f;o.connect(g);g.connect(actx.destination);
      g.gain.setValueAtTime(0,t+d);g.gain.linearRampToValueAtTime(.2,t+d+.02);g.gain.exponentialRampToValueAtTime(.001,t+d+.3);
      o.start(t+d);o.stop(t+d+.32); }); }catch(e){}
}
function toast(id){ const t=document.createElement("div"); t.className="toast";
  t.innerHTML='<div class="b">🔔</div><div>ลูกค้ารับทราบ · <b>คิว '+id+'</b></div>'; $("#toasts").appendChild(t);
  setTimeout(()=>{t.classList.add("out");setTimeout(()=>t.remove(),350);},3200);
}

/* format */
function fmt(s){ if(s<60)return s+" วิ"; const m=Math.floor(s/60); if(m<60)return m+" นาที"; return Math.floor(m/60)+" ชม"; }
const EV={ack:"ack",call:"call",cancel:"cancel"};
const EVT={ack:"รับทราบ",call:"เรียก",cancel:"ยกเลิก"};

/* render */
function render(st){
  const conn=$("#conn"); conn.classList.toggle("ok",st.connected);
  $("#conntxt").textContent=st.connected?"เชื่อมต่อแล้ว":"ไม่พบบอร์ด";
  $("#offline").classList.toggle("show",!st.connected);

  const q=$("#queue"); $("#qcount").textContent=st.active.length;
  if(!st.active.length){ q.innerHTML='<div class="empty" style="grid-column:1/-1"><span class="big">✓</span>ไม่มีคิวที่กำลังรอ</div>'; }
  else{
    const have=new Set(st.active.map(a=>a.id));
    [...q.querySelectorAll(".qcard")].forEach(el=>{ if(!have.has(+el.dataset.id)&&!el.classList.contains("leaving"))el.remove(); });
    st.active.forEach(a=>{
      let el=q.querySelector('.qcard[data-id="'+a.id+'"]');
      if(!el){ el=document.createElement("div"); el.className="qcard"; el.dataset.id=a.id;
        el.innerHTML='<button class="x" title="ยกเลิก">✕</button><div class="qn"></div><div class="qt"></div>';
        el.querySelector(".x").onclick=()=>cancel(a.id); q.appendChild(el); }
      el.classList.toggle("warn",a.warn);
      el.querySelector(".qn").textContent=a.id;
      el.querySelector(".qt").textContent="รอ "+fmt(a.elapsed);
    });
  }

  const f=$("#feed");
  if(!st.log.length){ f.innerHTML='<div class="empty">ยังไม่มีกิจกรรม</div>'; }
  else{ f.innerHTML=st.log.map(e=>'<div class="ev '+(EV[e.type]||"call")+'"><span class="ico"></span><div class="txt">'
        +(EVT[e.type]||"เรียก")+' <b>คิว '+e.id+'</b></div><div class="ago">'+fmt(e.ago)+'</div></div>').join(""); }

  const acks=st.log.filter(e=>e.type==="ack"&&e.eid>lastEid);
  const maxEid=Math.max(lastEid,...st.log.map(e=>e.eid),0);
  if(!firstLoad) acks.reverse().forEach(e=>{ toast(e.id); chime(); });
  lastEid=maxEid; firstLoad=false;
}
async function poll(){
  try{ const r=await fetch("/state",{cache:"no-store"}); render(await r.json()); }
  catch(e){ $("#conn").classList.remove("ok"); $("#conntxt").textContent="ต่อ server ไม่ได้"; $("#offline").classList.add("show"); }
}
poll(); setInterval(poll,1000);
</script>
</body>
</html>

)HTMLDOC";
