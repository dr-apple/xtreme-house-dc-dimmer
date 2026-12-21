// Weboberfläche des 12-V-Dimmers (eine Seite, DE/EN, hell/dunkel). Liegt im Flash, wird mit send_P ausgeliefert.
#pragma once
#include <Arduino.h>

static const char UI_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>12V-Dimmer</title>
<style>
:root{--bg:#f2f3f5;--card:#fff;--text:#16181c;--muted:#6b7079;--line:#e2e4e8;--accent:#0f766e;--ink:#fff;--danger:#b42318;--ok:#067647}
@media (prefers-color-scheme:dark){:root{--bg:#0d0f12;--card:#171a1f;--text:#f1f3f5;--muted:#9aa1ab;--line:#262a31;--accent:#2dd4bf;--ink:#04211d;--danger:#f97066;--ok:#4ade80}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.4 -apple-system,Segoe UI,Roboto,Arial,sans-serif}
header{padding:14px 16px;font-weight:650;font-size:18px;border-bottom:1px solid var(--line);display:flex;gap:12px;align-items:center}
header .sp{flex:1}
select,input,button{font:inherit}
main{max-width:860px;margin:0 auto;padding:12px 16px 80px}
nav{display:flex;gap:6px;overflow-x:auto;margin:8px 0 14px}
nav button{border:1px solid var(--line);background:var(--card);color:var(--text);border-radius:999px;padding:6px 14px;cursor:pointer}
nav button.on{background:var(--accent);color:var(--ink);border-color:var(--accent)}
section{display:none;background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px}
section.on{display:block}
h2{font-size:17px;margin:0 0 12px}
.row{display:grid;grid-template-columns:1fr 2fr;gap:10px;align-items:center;margin:8px 0}
.row label{color:var(--muted)}
input[type=text],input[type=password],input[type=number],select{width:100%;padding:8px;border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--text)}
.btn{background:var(--accent);color:var(--ink);border:0;border-radius:10px;padding:9px 16px;cursor:pointer}
.btn.sec{background:var(--card);color:var(--text);border:1px solid var(--line)}
.btn.bad{background:var(--danger);color:#fff}
.ch{display:grid;grid-template-columns:1fr auto;gap:10px;align-items:center;padding:10px 0;border-bottom:1px solid var(--line)}
.ch small{color:var(--muted)}
.ch input[type=range]{width:100%}
.msg{margin-top:10px;color:var(--ok);min-height:1.4em}
.msg.err{color:var(--danger)}
.kv{color:var(--muted);font-size:14px}
</style>
</head>
<body>
<header><span id="title">12V-Dimmer</span><span class="sp"></span>
<select id="lang" onchange="setLang(this.value)"><option value="de">Deutsch</option><option value="en">English</option></select>
</header>
<main>
<nav>
<button data-s="status" class="on" onclick="show('status')"></button>
<button data-s="einst" onclick="show('einst')"></button>
<button data-s="kanaele" onclick="show('kanaele')"></button>
<button data-s="sicher" onclick="show('sicher')"></button>
<button data-s="konfig" onclick="show('konfig')"></button>
<button data-s="update" onclick="show('update')"></button>
</nav>

<section id="status" class="on">
  <h2 data-t="status"></h2>
  <div class="kv" id="info"></div>
  <div id="chs"></div>
  <div class="msg" id="msgS"></div>
</section>

<section id="einst">
  <h2 data-t="einst"></h2>
  <div class="row"><label data-t="wlan"></label><input type="text" id="ssid"></div>
  <div class="row"><label data-t="wlanpass"></label><input type="password" id="wpass" placeholder="••••••"></div>
  <div class="row"><label data-t="mqtthost"></label><input type="text" id="mqttHost"></div>
  <div class="row"><label data-t="mqttport"></label><input type="number" id="mqttPort" min="1" max="65535"></div>
  <div class="row"><label data-t="mqttuser"></label><input type="text" id="mqttUser"></div>
  <div class="row"><label data-t="mqttpass"></label><input type="password" id="mqttPass" placeholder="••••••"></div>
  <div class="row"><label data-t="devname"></label><input type="text" id="devName" maxlength="31"></div>
  <div class="row"><label data-t="room"></label><input type="text" id="room" maxlength="23"></div>
  <div class="row"><label data-t="minpct"></label><input type="number" id="minPct" min="0" max="99"></div>
  <div class="row"><label data-t="maxpct"></label><input type="number" id="maxPct" min="1" max="100"></div>
  <div class="row"><label data-t="res"></label><select id="res"><option value="0">100</option><option value="1">255</option><option value="2">4096</option></select></div>
  <div class="row"><label data-t="trans"></label><input type="number" id="trans" min="0" max="600" step="0.1"></div>
  <div class="row"><label data-t="restore"></label><select id="restore"><option value="0"></option><option value="1"></option></select></div>
  <p class="kv" data-t="reconnect"></p>
  <button class="btn" onclick="saveConfig()" data-t="save"></button>
  <div class="msg" id="msgE"></div>
</section>

<section id="kanaele">
  <h2 data-t="kanaele"></h2>
  <div id="names"></div>
  <button class="btn" onclick="saveNames()" data-t="save"></button>
  <div class="msg" id="msgK"></div>
</section>

<section id="sicher">
  <h2 data-t="sicher"></h2>
  <div class="row"><label data-t="newpass"></label><input type="password" id="newPw" placeholder="min. 8"></div>
  <button class="btn" onclick="setPw()" data-t="setpw"></button>
  <button class="btn bad" onclick="clearPw()" data-t="clearpw"></button>
  <div class="msg" id="msgP"></div>
</section>

<section id="konfig">
  <h2 data-t="konfig"></h2>
  <div class="row"><label data-t="secrets"></label><select id="expSec"><option value="0"></option><option value="1"></option></select></div>
  <div class="row"><label data-t="pass8"></label><input type="password" id="expPass"></div>
  <button class="btn" onclick="doExport()" data-t="export"></button>
  <hr style="border:0;border-top:1px solid var(--line);margin:16px 0">
  <div class="row"><label data-t="importfile"></label><input type="file" id="impFile" accept="application/json"></div>
  <div class="row"><label data-t="pass8"></label><input type="password" id="impPass"></div>
  <button class="btn sec" onclick="doImport()" data-t="import"></button>
  <div class="msg" id="msgC"></div>
</section>

<section id="update">
  <h2 data-t="update"></h2>
  <div class="kv" id="upInfo"></div>
  <button class="btn sec" onclick="checkUpd()" data-t="check"></button>
  <div class="row" style="margin-top:12px"><label data-t="binfile"></label><input type="file" id="binFile" accept=".bin"></div>
  <button class="btn" onclick="installBin()" data-t="install"></button>
  <div class="msg" id="msgU"></div>
  <hr style="border:0;border-top:1px solid var(--line);margin:16px 0">
  <button class="btn bad" onclick="reboot()" data-t="reboot"></button>
</section>
</main>

<script>
const T={
de:{status:"Status",einst:"Einstellungen",kanaele:"Kanäle",sicher:"Sicherheit",konfig:"Konfiguration",update:"Firmware",
wlan:"WLAN (SSID)",wlanpass:"WLAN-Passwort",mqtthost:"MQTT-Broker",mqttport:"MQTT-Port",mqttuser:"MQTT-Benutzer",mqttpass:"MQTT-Passwort",
devname:"Gerätename",room:"Raum (Standard)",minpct:"Dimmbereich min. (%)",maxpct:"Dimmbereich max. (%)",res:"Auflösung (Schritte)",
trans:"Standard-Übergang (s)",restore:"Nach Neustart",reconnect:"WLAN- oder MQTT-Änderungen wirken nach einem Neustart.",save:"Speichern",
newpass:"Neues Passwort",setpw:"Passwort setzen",clearpw:"Passwort entfernen",secrets:"Mit WLAN/MQTT-Passwörtern",pass8:"Passwort für Datei (min. 8)",
export:"Exportieren",importfile:"Datei",import:"Importieren",check:"Auf Updates prüfen",binfile:"Firmware (.bin)",install:"Installieren",reboot:"Neustart",
on:"An",off:"Aus",last:"Letzter Stand",none:"Aus lassen",brightness:"Helligkeit",room_ch:"Raum",name:"Name",
ok:"Gespeichert.",err:"Fehler",pwset:"Passwort gesetzt.",pwclr:"Passwort entfernt.",imp:"Importiert.",upd:"Update installiert, Neustart...",
noupd:"Aktuell.",newupd:"Neue Version verfügbar:",notfound:"Nicht gefunden"},
en:{status:"Status",einst:"Settings",kanaele:"Channels",sicher:"Security",konfig:"Configuration",update:"Firmware",
wlan:"Wi-Fi (SSID)",wlanpass:"Wi-Fi password",mqtthost:"MQTT broker",mqttport:"MQTT port",mqttuser:"MQTT user",mqttpass:"MQTT password",
devname:"Device name",room:"Room (default)",minpct:"Dim range min (%)",maxpct:"Dim range max (%)",res:"Resolution (steps)",
trans:"Default transition (s)",restore:"After reboot",reconnect:"Wi-Fi or MQTT changes take effect after a reboot.",save:"Save",
newpass:"New password",setpw:"Set password",clearpw:"Remove password",secrets:"Include Wi-Fi/MQTT passwords",pass8:"File password (min. 8)",
export:"Export",importfile:"File",import:"Import",check:"Check for updates",binfile:"Firmware (.bin)",install:"Install",reboot:"Reboot",
on:"On",off:"Off",last:"Last state",none:"Stay off",brightness:"Brightness",room_ch:"Room",name:"Name",
ok:"Saved.",err:"Error",pwset:"Password set.",pwclr:"Password removed.",imp:"Imported.",upd:"Update installed, rebooting...",
noupd:"Up to date.",newupd:"New version available:",notfound:"Not found"}};
let L=(navigator.language||"de").startsWith("en")?"en":"de";
function t(k){return (T[L][k])||k}
function applyLang(){
  document.documentElement.lang=L; document.getElementById("lang").value=L;
  document.querySelectorAll("[data-t]").forEach(e=>e.textContent=t(e.dataset.t));
  document.querySelectorAll("nav button").forEach(b=>b.textContent=t(b.dataset.s));
  document.querySelectorAll("#restore option")[0].textContent=t("none");
  document.querySelectorAll("#restore option")[1].textContent=t("last");
  document.querySelectorAll("#expSec option")[0].textContent=t("off");
  document.querySelectorAll("#expSec option")[1].textContent=t("on");
}
function setLang(v){L=v;applyLang();loadState();}
function show(id){document.querySelectorAll("section").forEach(s=>s.classList.toggle("on",s.id===id));
  document.querySelectorAll("nav button").forEach(b=>b.classList.toggle("on",b.dataset.s===id));}
function msg(id,text,bad){const e=document.getElementById(id);e.textContent=text;e.className="msg"+(bad?" err":"");}

async function api(path,body,method){
  const r=await fetch(path,{method:method||(body===undefined?"GET":"POST"),headers:body!==undefined?{"Content-Type":"application/json"}:{},body:body!==undefined?JSON.stringify(body):undefined});
  if(!r.ok) throw new Error(r.status);
  return r.json();
}

let chCount=16;
async function loadState(){
  try{
    const s=await api("/api/state");
    document.getElementById("info").textContent=`${s.name} · ${s.room||""} · FW ${s.fw} · WLAN ${s.ip} (${s.rssi} dBm) · MQTT ${s.mqtt?"ok":"offline"}`;
    const box=document.getElementById("chs"); box.innerHTML="";
    s.ch.forEach((c,i)=>{
      const d=document.createElement("div"); d.className="ch";
      d.innerHTML=`<div><b>${c.name}</b> <small>${c.room?"· "+c.room:""}</small>
        <input type="range" min="0" max="255" value="${c.on?c.bri:0}" oninput="chSet(${i},this.value)"></div>
        <button class="btn sec" onclick="chSet(${i},${c.on?0:255})">${c.on?t("off"):t("on")}</button>`;
      box.appendChild(d);
    });
  }catch(e){msg("msgS",t("err")+" "+e.message,true);}
}
async function chSet(i,v){
  try{ await api("/api/ch",{ch:i,brightness:parseInt(v)}); setTimeout(loadState,400);}
  catch(e){msg("msgS",t("err")+" "+e.message,true);}
}

async function loadConfig(){
  try{
    const c=await api("/api/config");
    ssid.value=c.ssid; mqttHost.value=c.mqttHost; mqttPort.value=c.mqttPort; mqttUser.value=c.mqttUser;
    devName.value=c.name; room.value=c.room; minPct.value=c.minPct; maxPct.value=c.maxPct;
    res.value=c.res; trans.value=c.trans; restore.value=c.restore;
    const names=document.getElementById("names"); names.innerHTML="";
    c.ch.forEach((x,i)=>{
      const d=document.createElement("div"); d.className="row";
      d.innerHTML=`<label>${i+1}</label><div style="display:grid;grid-template-columns:1fr 1fr;gap:6px">
        <input type="text" maxlength="23" value="${x.name}" data-k="name">
        <input type="text" maxlength="23" value="${x.room}" data-k="room" placeholder="${t("room_ch")}"></div>`;
      d.dataset.i=i; names.appendChild(d);
    });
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
async function saveNames(){
  const ch=[...document.querySelectorAll("#names .row")].map(r=>({name:r.querySelector('[data-k="name"]').value,room:r.querySelector('[data-k="room"]').value}));
  try{ await api("/api/config",{chNames:ch}); msg("msgK",t("ok")); loadState(); }
  catch(e){msg("msgK",t("err")+" "+e.message,true);}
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
    a.download="dimmer-config.json"; a.click(); msg("msgC",t("ok"));
  }catch(e){msg("msgC",t("err")+" "+e.message,true);}
}
async function doImport(){
  const f=impFile.files[0]; if(!f){msg("msgC",t("err"),true);return;}
  try{
    const obj=JSON.parse(await f.text()); obj.pass=impPass.value;
    await api("/api/import",obj); msg("msgC",t("imp")); setTimeout(loadConfig,400);
  }catch(e){msg("msgC",t("err")+" "+e.message,true);}
}
async function checkUpd(){
  try{
    const u=await api("/api/update/info");
    upInfo.textContent=`${u.cur} → ${u.latest||"?"}`;
    if(u.avail) upInfo.textContent+=" · "+t("newupd");
    if(!u.avail) msg("msgU",t("noupd"));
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
