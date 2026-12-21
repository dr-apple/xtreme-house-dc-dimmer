// Weboberfläche des DC-Dimmers: nur der gerätespezifische Teil. Design, Kopfzeile, Reiter,
// Sprache, Sicherung, Firmware und Neustart kommen aus xtreme-house-core (web_ui.h).
#pragma once
#include <Arduino.h>
#include <web_ui.h>   // gemeinsames Design aus xtreme-house-core

static const char XH_P_TITLE[] PROGMEM = "DC-Dimmer";
static const char XH_P_HEADEXTRA[] PROGMEM = "";
static const char XH_P_LOGO[] PROGMEM = "";
static const char XH_P_DEVJS[] PROGMEM = R"HTML(
var DEV_VIEWS=["status","einst"];
var TXD={
de:{netz:"Netzwerk",geraet:"Gerät",dimmer:"Dimmer",sicher:"Sicherheit",
 wlan:"WLAN (SSID)",wlanpass:"WLAN-Passwort",mqtthost:"MQTT-Broker",mqttport:"MQTT-Port",mqttuser:"MQTT-Benutzer",mqttpass:"MQTT-Passwort",
 devname:"Gerätename",room:"Raum",minpct:"Dimmbereich min. (%)",maxpct:"Dimmbereich max. (%)",res:"Auflösung (Schritte)",
 trans:"Standard-Übergang (s)",restore:"Nach Neustart",reconnect:"WLAN- oder MQTT-Änderungen wirken nach einem Neustart.",
 saveCfg:"Einstellungen speichern",saveNames:"Namen und Räume speichern",
 newpass:"Neues Passwort",setpw:"Passwort setzen",clearpw:"Passwort entfernen",pwHint:"Mindestens 8 Zeichen. Zum Entfernen den Knopf darunter nutzen.",
 pwset:"Passwort gesetzt.",pwclr:"Passwort entfernt.",pwKurz:"Das Passwort braucht mindestens 8 Zeichen.",
 chDev:"Gerät",room_ch:"Raum",name:"Name",on:"An",off:"Aus",last:"Letzter Stand",none:"Aus lassen"},
en:{netz:"Network",geraet:"Device",dimmer:"Dimmer",sicher:"Security",
 wlan:"Wi-Fi (SSID)",wlanpass:"Wi-Fi password",mqtthost:"MQTT broker",mqttport:"MQTT port",mqttuser:"MQTT user",mqttpass:"MQTT password",
 devname:"Device name",room:"Room",minpct:"Dim range min (%)",maxpct:"Dim range max (%)",res:"Resolution (steps)",
 trans:"Default transition (s)",restore:"After reboot",reconnect:"Wi-Fi or MQTT changes take effect after a reboot.",
 saveCfg:"Save settings",saveNames:"Save names and rooms",
 newpass:"New password",setpw:"Set password",clearpw:"Remove password",pwHint:"At least 8 characters. Use the button below to remove it.",
 pwset:"Password set.",pwclr:"Password removed.",pwKurz:"The password needs at least 8 characters.",
 chDev:"Device",room_ch:"Room",name:"Name",on:"On",off:"Off",last:"Last state",none:"Stay off"}
};

function devRender(v){
  if(v==="status")renderStatus();
}

function renderStatus(){
  $("view").innerHTML='<h1>'+esc(t("status"))+'</h1><div class="card"><div class="info" id="info"></div>'+
    '<div id="chs"></div><div class="btns"><button class="btn" id="saveNames" type="button">'+esc(t("saveNames"))+'</button></div></div>';
  loadState();
  setTimer(loadState,5000);
}

function loadState(){
  if(!$("chs"))return;
  api("GET","/api/state").then(function(s){
    if(!$("chs"))return;
    setBrand(s.name);
    $("info").textContent=s.name+" · "+(s.room||"")+" · FW "+s.fw+" · "+s.ip+" · "+s.rssi+" dBm · MQTT "+(s.mqtt?"ok":"offline");
    var box=$("chs");
    if(box.dataset.built!=="1"){
      box.innerHTML="";
      for(var i=0;i<s.ch.length;i++){
        var d=document.createElement("div"); d.className="ch";
        d.innerHTML='<div class="top">'+
            '<label class="fld"><span>'+esc(t("chDev"))+'</span><input type="text" maxlength="23" data-k="name"></label>'+
            '<label class="fld"><span>'+esc(t("room_ch"))+'</span><input type="text" maxlength="23" data-k="room"></label>'+
          '</div>'+
          '<div class="ctl">'+
            '<button class="pill" data-k="btn" type="button"></button>'+
            '<input type="range" min="0" max="255" data-k="bri" aria-label="'+esc(t("name"))+' '+(i+1)+'">'+
            '<span class="pct" data-k="pct"></span>'+
          '</div>';
        box.appendChild(d);
      }
      box.dataset.built="1";
      box.querySelectorAll('[data-k="bri"]').forEach(function(r,i){r.addEventListener("change",function(){chSet(i,r.value);});});
      box.querySelectorAll('[data-k="btn"]').forEach(function(b,i){b.addEventListener("click",function(){chToggle(i);});});
    }
    var rows=box.querySelectorAll(".ch");
    s.ch.forEach(function(c,i){
      var r=rows[i]; if(!r) return;
      var ae=document.activeElement;
      var nm=r.querySelector('[data-k="name"]'), rm=r.querySelector('[data-k="room"]');
      if(nm!==ae) nm.value=c.name;
      if(rm!==ae) rm.value=c.room||"";
      var pill=r.querySelector('[data-k="btn"]');
      pill.textContent=c.on?t("off"):t("on");
      pill.classList.toggle("on",!!c.on);
      var sl=r.querySelector('[data-k="bri"]'); if(sl!==ae) sl.value=c.on?c.bri:0;
      r.querySelector('[data-k="pct"]').textContent=Math.round((c.on?c.bri:0)/255*100)+" %";
    });
  }).catch(function(){toast(t("offline"));});
}
function chSet(i,v){
  api("POST","/api/ch",{ch:i,brightness:parseInt(v,10)}).then(function(){setTimeout(loadState,300);})
    .catch(function(){toast(t("fehler"));});
}
function chToggle(i){
  var pill=document.querySelectorAll(".ch")[i].querySelector('[data-k="btn"]');
  var on=pill.classList.contains("on");
  api("POST","/api/ch",{ch:i,on:!on}).then(function(){setTimeout(loadState,300);})
    .catch(function(){toast(t("fehler"));});
}
function saveNames(){
  var ch=[].map.call(document.querySelectorAll("#chs .ch"),function(r){
    return {name:r.querySelector('[data-k="name"]').value,room:r.querySelector('[data-k="room"]').value};
  });
  api("POST","/api/config",{chNames:ch}).then(function(){toast(t("gespeichert"));})
    .catch(function(){toast(t("fehler"));});
}

// ---------- Einstellungen: gerätespezifische Karten (die gemeinsamen folgen im Core)
function devEinstCards(){
  var sel=function(id,opts){return '<select id="'+id+'">'+opts+'</select>';};
  return card(t("netz"),
      '<div class="grid">'+
      '<div><label for="ssid">'+esc(t("wlan"))+'</label><input id="ssid" type="text" autocomplete="off"></div>'+
      '<div><label for="wpass">'+esc(t("wlanpass"))+'</label><input id="wpass" type="password" autocomplete="new-password" placeholder="••••••"></div>'+
      '<div><label for="mqttHost">'+esc(t("mqtthost"))+'</label><input id="mqttHost" type="text" autocomplete="off"></div>'+
      '<div><label for="mqttPort">'+esc(t("mqttport"))+'</label><input id="mqttPort" type="number" inputmode="numeric" min="1" max="65535"></div>'+
      '<div><label for="mqttUser">'+esc(t("mqttuser"))+'</label><input id="mqttUser" type="text" autocomplete="off"></div>'+
      '<div><label for="mqttPass">'+esc(t("mqttpass"))+'</label><input id="mqttPass" type="password" autocomplete="new-password" placeholder="••••••"></div>'+
      '</div><p class="hint">'+esc(t("reconnect"))+'</p>',true)+
    card(t("geraet"),
      '<div class="grid">'+
      '<div><label for="devName">'+esc(t("devname"))+'</label><input id="devName" type="text" maxlength="31"></div>'+
      '<div><label for="room">'+esc(t("room"))+'</label><input id="room" type="text" maxlength="23"></div>'+
      '</div>',true)+
    card(t("dimmer"),
      '<div class="grid">'+
      '<div><label for="minPct">'+esc(t("minpct"))+'</label><input id="minPct" type="number" inputmode="numeric" min="0" max="99"></div>'+
      '<div><label for="maxPct">'+esc(t("maxpct"))+'</label><input id="maxPct" type="number" inputmode="numeric" min="1" max="100"></div>'+
      '<div><label for="res">'+esc(t("res"))+'</label>'+sel("res",'<option value="0">100</option><option value="1">255</option><option value="2">4096</option>')+'</div>'+
      '<div><label for="trans">'+esc(t("trans"))+'</label><input id="trans" type="number" inputmode="decimal" min="0" max="600" step="0.1"></div>'+
      '<div class="wide"><label for="restore">'+esc(t("restore"))+'</label>'+sel("restore",'<option value="0">'+esc(t("none"))+'</option><option value="1">'+esc(t("last"))+'</option>')+'</div>'+
      '</div><div class="btns"><button class="btn" id="saveCfg" type="button">'+esc(t("saveCfg"))+'</button></div>',true)+
    card(t("sicher"),
      '<div class="grid"><div class="wide"><label for="newPw">'+esc(t("newpass"))+'</label>'+
      '<input id="newPw" type="password" autocomplete="new-password" placeholder="'+esc(t("pwHint"))+'"></div></div>'+
      '<div class="btns"><button class="btn" id="pwSet" type="button">'+esc(t("setpw"))+'</button>'+
      '<button class="btn bad" id="pwClr" type="button">'+esc(t("clearpw"))+'</button></div>',false);
}
function devEinstAfter(){ loadConfig(); }

function loadConfig(){
  api("GET","/api/config").then(function(c){
    $("ssid").value=c.ssid; $("mqttHost").value=c.mqttHost; $("mqttPort").value=c.mqttPort; $("mqttUser").value=c.mqttUser;
    $("devName").value=c.name; $("room").value=c.room; $("minPct").value=c.minPct; $("maxPct").value=c.maxPct;
    $("res").value=c.res; $("trans").value=c.trans; $("restore").value=c.restore;
  }).catch(function(){toast(t("offline"));});
}
function saveConfig(){
  var body={ssid:$("ssid").value,mqttHost:$("mqttHost").value,mqttPort:+$("mqttPort").value,mqttUser:$("mqttUser").value,
    name:$("devName").value,room:$("room").value,minPct:+$("minPct").value,maxPct:+$("maxPct").value,
    res:+$("res").value,trans:+$("trans").value,restore:+$("restore").value};
  if($("wpass").value)body.wpass=$("wpass").value;
  if($("mqttPass").value)body.mqttPass=$("mqttPass").value;
  api("POST","/api/config",body).then(function(){
    $("wpass").value=""; $("mqttPass").value="";
    setBrand(body.name);
    toast(t("gespeichert"));
  }).catch(function(){toast(t("fehler"));});
}
function setPw(){
  var pw=$("newPw").value;
  if(pw.length<8){toast(t("pwKurz"));return;}
  api("POST","/api/password",{pw:pw}).then(function(){$("newPw").value="";toast(t("pwset"));})
    .catch(function(){toast(t("fehler"));});
}
function clearPw(){
  api("POST","/api/password",{pw:""}).then(function(){toast(t("pwclr"));})
    .catch(function(){toast(t("fehler"));});
}

document.addEventListener("click",function(e){
  var id=e.target.id;
  if(id==="saveCfg")saveConfig();
  else if(id==="saveNames")saveNames();
  else if(id==="pwSet")setPw();
  else if(id==="pwClr")clearPw();
});
)HTML";

static const XhUiPart UI_PARTS[] = XH_UI_PARTS_INIT(XH_P_TITLE, XH_P_HEADEXTRA, XH_P_LOGO, XH_P_DEVJS);
static const size_t UI_PARTS_N = sizeof(UI_PARTS) / sizeof(UI_PARTS[0]);
