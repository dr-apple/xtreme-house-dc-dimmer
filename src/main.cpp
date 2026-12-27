// xtreme house DC-Dimmer (Wemos D1 mini / ESP8266 + PCA9685)
// 16 PWM-Kanäle, Fading in der Firmware, Home-Assistant-Discovery über MQTT,
// Weboberfläche mit Einstellungen, Passwortschutz, Export/Import und Updates (xtreme-house-core).
//
// Verdrahtung: PCA9685 an D1 (SCL) und D2 (SDA), Adresse 0x40.

#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <Updater.h>
#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include "ui.h"
#include <secure_io.h>
#include <web_auth.h>

// Lokal (nicht im Repo): Startwerte für WLAN und MQTT.
#if __has_include("secrets.h")
#include "secrets.h"
#define SEED_SSID WIFI_SSID
#define SEED_PASS WIFI_PASS
#define SEED_MQTT_HOST MQTT_HOST
#define SEED_MQTT_PORT MQTT_PORT
#define SEED_MQTT_USER MQTT_USER
#define SEED_MQTT_PASS MQTT_PASS
#else
#define SEED_SSID ""
#define SEED_PASS ""
#define SEED_MQTT_HOST ""
#define SEED_MQTT_PORT 1883
#define SEED_MQTT_USER ""
#define SEED_MQTT_PASS ""
#endif

#define FW_VERSION "0.2.28"
#define UPD_REPO "dr-apple/xtreme-house-dc-dimmer"
#define FW_USER_AGENT "dc-dimmer-firmware"
#include <github_update.h>
#include <web_update.h>
#include <power_reset.h>
#include <clock_keep.h>
#include <wifi_rescue.h>
#include <wifi_scan.h>
#include <device_button.h>
#include <device_ip.h>
#include <week_plan.h>

// ---------- Hardware ----------
static const uint8_t PCA_ADDR = 0x40;
static const uint16_t PWM_FREQ_HZ = 1000;
static const float GAMMA = 2.8f;
static const uint8_t SDA_PIN = D2;   // GPIO4
static const uint8_t SCL_PIN = D1;   // GPIO5
static const uint8_t CHANNELS = 16;

// ---------- Fading / Zeiten ----------
static const unsigned long TICK_MS = 20;
static const uint32_t AP_AFTER_MS = 60000;   // ohne WLAN nach 60 s Setup-Netz öffnen
static const uint32_t SAVE_DELAY_MS = 3000;  // Zustand erst nach Ruhe in EEPROM schreiben

// ---------- Konfiguration (EEPROM) ----------
static const uint32_t CFG_MAGIC = 0x44494D32;  // "DIM2"
static const size_t EEPROM_SIZE = 1536;

struct Cfg {
  uint32_t magic;
  char ssid[33];
  char wpass[65];
  char mqttHost[64];
  uint16_t mqttPort;
  char mqttUser[33];
  char mqttPass[33];
  char name[32];                 // Gerätename in HA
  char room[24];                 // Raum des Geräts (Standard für alle Kanäle)
  uint16_t transMs;              // Standard-Übergang in ms
  uint8_t restore;               // 0 = aus lassen, 1 = letzter Stand
  uint8_t res;                   // Auflösung: 0 = 100, 1 = 255, 2 = 4096 Schritte
  uint8_t minPct;                // Dimmbereich untere Grenze in %
  uint8_t maxPct;                // Dimmbereich obere Grenze in %
  char chName[CHANNELS][24];
  char chRoom[CHANNELS][24];
  XhWebAuth auth;
  uint8_t lastOn[CHANNELS];      // für "letzter Stand"
  uint8_t lastBri[CHANNELS];
};
static Cfg cfg;
// Zeitschaltuhr in eigenem EEPROM-Bereich am Ende
static const size_t PLAN_OFF = EEPROM_SIZE - sizeof(XhPlan);
static_assert(sizeof(Cfg) <= PLAN_OFF, "EEPROM-Aufteilung");
static XhPlan plan, planNew;
static bool planNewPending = false, dirtyPlan = false;
static XhPlanClock planClock;
static bool cfgDirty = false;
static uint32_t cfgDirtySince = 0;

static void copyStr(char *dst, size_t n, const String &s) {
  strncpy(dst, s.c_str(), n - 1);
  dst[n - 1] = '\0';
}

static void setDefaults() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.magic = CFG_MAGIC;
  copyStr(cfg.ssid, sizeof(cfg.ssid), SEED_SSID);
  copyStr(cfg.wpass, sizeof(cfg.wpass), SEED_PASS);
  copyStr(cfg.mqttHost, sizeof(cfg.mqttHost), SEED_MQTT_HOST);
  cfg.mqttPort = SEED_MQTT_PORT;
  copyStr(cfg.mqttUser, sizeof(cfg.mqttUser), SEED_MQTT_USER);
  copyStr(cfg.mqttPass, sizeof(cfg.mqttPass), SEED_MQTT_PASS);
  copyStr(cfg.name, sizeof(cfg.name), "DC-Dimmer");
  cfg.transMs = 1500;
  cfg.restore = 0;
  cfg.res = 2;
  cfg.minPct = 0;
  cfg.maxPct = 100;
  for (uint8_t i = 0; i < CHANNELS; i++) {
    char b[24];
    snprintf(b, sizeof(b), "Kanal %u", i + 1);
    copyStr(cfg.chName[i], sizeof(cfg.chName[i]), b);
  }
}

static void loadCfg() {
  EEPROM.get(0, cfg);
  if (cfg.magic != CFG_MAGIC) setDefaults();
}

static void saveCfgNow() {
  cfg.magic = CFG_MAGIC;
  EEPROM.put(0, cfg);
  EEPROM.commit();
  cfgDirty = false;
}

static void markDirty() {
  cfgDirty = true;
  cfgDirtySince = millis();
}

// ---------- Kanal-Zustand ----------
struct Channel {
  float level;     // aktuelle Helligkeit 0..255
  float target;    // Zielhelligkeit 0..255
  float rate;      // Änderung pro ms
  uint16_t lastDuty;
  float lastPub;   // zuletzt gemeldete Helligkeit
  float rep;       // Helligkeit, die an Home Assistant gemeldet wird
  float repRate;   // 0 = rep folgt level, sonst eigene Änderung pro ms (kleine Schritte)
  uint32_t pubAt;  // Zeitpunkt der letzten Meldung
};
static Channel channels[CHANNELS];
static float lastBrightness[CHANNELS];
static unsigned long lastTick = 0;

// ---------- Netzwerk / MQTT ----------
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
static char uid[24];
static char topic[96];
static bool mdnsOn = false;
static bool apOn = false;
static uint32_t wifiLostSince = 0;
static bool restartPending = false;
static uint32_t restartAt = 0;
static bool netChanged = false;
static bool publishAllPending = false;  // Discovery/Zustand erst in loop() senden, nicht im Webhandler

static void scheduleRestart() {
  restartPending = true;
  restartAt = millis() + 1500;
}

// ---------- PCA9685 ----------
static void pcaWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(PCA_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

static void pcaInit() {
  uint8_t prescale = (uint8_t)(roundf(25000000.0f / (4096.0f * PWM_FREQ_HZ)) - 1);
  pcaWrite(0x00, 0x10);
  pcaWrite(0xFE, prescale);
  pcaWrite(0x00, 0x20);
  delay(1);
}

// duty 0..4095 je Kanal; 0 = komplett aus
static void pcaSetDuty(uint8_t ch, uint16_t duty) {
  Wire.beginTransmission(PCA_ADDR);
  Wire.write(0x06 + 4 * ch);
  Wire.write(0x00);
  Wire.write(0x00);
  if (duty == 0) {
    Wire.write(0x00);
    Wire.write(0x10);
  } else {
    Wire.write(duty & 0xFF);
    Wire.write((duty >> 8) & 0x0F);
  }
  Wire.endTransmission();
}

// Helligkeit 0..255 -> Tastgrad: Gamma, dann auf die gewählte Auflösung runden,
// dann auf den Dimmbereich min..max % abbilden.
static uint16_t levelToDuty(float level) {
  if (level <= 0.5f) return 0;
  float f = powf(level / 255.0f, GAMMA);
  const float steps = cfg.res == 0 ? 100.0f : (cfg.res == 1 ? 255.0f : 4096.0f);
  f = roundf(f * steps) / steps;
  const float lo = cfg.minPct * 40.95f;
  const float hi = cfg.maxPct * 40.95f;
  float d = lo + f * (hi - lo);
  if (d < 0) d = 0;
  if (d > 4095) d = 4095;
  return (uint16_t)lroundf(d);
}

// ---------- Fading ----------
// Kleine Schritte (Dimmen per Tastendruck) meldet das Gerät zügig bis zum Ziel. Sonst rechnet
// Home Assistant den nächsten relativen Schritt vom nachlaufenden Zwischenwert und dimmt zu langsam.
static const float SMALL_STEP = 13.0f;         // ca. 5 % von 255
static const float SMALL_REPORT_MS = 200.0f;
static const uint32_t SMALL_MAX_TRANS_MS = 3000;

static void setTarget(uint8_t ch, float target, uint32_t transitionMs) {
  Channel &c = channels[ch];
  const float old = c.target;
  c.target = target;
  if (transitionMs == 0) {
    c.rep = target;
    c.repRate = 0;
  } else if (target != old) {
    if (target > 0 && old > 0 && fabsf(target - old) <= SMALL_STEP && transitionMs <= SMALL_MAX_TRANS_MS) {
      c.repRate = fabsf(target - c.rep) / SMALL_REPORT_MS;
    } else {
      c.rep = c.level;
      c.repRate = 0;
    }
  }
  if (transitionMs == 0) {
    c.level = c.target;
    c.rate = 0;
  } else {
    c.rate = fabsf(c.target - c.level) / (float)transitionMs;
  }
  cfg.lastOn[ch] = target > 0 ? 1 : 0;
  if (target > 0) {
    cfg.lastBri[ch] = (uint8_t)lroundf(target);
    lastBrightness[ch] = target;
  }
  markDirty();
}

static void publishState(uint8_t ch);

// Meldeschritt während einer Fahrt: 1 % der Helligkeit (2,55 von 255)
static const float LIVE_STEP = 2.55f;
// Mindestabstand der Meldungen je Kanal, damit schnelle Fahrten MQTT nicht fluten
static const uint32_t LIVE_MIN_MS = 50;

static void fadeTick() {
  const unsigned long now = millis();
  const float dt = (float)(now - lastTick);
  lastTick = now;
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    Channel &c = channels[ch];
    if (c.level != c.target) {
      const float step = c.rate * dt;
      if (c.level < c.target) c.level = fminf(c.target, c.level + step);
      else                    c.level = fmaxf(c.target, c.level - step);
      if (c.rate == 0) c.level = c.target;
    }
    if (c.target > 0) {
      if (c.repRate > 0) {
        const float step = c.repRate * dt;
        c.rep = c.rep < c.target ? fminf(c.target, c.rep + step) : fmaxf(c.target, c.rep - step);
        if (c.level == c.target && c.rep == c.target) c.repRate = 0;
      } else {
        c.rep = c.level;
      }
      // Während der Fahrt im 1-%-Raster melden, am Ende immer den genauen Zielwert
      const bool done = c.rep == c.target && c.lastPub != c.target;
      if (done || (fabsf(c.rep - c.lastPub) >= LIVE_STEP && now - c.pubAt >= LIVE_MIN_MS)) publishState(ch);
    }
    const uint16_t duty = levelToDuty(c.level);
    if (duty != c.lastDuty) {
      pcaSetDuty(ch, duty);
      c.lastDuty = duty;
    }
  }
}

// ---------- MQTT ----------
static void topicFor(char *buf, size_t len, uint8_t ch, const char *suffix) {
  snprintf(buf, len, "xhdc/%s/ch%02u/%s", uid, ch + 1, suffix);
}

// Ein/Aus folgt dem Ziel (kein Flackern beim Ausblenden), die Helligkeit dem gemeldeten Verlauf
static void publishState(uint8_t ch) {
  Channel &c = channels[ch];
  c.lastPub = c.rep;
  c.pubAt = millis();
  const bool on = c.target > 0;
  StaticJsonDocument<96> doc;
  doc["state"] = on ? "ON" : "OFF";
  doc["brightness"] = on ? max(1, (int)lroundf(c.rep)) : 0;
  char payload[96];
  serializeJson(doc, payload, sizeof(payload));
  topicFor(topic, sizeof(topic), ch, "state");
  mqtt.publish(topic, payload, true);
}

static String availTopic() { return String(uid) + "/availability"; }

static void publishDiscovery(uint8_t ch) {
  char objectId[40];
  snprintf(objectId, sizeof(objectId), "%s_ch%02u", uid, ch + 1);

  StaticJsonDocument<800> doc;
  doc["name"] = cfg.chName[ch];
  doc["unique_id"] = objectId;
  doc["schema"] = "json";
  doc["brightness"] = true;
  doc["brightness_scale"] = 255;
  const char *area = cfg.chRoom[ch][0] ? cfg.chRoom[ch] : cfg.room;
  if (area[0]) doc["suggested_area"] = area;

  char buf[96];
  topicFor(buf, sizeof(buf), ch, "set");
  doc["command_topic"] = buf;
  topicFor(buf, sizeof(buf), ch, "state");
  doc["state_topic"] = buf;
  doc["availability_topic"] = availTopic();

  // Eigenes HA-Gerät je Kanal (Kennung uid_chNN), wie beim Relais. Das Hauptgerät (uid) bleibt
  // für Neustart und Firmware bestehen. Sonst findet die Integration keine Kanäle.
  JsonObject dev = doc.createNestedObject("device");
  char devId[48];
  snprintf(devId, sizeof(devId), "%s_ch%02u", uid, ch + 1);
  dev["identifiers"][0] = devId;
  dev["name"] = cfg.chName[ch];
  dev["manufacturer"] = "xtreme house";
  dev["model"] = "DC-Dimmer Kanal";
  dev["sw_version"] = FW_VERSION;
  if (area[0]) dev["suggested_area"] = area;

  char payload[800];
  serializeJson(doc, payload, sizeof(payload));
  char cfgTopic[96];
  snprintf(cfgTopic, sizeof(cfgTopic), "homeassistant/light/%s/config", objectId);
  mqtt.publish(cfgTopic, payload, true);
}

static void publishRebootButton() {
  const String p = xhRebootDiscoveryPayload(uid, cfg.name, "DC-Dimmer 16 Kanal (D1 mini)", cfg.room, FW_VERSION);
  mqtt.publish(xhRebootDiscoveryTopic(uid).c_str(), p.c_str(), true);
}

// Firmware-Stand und IP für Home Assistant. Die Integration "xtreme house" zeigt und installiert damit Updates
static void publishFwState() {
  const String p = String("{\"installed_version\":\"") + FW_VERSION + "\",\"latest_version\":\"" +
                   (updLatest.length() ? updLatest : String(FW_VERSION)) +
                   "\",\"release_url\":\"https://github.com/" UPD_REPO "/releases\",\"ip\":\"" + WiFi.localIP().toString() + "\"}";
  mqtt.publish((String(uid) + "/fw/state").c_str(), p.c_str(), true);
}

static void handleCommand(uint8_t ch, const char *payload) {
  StaticJsonDocument<192> doc;
  if (deserializeJson(doc, payload)) return;

  uint32_t transitionMs = cfg.transMs;
  if (doc.containsKey("transition")) {
    const float s = doc["transition"].as<float>();
    if (s >= 0 && s <= 600) transitionMs = (uint32_t)(s * 1000.0f);
  }

  const char *state = doc["state"] | "";
  if (strcmp(state, "OFF") == 0) {
    setTarget(ch, 0, transitionMs);
  } else if (strcmp(state, "ON") == 0 || doc.containsKey("brightness")) {
    float target;
    if (doc.containsKey("brightness")) {
      target = constrain(doc["brightness"].as<float>(), 1.0f, 255.0f);
    } else {
      target = lastBrightness[ch] > 0 ? lastBrightness[ch] : 255.0f;
    }
    setTarget(ch, target, transitionMs);
  } else {
    return;
  }
  publishState(ch);
}

// ---------- Zeitschaltuhr ----------
static bool planFits(const XhSlot &s) { return s.act <= XP_ON || s.act == XP_DIM; }

static String planWhat(const XhSlot &s) {
  const String n = cfg.chName[s.ch - 1];
  return s.act == XP_DIM ? n + " " + xhSlotVal(s) + " %" : n + (s.act == XP_ON ? " An" : " Aus");
}

// Was sich planen lässt, für Weboberfläche und Home Assistant
static String planInfo() {
  String s;
  s.reserve(1100);
  s = "\"max\":" + String(XH_PLAN_MAX) + ",\"ch\":[";
  for (uint8_t i = 0; i < CHANNELS; i++) {
    StaticJsonDocument<16> name;  // Anführungszeichen im Namen maskieren
    name.set((const char *)cfg.chName[i]);
    s += String(i ? "," : "") + "{\"c\":" + (i + 1) + ",\"n\":";
    String n;
    serializeJson(name, n);
    s += n + ",\"a\":[\"on\",\"off\",\"dim\"]}";
  }
  return s + "]";
}

static void setPlan(const XhPlan &p) {
  dirtyPlan = true;  // auch ohne Änderung melden, Home Assistant wartet auf die Bestätigung
  if (!memcmp(&plan, &p, sizeof(plan))) return;
  plan = p;
  EEPROM.put(PLAN_OFF, plan);
  EEPROM.commit();
}

static void planFire(const XhSlot &s) {
  if (!planFits(s)) return;
  const uint8_t ch = s.ch - 1;
  float target = 0;
  if (s.act == XP_ON) target = lastBrightness[ch] > 0 ? lastBrightness[ch] : 255.0f;
  if (s.act == XP_DIM) target = xhSlotVal(s) * 2.55f;
  setTarget(ch, target, cfg.transMs);
  if (mqtt.connected()) publishState(ch);
}

static void planTick() {
  static uint32_t at = 0;
  static String shown;
  if (planNewPending) {
    planNewPending = false;
    setPlan(planNew);
  }
  const bool dirty = dirtyPlan && mqtt.connected();
  if (!dirty && millis() - at < 1000) return;
  at = millis();
  const time_t now = time(nullptr);
  planClock.tick(plan, now, planFire);
  if (!mqtt.connected()) return;
  const String base = uid;
  if (dirty) {
    dirtyPlan = false;
    mqtt.publish((base + "/plan/info").c_str(), ("{" + planInfo() + "}").c_str(), true);
    mqtt.publish((base + "/plan/state").c_str(), xhPlanJson(plan).c_str(), true);
    mqtt.publish((base + "/plan_on/state").c_str(), plan.on ? "ON" : "OFF", true);
  }
  const String next = xhPlanNextText(plan, now, planFits, planWhat);
  if (!dirty && next == shown) return;
  shown = next;
  mqtt.publish((base + "/plan_next/state").c_str(), next.c_str(), true);
}

static void publishPlanDiscovery() {
  const String base = uid, dev = ",\"device\":{\"identifiers\":[\"" + base + "\"]}}";
  mqtt.publish(("homeassistant/switch/" + base + "_plan/config").c_str(),
               ("{\"name\":\"Zeitschaltuhr\",\"unique_id\":\"" + base + "_plan\",\"icon\":\"mdi:calendar-clock\",\"entity_category\":\"config\",\"command_topic\":\"" +
                base + "/plan_on/set\",\"state_topic\":\"" + base + "/plan_on/state\"" + dev).c_str(), true);
  mqtt.publish(("homeassistant/sensor/" + base + "_plan_next/config").c_str(),
               ("{\"name\":\"Nächste Schaltung\",\"unique_id\":\"" + base + "_plan_next\",\"icon\":\"mdi:clock-outline\",\"entity_category\":\"diagnostic\",\"state_topic\":\"" +
                base + "/plan_next/state\"" + dev).c_str(), true);
}

static const char TZ_LOCAL[] = "CET-1CEST,M3.5.0,M10.5.0/3";
static void timeTick() {
  xhClockKeep(planClock.last);
  static bool started = false;
  if (started || WiFi.status() != WL_CONNECTED) return;
  started = true;
  static String gw;  // configTime merkt sich nur den Zeiger
  gw = WiFi.gatewayIP().toString();
  configTime(TZ_LOCAL, gw.c_str(), "pool.ntp.org");  // zuerst der Router
}

static void onMessage(char *t, byte *payload, unsigned int length) {
  char rebootTopic[64];
  snprintf(rebootTopic, sizeof(rebootTopic), "%s", xhRebootTopic(uid).c_str());
  if (strcmp(t, rebootTopic) == 0) {
    scheduleRestart();
    return;
  }
  if (String(uid) + "/plan/set" == t) {
    XhPlan np = plan;
    DynamicJsonDocument d(3072);
    if (!deserializeJson(d, (char *)payload, length) && xhPlanParse(d.as<JsonObjectConst>(), np, CHANNELS)) setPlan(np);
    else dirtyPlan = true;  // abgelehnt: den gültigen Stand noch einmal melden
    return;
  }
  if (String(uid) + "/plan_on/set" == t) {
    const bool on = length == 2 && !memcmp(payload, "ON", 2);
    if (!on && !(length == 3 && !memcmp(payload, "OFF", 3))) return;
    XhPlan np = plan;
    np.on = on;
    setPlan(np);
    return;
  }
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    char expected[96];
    topicFor(expected, sizeof(expected), ch, "set");
    if (strcmp(t, expected) == 0) {
      char body[192];
      const unsigned int n = length < sizeof(body) - 1 ? length : sizeof(body) - 1;
      memcpy(body, payload, n);
      body[n] = '\0';
      handleCommand(ch, body);
      return;
    }
  }
}

static void publishAll() {
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    publishDiscovery(ch);
    publishState(ch);
  }
  publishRebootButton();
  publishPlanDiscovery();
  dirtyPlan = true;
  mqtt.publish(xhIpDiscoveryTopic(uid).c_str(),
               xhIpDiscoveryPayload(uid, cfg.name, "DC-Dimmer 16 Kanal (D1 mini)", cfg.room).c_str(), true);
  publishFwState();
}

static void mqttConnectAndSetup() {
  const String avail = availTopic();
  mqtt.setServer(cfg.mqttHost, cfg.mqttPort);
  if (!mqtt.connect(uid, cfg.mqttUser, cfg.mqttPass, avail.c_str(), 0, true, "offline")) return;

  mqtt.publish(avail.c_str(), "online", true);
  mqtt.publish((String("xhdc/") + uid + "/availability").c_str(), "", true);  // Adresse bis 0.2.25 aufräumen
  mqtt.subscribe((String(uid) + "/plan/set").c_str());
  mqtt.subscribe((String(uid) + "/plan_on/set").c_str());
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    topicFor(topic, sizeof(topic), ch, "set");
    mqtt.subscribe(topic);
  }
  mqtt.subscribe(xhRebootTopic(uid).c_str());
  publishAll();
}

// ---------- Konfiguration anwenden / exportieren ----------
static bool jsonStr(JsonObjectConst o, const char *k, char *dst, size_t n) {
  if (!o.containsKey(k)) return false;
  copyStr(dst, n, String(o[k] | ""));
  return true;
}

// Setzt alle Felder, die im JSON vorkommen. Leere Passwörter lassen das alte stehen.
static void applySettings(JsonObjectConst o) {
  if (o.containsKey("ssid") && String(o["ssid"] | "") != String(cfg.ssid)) netChanged = true;
  if (o.containsKey("ssid")) { if (String(cfg.ssid) != String(o["ssid"] | "")) netChanged = true; jsonStr(o, "ssid", cfg.ssid, sizeof(cfg.ssid)); }
  if (o.containsKey("wpass") && String(o["wpass"] | "").length()) { if (String(cfg.wpass) != String(o["wpass"] | "")) netChanged = true; jsonStr(o, "wpass", cfg.wpass, sizeof(cfg.wpass)); }
  if (o.containsKey("mqttHost")) { if (String(cfg.mqttHost) != String(o["mqttHost"] | "")) netChanged = true; jsonStr(o, "mqttHost", cfg.mqttHost, sizeof(cfg.mqttHost)); }
  if (o.containsKey("mqttPort")) { const uint16_t p = constrain(o["mqttPort"].as<int>(), 1, 65535); if (p != cfg.mqttPort) netChanged = true; cfg.mqttPort = p; }
  if (o.containsKey("mqttUser")) { if (String(cfg.mqttUser) != String(o["mqttUser"] | "")) netChanged = true; jsonStr(o, "mqttUser", cfg.mqttUser, sizeof(cfg.mqttUser)); }
  if (o.containsKey("mqttPass") && String(o["mqttPass"] | "").length()) { if (String(cfg.mqttPass) != String(o["mqttPass"] | "")) netChanged = true; jsonStr(o, "mqttPass", cfg.mqttPass, sizeof(cfg.mqttPass)); }
  if (o.containsKey("name")) jsonStr(o, "name", cfg.name, sizeof(cfg.name));
  if (o.containsKey("room")) jsonStr(o, "room", cfg.room, sizeof(cfg.room));
  if (o.containsKey("minPct")) cfg.minPct = constrain(o["minPct"].as<int>(), 0, 99);
  if (o.containsKey("maxPct")) cfg.maxPct = constrain(o["maxPct"].as<int>(), 1, 100);
  if (cfg.minPct >= cfg.maxPct) cfg.minPct = cfg.maxPct - 1;
  if (o.containsKey("res")) cfg.res = constrain(o["res"].as<int>(), 0, 2);
  if (o.containsKey("trans")) {
    const float s = o["trans"].as<float>();
    cfg.transMs = (uint16_t)(constrain(s, 0.0f, 60.0f) * 1000.0f);  // 16 Bit im EEPROM
  }
  if (o.containsKey("restore")) cfg.restore = o["restore"].as<int>() ? 1 : 0;
  if (o.containsKey("chNames") && o["chNames"].is<JsonArrayConst>()) {
    JsonArrayConst arr = o["chNames"].as<JsonArrayConst>();
    for (uint8_t i = 0; i < CHANNELS && i < arr.size(); i++) {
      JsonObjectConst e = arr[i].as<JsonObjectConst>();
      jsonStr(e, "name", cfg.chName[i], sizeof(cfg.chName[i]));
      jsonStr(e, "room", cfg.chRoom[i], sizeof(cfg.chRoom[i]));
    }
  }
  markDirty();
  publishAllPending = true;
  if (netChanged) scheduleRestart();
}

static String configPlainJson(bool secrets) {
  DynamicJsonDocument d(3072);
  d["ssid"] = cfg.ssid;
  if (secrets) d["wpass"] = cfg.wpass;
  d["mqttHost"] = cfg.mqttHost;
  d["mqttPort"] = cfg.mqttPort;
  d["mqttUser"] = cfg.mqttUser;
  if (secrets) d["mqttPass"] = cfg.mqttPass;
  d["name"] = cfg.name;
  d["room"] = cfg.room;
  d["minPct"] = cfg.minPct;
  d["maxPct"] = cfg.maxPct;
  d["res"] = cfg.res;
  d["trans"] = cfg.transMs / 1000.0f;
  d["restore"] = cfg.restore;
  JsonArray ch = d.createNestedArray("chNames");
  for (uint8_t i = 0; i < CHANNELS; i++) {
    JsonObject o = ch.createNestedObject();
    o["name"] = cfg.chName[i];
    o["room"] = cfg.chRoom[i];
  }
  String out;
  serializeJson(d, out);
  out.remove(out.length() - 1);
  return out + ",\"plan\":" + xhPlanJson(plan) + "}";
}

// ---------- Webserver ----------
static AsyncWebServer server(80);

static void bodyCollect(AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total) {
  if (total == 0 || total > 6144) return;
  if (index == 0) {
    if (req->_tempObject) free(req->_tempObject);
    req->_tempObject = malloc(total + 1);
  }
  if (!req->_tempObject) return;
  memcpy((uint8_t *)req->_tempObject + index, data, len);
  if (index + len >= total) ((char *)req->_tempObject)[total] = 0;
}

static String takeBody(AsyncWebServerRequest *req) {
  String s = req->_tempObject ? String((char *)req->_tempObject) : String();
  if (req->_tempObject) free(req->_tempObject);
  req->_tempObject = nullptr;
  return s;
}

#define AUTH_OR_RETURN(req) \
  if (!xhAuthOk(req, cfg.auth)) { xhAuthChallenge(req); return; }

// Die TLS-Verbindung der Update-Prüfung braucht fast den ganzen freien Speicher. Große JSON-Antworten
// währenddessen können zum Absturz führen, deshalb kurz ablehnen (die Weboberfläche fragt von selbst erneut).
static bool busyChecking(AsyncWebServerRequest *req) {
  if (updState != "checking") return false;
  req->send(503, "application/json", "{\"ok\":false,\"busy\":true}");
  return true;
}

static void sendState(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(2048);
  d["name"] = cfg.name;
  d["room"] = cfg.room;
  d["fw"] = FW_VERSION;
  d["ip"] = WiFi.localIP().toString();
  d["rssi"] = WiFi.RSSI();
  d["mqtt"] = mqtt.connected();
  JsonArray ch = d.createNestedArray("ch");
  for (uint8_t i = 0; i < CHANNELS; i++) {
    JsonObject o = ch.createNestedObject();
    o["name"] = cfg.chName[i];
    o["room"] = cfg.chRoom[i][0] ? cfg.chRoom[i] : cfg.room;
    o["on"] = channels[i].target > 0;
    o["bri"] = (int)lroundf(channels[i].target);
  }
  String out;
  serializeJson(d, out);
  req->send(200, "application/json", out);
}

static void sendConfig(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(3072);
  d["ssid"] = cfg.ssid;
  d["mqttHost"] = cfg.mqttHost;
  d["mqttPort"] = cfg.mqttPort;
  d["mqttUser"] = cfg.mqttUser;
  d["name"] = cfg.name;
  d["room"] = cfg.room;
  d["minPct"] = cfg.minPct;
  d["maxPct"] = cfg.maxPct;
  d["res"] = cfg.res;
  d["trans"] = cfg.transMs / 1000.0f;
  d["restore"] = cfg.restore;
  JsonArray ch = d.createNestedArray("ch");
  for (uint8_t i = 0; i < CHANNELS; i++) {
    JsonObject o = ch.createNestedObject();
    o["name"] = cfg.chName[i];
    o["room"] = cfg.chRoom[i];
  }
  String out;
  serializeJson(d, out);
  req->send(200, "application/json", out);
}

static void applyConfig(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  const String body = takeBody(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(4096);
  if (deserializeJson(d, body)) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"body\"}");
    return;
  }
  applySettings(d.as<JsonObjectConst>());
  req->send(200, "application/json", "{\"ok\":true}");
}

// Zeitschaltuhr: next = [Schaltzeit, Tage ab heute], wd = heutiger Wochentag (0 = Montag)
static void sendPlan(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  const time_t now = time(nullptr);
  String s = xhPlanJson(plan);
  s.remove(s.length() - 1);
  s += "," + planInfo();
  if (now > 1700000000) {
    const int32_t lm = xhLocalMinute(now);
    uint8_t days = 0;
    const int i = xhPlanNext(plan, lm, days, planFits);
    s += ",\"time\":" + String((uint32_t)now) + ",\"wd\":" + String(xhWeekday(lm));
    if (i >= 0) s += ",\"next\":[" + String(i) + "," + String(days) + "]";
  }
  req->send(200, "application/json", s + "}");
}

// Speichern und Melden übernimmt loop()
static void applyPlan(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  String body = takeBody(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(3072);
  XhPlan p = planNewPending ? planNew : plan;
  if (deserializeJson(d, body.begin()) || !xhPlanParse(d.as<JsonObjectConst>(), p, CHANNELS)) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"plan\"}");
    return;
  }
  planNew = p;
  planNewPending = true;
  req->send(200, "application/json", "{\"ok\":true}");
}

static void applyPassword(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  const String body = takeBody(req);
  DynamicJsonDocument d(256);
  if (deserializeJson(d, body)) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"body\"}");
    return;
  }
  const String pw = d["pw"] | "";
  if (pw.length() == 0) {
    cfg.auth.enabled = 0;
  } else if (pw.length() < 8) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"short\"}");
    return;
  } else {
    if (os_get_random(cfg.auth.salt, sizeof(cfg.auth.salt)) != 0) {
      req->send(500, "application/json", "{\"ok\":false,\"err\":\"rand\"}");
      return;
    }
    xhPwHash(pw, cfg.auth.salt, cfg.auth.hash);
    cfg.auth.enabled = 1;
  }
  markDirty();
  req->send(200, "application/json", "{\"ok\":true}");
}

// Schaltbefehle aus der Weboberfläche führt loop() aus: Senden über MQTT im Webhandler lässt den Chip abstürzen
static volatile float webTarget[CHANNELS];  // -1 = nichts zu tun

static void webTick() {
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    const float target = webTarget[ch];
    if (target < 0) continue;
    webTarget[ch] = -1;
    setTarget(ch, target, cfg.transMs);
    if (mqtt.connected()) publishState(ch);
  }
}

static void applyChannel(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  const String body = takeBody(req);
  DynamicJsonDocument d(256);
  if (deserializeJson(d, body)) {
    req->send(400, "application/json", "{\"ok\":false}");
    return;
  }
  const int ch = d["ch"] | -1;
  if (ch < 0 || ch >= CHANNELS) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"ch\"}");
    return;
  }
  if (d.containsKey("brightness")) {
    webTarget[ch] = constrain(d["brightness"].as<float>(), 0.0f, 255.0f);
  } else if (d.containsKey("on")) {
    webTarget[ch] = d["on"].as<bool>() ? (lastBrightness[ch] > 0 ? lastBrightness[ch] : 255.0f) : 0;
  }
  req->send(200, "application/json", "{\"ok\":true}");
}

static void applyExport(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  const String body = takeBody(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument in(256);
  if (deserializeJson(in, body)) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"body\"}");
    return;
  }
  const bool secrets = in["secrets"] | false;
  const String pass = in["pass"] | "";
  const String plain = configPlainJson(secrets);
  if (!secrets) {
    req->send(200, "application/json", "{\"format\":\"dimmer-config\",\"version\":1,\"encrypted\":false,\"config\":" + plain + "}");
    return;
  }
  if (pass.length() < 8) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"pass\"}");
    return;
  }
  String s, iv, dt, mc;
  if (!sealConfig(pass, (const uint8_t *)plain.c_str(), plain.length(), s, iv, dt, mc)) {
    req->send(500, "application/json", "{\"ok\":false,\"err\":\"crypto\"}");
    return;
  }
  req->send(200, "application/json",
            "{\"format\":\"dimmer-config\",\"version\":1,\"encrypted\":true,\"salt\":\"" + s + "\",\"iv\":\"" + iv +
            "\",\"data\":\"" + dt + "\",\"mac\":\"" + mc + "\"}");
}

// Einstellungen und, falls enthalten, den Zeitplan übernehmen. Ein ungültiger Plan lehnt die ganze Sicherung ab
static bool importConfig(JsonObjectConst o) {
  if (o.containsKey("plan")) {
    XhPlan p = plan;
    if (!xhPlanParse(o["plan"].as<JsonObjectConst>(), p, CHANNELS)) return false;
    planNew = p;
    planNewPending = true;
  }
  applySettings(o);
  return true;
}

static void applyImport(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  String body = takeBody(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(6144);
  if (deserializeJson(d, body) || String(d["format"] | "") != "dimmer-config") {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"format\"}");
    return;
  }
  body = String();  // Speicher freigeben, d enthält eine Kopie
  bool ok;
  if (d["encrypted"] | false) {
    const String pass = d["pass"] | "";
    const size_t cap = 3600;
    uint8_t *buf = (uint8_t *)malloc(cap);
    size_t len = 0;
    ok = buf && openConfig(pass, d["salt"] | "", d["iv"] | "", d["data"] | "", d["mac"] | "", buf, cap, len);
    if (!ok) {
      if (buf) free(buf);
      req->send(403, "application/json", "{\"ok\":false,\"err\":\"pass\"}");
      return;
    }
    d.clear();
    d.shrinkToFit();
    DynamicJsonDocument pd(4096);
    const DeserializationError e = deserializeJson(pd, (char *)buf, len);  // Texte bleiben in buf
    if (e) {
      free(buf);
      req->send(400, "application/json", "{\"ok\":false,\"err\":\"data\"}");
      return;
    }
    ok = importConfig(pd.as<JsonObjectConst>());
    free(buf);
  } else {
    ok = importConfig(d["config"].as<JsonObjectConst>());
  }
  if (!ok) {
    req->send(400, "application/json", "{\"ok\":false,\"err\":\"plan\"}");
    return;
  }
  req->send(200, "application/json", "{\"ok\":true}");
}

static void setupWeb() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    xhSendUi(req, UI_PARTS, UI_PARTS_N);
  });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/config", HTTP_GET, sendConfig);
  server.on("/api/wifi", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    if (busyChecking(req)) return;
    xhWifiScanSend(req);
  });
  server.on("/api/config", HTTP_POST, applyConfig, nullptr, bodyCollect);
  server.on("/api/plan", HTTP_GET, sendPlan);
  server.on("/api/plan", HTTP_POST, applyPlan, nullptr, bodyCollect);
  server.on("/api/password", HTTP_POST, applyPassword, nullptr, bodyCollect);
  server.on("/api/ch", HTTP_POST, applyChannel, nullptr, bodyCollect);
  server.on("/api/export", HTTP_POST, applyExport, nullptr, bodyCollect);
  server.on("/api/import", HTTP_POST, applyImport, nullptr, bodyCollect);

  server.on("/api/reboot", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    req->send(200, "application/json", "{\"ok\":true}");
    scheduleRestart();
  });

  server.on("/api/update/check", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    updCheckReq = true;
    req->send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/api/update/info", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    String s = String("{\"cur\":\"") + FW_VERSION + "\",\"latest\":\"" + updLatest +
               "\",\"avail\":" + (updAvail ? "true" : "false") + ",\"st\":\"" + updState +
               "\",\"url\":\"" + updUrl + "\",\"err\":\"" + updErr + "\"}";
    req->send(200, "application/json", s);
  });

  xhUpdateRoute(server, [](AsyncWebServerRequest *req, bool antworten) {
    const bool ok = xhAuthOk(req, cfg.auth);
    if (!ok && antworten) xhAuthChallenge(req);
    return ok;
  }, scheduleRestart);

  server.onNotFound([](AsyncWebServerRequest *req) { req->send(404, "text/plain", "Not found"); });
  server.begin();
}

// ---------- Setup / Loop ----------
void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.printf("DC-Dimmer %s startet\n", FW_VERSION);

  EEPROM.begin(EEPROM_SIZE);
  loadCfg();
  EEPROM.get(PLAN_OFF, plan);
  xhPlanCheck(plan, CHANNELS);
  xhClockRestore(TZ_LOCAL, planClock.last);  // läuft nach einem Neustart auch ohne WLAN weiter
  for (uint8_t ch = 0; ch < CHANNELS; ch++) channels[ch] = {};
  for (uint8_t ch = 0; ch < CHANNELS; ch++) webTarget[ch] = -1;

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);
  pcaInit();
  for (uint8_t ch = 0; ch < CHANNELS; ch++) pcaSetDuty(ch, 0);

  // Letzten Stand wiederherstellen (ohne Übergang), sonst alles aus
  if (cfg.restore) {
    for (uint8_t ch = 0; ch < CHANNELS; ch++) {
      lastBrightness[ch] = cfg.lastBri[ch] > 0 ? cfg.lastBri[ch] : 255.0f;
      if (cfg.lastOn[ch]) setTarget(ch, cfg.lastBri[ch] > 0 ? cfg.lastBri[ch] : 255.0f, 0);
    }
  }

  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(uid, sizeof(uid), "xhdc_%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  Serial.printf("uid=%s\n", uid);

  // Fünfmal kurz Strom aus und ein: WLAN vergessen, danach öffnet das Gerät sein Setup-Netz.
  // Sektor 2 im sonst ungenutzten Dateisystem-Bereich
  const bool wifiForgotten = xhPowerReset(FS_PHYS_ADDR + 2 * XH_RESET_SECTOR);
  if (wifiForgotten) {
    memset(cfg.ssid, 0, sizeof(cfg.ssid));
    memset(cfg.wpass, 0, sizeof(cfg.wpass));
    saveCfgNow();
    xhPowerResetDone();
    Serial.println("WLAN-Daten gelöscht");
  }
  WiFi.mode(WIFI_STA);
  if (wifiForgotten) {  // auch Zugangsdaten, die der Chip selbst gespeichert hat
    WiFi.persistent(true);
    WiFi.disconnect();
    WiFi.persistent(false);
  }
  WiFi.hostname("dc-dimmer");
  if (cfg.ssid[0]) WiFi.begin(cfg.ssid, cfg.wpass);

  mqtt.setBufferSize(1400);
  mqtt.setCallback(onMessage);
  setupWeb();
  lastTick = millis();
}

static void wifiTick() {
  if (WiFi.status() == WL_CONNECTED) {
    wifiLostSince = 0;
    if (apOn) {
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      apOn = false;
      Serial.println("WLAN verbunden, Setup-Netz aus");
    }
    if (!mdnsOn) {
      mdnsOn = MDNS.begin("dc-dimmer");
      Serial.printf("WLAN ok, ip=%s\n", WiFi.localIP().toString().c_str());
    }
    return;
  }
  if (!wifiLostSince) wifiLostSince = millis();
  if (!apOn && (!cfg.ssid[0] || millis() - wifiLostSince > AP_AFTER_MS)) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP("DC-Dimmer-Setup");
    apOn = true;
    Serial.println("kein WLAN, Setup-Netz DC-Dimmer-Setup offen");
  }
}

void loop() {
  static unsigned long lastReport = 0;
  if (millis() - lastReport >= 5000) {
    lastReport = millis();
    Serial.printf("wifi=%d ip=%s rssi=%d mqtt=%d uid=%s fw=%s\n",
                  (int)WiFi.status(), WiFi.localIP().toString().c_str(),
                  (int)WiFi.RSSI(), mqtt.state(), uid, FW_VERSION);
  }

  xhPowerResetLoop();
  wifiTick();
  timeTick();
  const bool scanning = xhWifiScanBusy();
  xhWifiScanTick(true);
  if (scanning && !xhWifiScanBusy() && cfg.ssid[0] && WiFi.status() != WL_CONNECTED) WiFi.begin(cfg.ssid, cfg.wpass);

  if (WiFi.status() == WL_CONNECTED && !mqtt.connected()) {
    static unsigned long lastTry = 0;
    if (millis() - lastTry > 5000) {
      lastTry = millis();
      mqttConnectAndSetup();
    }
  }
  mqtt.loop();
  if (publishAllPending && mqtt.connected()) {
    publishAllPending = false;
    publishAll();
  }

  planTick();
  webTick();
  if (millis() - lastTick >= TICK_MS) fadeTick();

  if (cfgDirty && millis() - cfgDirtySince > SAVE_DELAY_MS) saveCfgNow();

  // Die Prüfung blockiert loop() einige Sekunden: nicht während einer Überblendung
  bool fading = false;
  for (uint8_t ch = 0; ch < CHANNELS; ch++) fading |= channels[ch].level != channels[ch].target;
  if (!fading) updateTick();
  static String reported;  // Ergebnis der Prüfung melden
  if (updState == "idle" && updLatest != reported && mqtt.connected()) {
    reported = updLatest;
    publishFwState();
  }

  // Kein Weg zurück ins WLAN: neu starten, aber nur solange nichts eingeschaltet ist
  bool lit = false;
  for (uint8_t ch = 0; ch < CHANNELS; ch++) lit |= channels[ch].level > 0 || channels[ch].target > 0;
  if (!restartPending && xhWifiRescue(cfg.ssid[0], !lit)) scheduleRestart();
  if (restartPending && (int32_t)(millis() - restartAt) >= 0) {
    if (cfgDirty) saveCfgNow();
    ESP.restart();
  }
}
