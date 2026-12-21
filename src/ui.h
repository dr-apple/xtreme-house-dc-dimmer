// Weboberfläche des DC-Dimmers (eine Seite, DE/EN, hell/dunkel, für Handy und Desktop). Liegt im Flash.
#pragma once
#include <Arduino.h>

static const char UI_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="color-scheme" content="light dark">
<title>DC-Dimmer</title>
<style>
:root{--bg:#f2f3f5;--card:#fff;--text:#16181c;--muted:#6b7079;--line:#e2e4e8;--accent:#0f766e;--ink:#fff;--danger:#b42318;--ok:#067647;--field:#f7f8fa}
@media (prefers-color-scheme:dark){:root{--bg:#0d0f12;--card:#171a1f;--text:#f1f3f5;--muted:#9aa1ab;--line:#262a31;--accent:#2dd4bf;--ink:#04211d;--danger:#f97066;--ok:#4ade80;--field:#0d0f12}}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.45 -apple-system,Segoe UI,Roboto,Arial,sans-serif}
header{position:sticky;top:0;z-index:5;background:var(--card);border-bottom:1px solid var(--line);padding:10px max(16px,env(safe-area-inset-left));display:flex;gap:10px;align-items:center;flex-wrap:wrap}
header .title{font-weight:650;font-size:18px;white-space:nowrap;flex:1}
.lang{display:flex;align-items:center;gap:6px;min-height:44px;min-width:44px;padding:0 12px;border:1px solid var(--line);border-radius:12px;background:var(--field);color:var(--text);cursor:pointer;font-weight:600}
select,input,button{font:inherit}
main{max-width:920px;margin:0 auto;padding:12px max(14px,env(safe-area-inset-left)) 60px}
nav{display:flex;gap:8px;margin:4px 0 14px}
nav button{flex:1;min-height:44px;border:1px solid var(--line);background:var(--card);color:var(--text);border-radius:12px;padding:8px 12px;cursor:pointer;font-weight:600}
nav button.on{background:var(--accent);color:var(--ink);border-color:var(--accent)}
.tab{display:none}
.tab.on{display:block}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:14px 16px;margin-bottom:14px}
.card>h2{font-size:17px;margin:0 0 10px}
details.card>summary{cursor:pointer;list-style:none;font-size:17px;font-weight:650;min-height:44px;display:flex;align-items:center;justify-content:space-between;gap:8px}
details.card>summary::-webkit-details-marker{display:none}
details.card>summary::after{content:"+";font-size:22px;color:var(--muted);line-height:1}
details.card[open]>summary::after{content:"\2212"}
details.card[open]>summary{margin-bottom:10px}
.grid{display:grid;gap:12px 14px;grid-template-columns:1fr}
.field{display:flex;flex-direction:column;gap:5px;min-width:0}
.field label{color:var(--muted);font-size:14px}
input[type=text],input[type=password],input[type=number],select,input[type=file]{width:100%;min-height:44px;padding:9px 11px;border:1px solid var(--line);border-radius:10px;background:var(--field);color:var(--text);font-size:16px}
input[type=file]{padding:8px}
.btns{display:flex;flex-wrap:wrap;gap:10px;margin-top:12px}
.btn{flex:1 1 180px;min-height:46px;background:var(--accent);color:var(--ink);border:0;border-radius:12px;padding:10px 16px;cursor:pointer;font-weight:600;font-size:16px}
.btn.sec{background:var(--field);color:var(--text);border:1px solid var(--line)}
.btn.bad{background:var(--danger);color:#fff}
.btn[hidden]{display:none}
.sub{font-size:13px;color:var(--muted);text-transform:uppercase;letter-spacing:.05em;margin:16px 0 8px}
.kv{color:var(--muted);font-size:14px;margin:0 0 10px;overflow-wrap:anywhere}
.msg{margin-top:10px;color:var(--ok);min-height:1.3em;font-size:15px;overflow-wrap:anywhere}
.msg.err{color:var(--danger)}
.ch{display:grid;gap:8px;padding:12px 0;border-bottom:1px solid var(--line)}
.ch:last-child{border-bottom:0}
.ch .top{display:grid;grid-template-columns:1fr;gap:8px}
.ch .top input{min-width:0}
.fld{display:flex;flex-direction:column;gap:4px;min-width:0}
.fld span{color:var(--muted);font-size:14px}
.ch .ctl{display:flex;gap:10px;align-items:center}
.ch input[type=range]{flex:1;min-width:0;height:36px;accent-color:var(--accent)}
.ch .pill{min-width:92px;min-height:44px;border-radius:12px;border:1px solid var(--line);background:var(--field);color:var(--text);font-weight:600;cursor:pointer;padding:0 12px}
.ch .pill.on{background:var(--accent);color:var(--ink);border-color:var(--accent)}
.ch .pct{min-width:44px;text-align:right;color:var(--muted);font-size:14px;font-variant-numeric:tabular-nums}
@media (min-width:640px){
  .grid{grid-template-columns:1fr 1fr}
  .ch .top{grid-template-columns:1fr 1fr}
  .wide{grid-column:1/-1}
}
@media (max-width:380px){ nav button{font-size:14px;padding:8px 6px} }
</style>
</head>
<body>
<header>
  <span class="title">DC-Dimmer</span>
  <button id="langBtn" class="lang" onclick="setLang(L==='de'?'en':'de')" aria-label="Sprache / Language"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true"><circle cx="12" cy="12" r="10"/><path d="M2 12h20M12 2a15 15 0 0 1 0 20M12 2a15 15 0 0 0 0 20"/></svg><span id="langCode">DE</span></button>
</header>
<main>
<nav>
  <button data-s="status" class="on" onclick="show('status')"></button>
  <button data-s="einst" onclick="show('einst')"></button>
</nav>

<section id="status" class="tab on">
  <div class="card">
    <h2 data-t="status"></h2>
    <div class="kv" id="info"></div>
    <div id="chs"></div>
    <div class="btns"><button class="btn" onclick="saveNames()" data-t="saveNames"></button></div>
    <div class="msg" id="msgS"></div>
  </div>
</section>

<section id="einst" class="tab">
  <details class="card" open>
    <summary data-t="netz"></summary>
    <div class="grid">
      <div class="field"><label data-t="wlan"></label><input type="text" id="ssid" autocomplete="off"></div>
      <div class="field"><label data-t="wlanpass"></label><input type="password" id="wpass" autocomplete="new-password" placeholder="••••••"></div>
      <div class="field"><label data-t="mqtthost"></label><input type="text" id="mqttHost" autocomplete="off"></div>
      <div class="field"><label data-t="mqttport"></label><input type="number" id="mqttPort" inputmode="numeric" min="1" max="65535"></div>
      <div class="field"><label data-t="mqttuser"></label><input type="text" id="mqttUser" autocomplete="off"></div>
      <div class="field"><label data-t="mqttpass"></label><input type="password" id="mqttPass" autocomplete="new-password" placeholder="••••••"></div>
    </div>
    <p class="kv" data-t="reconnect"></p>
  </details>

  <details class="card" open>
    <summary data-t="geraet"></summary>
    <div class="grid">
      <div class="field"><label data-t="devname"></label><input type="text" id="devName" maxlength="31"></div>
      <div class="field"><label data-t="room"></label><input type="text" id="room" maxlength="23"></div>
    </div>
  </details>

  <details class="card" open>
    <summary data-t="dimmer"></summary>
    <div class="grid">
      <div class="field"><label data-t="minpct"></label><input type="number" id="minPct" inputmode="numeric" min="0" max="99"></div>
      <div class="field"><label data-t="maxpct"></label><input type="number" id="maxPct" inputmode="numeric" min="1" max="100"></div>
      <div class="field"><label data-t="res"></label><select id="res"><option value="0">100</option><option value="1">255</option><option value="2">4096</option></select></div>
      <div class="field"><label data-t="trans"></label><input type="number" id="trans" inputmode="decimal" min="0" max="600" step="0.1"></div>
      <div class="field wide"><label data-t="restore"></label><select id="restore"><option value="0"></option><option value="1"></option></select></div>
    </div>
    <div class="btns"><button class="btn" onclick="saveConfig()" data-t="save"></button></div>
    <div class="msg" id="msgE"></div>
  </details>

  <details class="card">
    <summary data-t="sicher"></summary>
    <div class="grid">
      <div class="field wide"><label data-t="newpass"></label><input type="password" id="newPw" autocomplete="new-password" placeholder="min. 8"></div>
    </div>
    <div class="btns">
      <button class="btn" onclick="setPw()" data-t="setpw"></button>
      <button class="btn bad" onclick="clearPw()" data-t="clearpw"></button>
    </div>
    <div class="msg" id="msgP"></div>
  </details>

  <details class="card">
    <summary data-t="sicherung"></summary>
    <div class="sub" data-t="export"></div>
    <div class="grid">
      <div class="field"><label data-t="secrets"></label><select id="expSec"><option value="0"></option><option value="1"></option></select></div>
      <div class="field"><label data-t="pass8"></label><input type="password" id="expPass" autocomplete="new-password"></div>
    </div>
    <div class="btns"><button class="btn" onclick="doExport()" data-t="export"></button></div>
    <div class="sub" data-t="import"></div>
    <div class="grid">
      <div class="field"><label data-t="importfile"></label><input type="file" id="impFile" accept="application/json"></div>
      <div class="field"><label data-t="pass8"></label><input type="password" id="impPass" autocomplete="off"></div>
    </div>
    <div class="btns"><button class="btn sec" onclick="doImport()" data-t="import"></button></div>
    <div class="msg" id="msgC"></div>
  </details>

  <details class="card">
    <summary data-t="firmware"></summary>
    <div class="kv" id="upInfo"></div>
    <div class="btns" style="margin-top:0">
      <button class="btn sec" onclick="checkUpd()" data-t="check"></button>
      <button class="btn" id="btnInst" hidden onclick="installFromGit()" data-t="installNow"></button>
    </div>
    <div class="sub" data-t="install"></div>
    <div class="grid">
      <div class="field wide"><label data-t="binfile"></label><input type="file" id="binFile" accept=".bin"></div>
    </div>
    <div class="btns"><button class="btn sec" onclick="installBin()" data-t="install"></button></div>
    <div class="msg" id="msgU"></div>
  </details>

  <details class="card">
    <summary data-t="system"></summary>
    <div class="btns" style="margin-top:0"><button class="btn bad" onclick="reboot()" data-t="reboot"></button></div>
  </details>
</section>
</main>

<script>
const T={
de:{status:"Status",einst:"Einstellungen",
netz:"Netzwerk",geraet:"Gerät",dimmer:"Dimmer",sicher:"Sicherheit",sicherung:"Sicherung",firmware:"Firmware",system:"System",
wlan:"WLAN (SSID)",wlanpass:"WLAN-Passwort",mqtthost:"MQTT-Broker",mqttport:"MQTT-Port",mqttuser:"MQTT-Benutzer",mqttpass:"MQTT-Passwort",
devname:"Gerätename",room:"Raum",minpct:"Dimmbereich min. (%)",maxpct:"Dimmbereich max. (%)",res:"Auflösung (Schritte)",
trans:"Standard-Übergang (s)",restore:"Nach Neustart",reconnect:"WLAN- oder MQTT-Änderungen wirken nach einem Neustart.",
save:"Einstellungen speichern",saveNames:"Namen und Räume speichern",
newpass:"Neues Passwort",setpw:"Passwort setzen",clearpw:"Passwort entfernen",
secrets:"Mit WLAN- und MQTT-Passwörtern",pass8:"Passwort für die Datei (min. 8)",
export:"Exportieren",importfile:"Datei",import:"Importieren",check:"Auf Updates prüfen",binfile:"Firmware (.bin) hochladen",install:"Hochladen und installieren",reboot:"Neustart",
on:"An",off:"Aus",last:"Letzter Stand",none:"Aus lassen",name:"Name",room_ch:"Raum",chDev:"Gerät",
ok:"Gespeichert.",err:"Fehler",pwset:"Passwort gesetzt.",pwclr:"Passwort entfernt.",imp:"Importiert.",upd:"Update installiert, Neustart...",dl:"Lade Firmware von GitHub...",installNow:"Neue Version installieren",
noupd:"Aktuell.",newupd:"Neue Version verfügbar:"},
en:{status:"Status",einst:"Settings",
netz:"Network",geraet:"Device",dimmer:"Dimmer",sicher:"Security",sicherung:"Backup",firmware:"Firmware",system:"System",
wlan:"Wi-Fi (SSID)",wlanpass:"Wi-Fi password",mqtthost:"MQTT broker",mqttport:"MQTT port",mqttuser:"MQTT user",mqttpass:"MQTT password",
devname:"Device name",room:"Room",minpct:"Dim range min (%)",maxpct:"Dim range max (%)",res:"Resolution (steps)",
trans:"Default transition (s)",restore:"After reboot",reconnect:"Wi-Fi or MQTT changes take effect after a reboot.",
save:"Save settings",saveNames:"Save names and rooms",
newpass:"New password",setpw:"Set password",clearpw:"Remove password",
secrets:"Include Wi-Fi and MQTT passwords",pass8:"File password (min. 8)",
export:"Export",importfile:"File",import:"Import",check:"Check for updates",binfile:"Upload firmware (.bin)",install:"Upload and install",reboot:"Reboot",
on:"On",off:"Off",last:"Last state",none:"Stay off",name:"Name",room_ch:"Room",chDev:"Device",
ok:"Saved.",err:"Error",pwset:"Password set.",pwclr:"Password removed.",imp:"Imported.",upd:"Update installed, rebooting...",dl:"Downloading firmware from GitHub...",installNow:"Install new version",
noupd:"Up to date.",newupd:"New version available:"}};
let L=(navigator.language||"de").startsWith("en")?"en":"de";
function t(k){return (T[L][k])||k}
function applyLang(){
  document.documentElement.lang=L; document.getElementById("langCode").textContent=L.toUpperCase();
  document.querySelectorAll("[data-t]").forEach(e=>e.textContent=t(e.dataset.t));
  document.querySelectorAll("nav button").forEach(b=>b.textContent=t(b.dataset.s));
  document.querySelectorAll("#restore option")[0].textContent=t("none");
  document.querySelectorAll("#restore option")[1].textContent=t("last");
  document.querySelectorAll("#expSec option")[0].textContent=t("off");
  document.querySelectorAll("#expSec option")[1].textContent=t("on");
}
function setLang(v){L=v;applyLang();document.getElementById("chs").dataset.built="0";loadState();loadConfig();}
function show(id){document.querySelectorAll(".tab").forEach(s=>s.classList.toggle("on",s.id===id));
  document.querySelectorAll("nav button").forEach(b=>b.classList.toggle("on",b.dataset.s===id));
  window.scrollTo({top:0});}
function msg(id,text,bad){const e=document.getElementById(id);e.textContent=text;e.className="msg"+(bad?" err":"");}

async function api(path,body){
  const r=await fetch(path,{method:body===undefined?"GET":"POST",headers:body!==undefined?{"Content-Type":"application/json"}:{},body:body!==undefined?JSON.stringify(body):undefined});
  if(!r.ok) throw new Error(r.status);
  return r.json();
}

async function loadState(){
  try{
    const s=await api("/api/state");
    document.getElementById("info").textContent=`${s.name} · ${s.room||""} · FW ${s.fw} · ${s.ip} · ${s.rssi} dBm · MQTT ${s.mqtt?"ok":"offline"}`;
    const box=document.getElementById("chs");
    if(box.dataset.built!=="1"){
      box.innerHTML="";
      for(let i=0;i<s.ch.length;i++){
        const d=document.createElement("div"); d.className="ch";
        d.innerHTML=`<div class="top">
            <label class="fld"><span>${t("chDev")}</span><input type="text" maxlength="23" data-k="name"></label>
            <label class="fld"><span>${t("room_ch")}</span><input type="text" maxlength="23" data-k="room"></label>
          </div>
          <div class="ctl">
            <button class="pill" data-k="btn"></button>
            <input type="range" min="0" max="255" data-k="bri" aria-label="${t("name")} ${i+1}">
            <span class="pct" data-k="pct"></span>
          </div>`;
        box.appendChild(d);
      }
      box.dataset.built="1";
      box.querySelectorAll('[data-k="bri"]').forEach((r,i)=>r.addEventListener("change",()=>chSet(i,r.value)));
      box.querySelectorAll('[data-k="btn"]').forEach((b,i)=>b.addEventListener("click",()=>chToggle(i)));
    }
    const rows=box.querySelectorAll(".ch");
    s.ch.forEach((c,i)=>{
      const r=rows[i]; if(!r) return;
      const ae=document.activeElement;
      const nm=r.querySelector('[data-k="name"]'), rm=r.querySelector('[data-k="room"]');
      if(nm!==ae) nm.value=c.name;
      if(rm!==ae) rm.value=c.room||"";
      const pill=r.querySelector('[data-k="btn"]');
      pill.textContent=c.on?t("off"):t("on");
      pill.classList.toggle("on",!!c.on);
      const sl=r.querySelector('[data-k="bri"]'); if(sl!==ae) sl.value=c.on?c.bri:0;
      r.querySelector('[data-k="pct"]').textContent=Math.round((c.on?c.bri:0)/255*100)+" %";
    });
  }catch(e){msg("msgS",t("err")+" "+e.message,true);}
}
async function chSet(i,v){
  try{ await api("/api/ch",{ch:i,brightness:parseInt(v)}); setTimeout(loadState,300); }
  catch(e){msg("msgS",t("err")+" "+e.message,true);}
}
async function chToggle(i){
  const pill=document.querySelectorAll(".ch")[i].querySelector('[data-k="btn"]');
  const on=pill.classList.contains("on");
  try{ await api("/api/ch",{ch:i,on:!on}); setTimeout(loadState,300); }
  catch(e){msg("msgS",t("err")+" "+e.message,true);}
}
async function saveNames(){
  const ch=[...document.querySelectorAll("#chs .ch")].map(r=>({name:r.querySelector('[data-k="name"]').value,room:r.querySelector('[data-k="room"]').value}));
  try{ await api("/api/config",{chNames:ch}); msg("msgS",t("ok")); }
  catch(e){msg("msgS",t("err")+" "+e.message,true);}
}

async function loadConfig(){
  try{
    const c=await api("/api/config");
    ssid.value=c.ssid; mqttHost.value=c.mqttHost; mqttPort.value=c.mqttPort; mqttUser.value=c.mqttUser;
    devName.value=c.name; room.value=c.room; minPct.value=c.minPct; maxPct.value=c.maxPct;
    res.value=c.res; trans.value=c.trans; restore.value=c.restore;
  }catch(e){msg("msgE",t("err")+" "+e.message,true);}
}
async function saveConfig(){
  const body={ssid:ssid.value,mqttHost:mqttHost.value,mqttPort:+mqttPort.value,mqttUser:mqttUser.value,
    name:devName.value,room:room.value,minPct:+minPct.value,maxPct:+maxPct.value,res:+res.value,trans:+trans.value,restore:+restore.value};
  if(wpass.value) body.wpass=wpass.value;
  if(mqttPass.value) body.mqttPass=mqttPass.value;
  try{ await api("/api/config",body); msg("msgE",t("ok")); wpass.value=""; mqttPass.value=""; }
  catch(e){msg("msgE",t("err")+" "+e.message,true);}
}
async function setPw(){
  try{ await api("/api/password",{pw:newPw.value}); msg("msgP",t("pwset")); newPw.value=""; }
  catch(e){msg("msgP",t("err")+" "+e.message,true);}
}
async function clearPw(){
  try{ await api("/api/password",{pw:""}); msg("msgP",t("pwclr")); }
  catch(e){msg("msgP",t("err")+" "+e.message,true);}
}
async function doExport(){
  try{
    const d=await api("/api/export",{secrets:expSec.value==="1",pass:expPass.value});
    const a=document.createElement("a"); a.href=URL.createObjectURL(new Blob([JSON.stringify(d,null,1)],{type:"application/json"}));
    a.download="dc-dimmer-config.json"; a.click(); msg("msgC",t("ok"));
  }catch(e){msg("msgC",t("err")+" "+e.message,true);}
}
async function doImport(){
  const f=impFile.files[0]; if(!f){msg("msgC",t("err"),true);return;}
  try{
    const obj=JSON.parse(await f.text()); obj.pass=impPass.value;
    await api("/api/import",obj); msg("msgC",t("imp")); setTimeout(loadConfig,400);
  }catch(e){msg("msgC",t("err")+" "+e.message,true);}
}
let updUrlCur="";
async function checkUpd(){
  try{
    await api("/api/update/check",{});
    await new Promise(r=>setTimeout(r,4000));
    const u=await api("/api/update/info");
    updUrlCur=u.url||"";
    upInfo.textContent=`${u.cur} → ${u.latest||"?"}`;
    btnInst.hidden=!(u.avail&&updUrlCur);
    if(u.avail) upInfo.textContent+=" · "+t("newupd");
    else msg("msgU",t("noupd"));
  }catch(e){msg("msgU",t("err")+" "+e.message,true);}
}
async function installFromGit(){
  try{
    msg("msgU",t("dl"));
    const b=await fetch(updUrlCur).then(r=>{if(!r.ok) throw new Error("GitHub "+r.status); return r.blob();});
    const r=await fetch("/api/update",{method:"POST",body:b});
    if(!r.ok) throw new Error(r.status);
    msg("msgU",t("upd"));
  }catch(e){msg("msgU",t("err")+" "+e.message,true);}
}
async function installBin(){
  const f=binFile.files[0]; if(!f){msg("msgU",t("err"),true);return;}
  try{
    const r=await fetch("/api/update",{method:"POST",body:f});
    if(!r.ok) throw new Error(r.status);
    msg("msgU",t("upd"));
  }catch(e){msg("msgU",t("err")+" "+e.message,true);}
}
async function reboot(){ try{ await api("/api/reboot",{}); }catch(e){} }

applyLang();
loadState(); loadConfig();
setInterval(loadState,5000);
</script>
</body>
</html>
)HTML";
