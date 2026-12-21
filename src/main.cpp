// xtreme house 12-V-Dimmer (Wemos D1 mini / ESP8266 + PCA9685)
// 16 PWM-Kanäle, Fading in der Firmware, Home-Assistant-Discovery über MQTT.
//
// Verdrahtung: PCA9685 an D1 (SCL) und D2 (SDA), Adresse 0x40.

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <math.h>
#include "secrets.h"

// ---------- Hardware ----------
static const uint8_t PCA_ADDR = 0x40;
static const uint16_t PWM_FREQ_HZ = 1000;   // wie bisher im ESPHome-Dimmer
static const float GAMMA = 2.8f;            // wie bisher im ESPHome-Dimmer
static const uint8_t SDA_PIN = D2;          // GPIO4
static const uint8_t SCL_PIN = D1;          // GPIO5

// ---------- Kanäle ----------
static const uint8_t CHANNELS = 16;
// Testnamen: bewusst anders als der ESPHome-Dimmer, damit keine Entitäten kollidieren.
static const char* const CHANNEL_NAMES[CHANNELS] = {
  "Testlampe 1", "Testlampe 2", "Testlampe 3", "Testlampe 4",
  "Testlampe 5", "Testlampe 6", "Testlampe 7", "Testlampe 8",
  "Testlampe 9", "Testlampe 10", "Testlampe 11", "Testlampe 12",
  "Testlampe 13", "Testlampe 14", "Testlampe 15", "Testlampe 16",
};

// ---------- Fading ----------
static const unsigned long TICK_MS = 20;            // Schrittintervall
static const uint16_t DEFAULT_TRANSITION_MS = 1500; // wie default_transition_length

struct Channel {
  float level;          // aktuelle Helligkeit 0..255
  float target;         // Zielhelligkeit 0..255
  float rate;           // Änderung pro ms
  float lastOnLevel;    // letzte Helligkeit > 0, für "ON" ohne Wert
  uint16_t lastDuty;    // zuletzt an den PCA gesendeter Wert
};

static Channel channels[CHANNELS];
static unsigned long lastTick = 0;

// ---------- Netzwerk ----------
WiFiClient wifi;
PubSubClient mqtt(wifi);
static char uid[24];      // z. B. xh12v_a1b2c3d4e5f6
static char topic[96];

// ---------- PCA9685 ----------
static void pcaWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(PCA_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

static void pcaInit() {
  // Vorteiler für PWM_FREQ_HZ: round(25 MHz / (4096 * f)) - 1
  uint8_t prescale = (uint8_t)(roundf(25000000.0f / (4096.0f * PWM_FREQ_HZ)) - 1);
  pcaWrite(0x00, 0x10);          // MODE1: schlafen, nötig zum Setzen des Vorteilers
  pcaWrite(0xFE, prescale);      // PRE_SCALE
  pcaWrite(0x00, 0x20);          // MODE1: aufwachen, Auto-Increment
  delay(1);
}

// duty 0..4095; 0 wird als komplett aus geschrieben (Bit 4 von OFF_H)
static void pcaSetDuty(uint8_t ch, uint16_t duty) {
  // Register je Kanal: ON_L, ON_H, OFF_L, OFF_H (ab 0x06 + 4*ch)
  Wire.beginTransmission(PCA_ADDR);
  Wire.write(0x06 + 4 * ch);
  Wire.write(0x00);                       // ON_L: ab Zählerstand 0 an
  Wire.write(0x00);                       // ON_H
  if (duty == 0) {
    Wire.write(0x00);                     // OFF_L
    Wire.write(0x10);                     // OFF_H, Bit 4: komplett aus
  } else {
    Wire.write(duty & 0xFF);              // OFF_L
    Wire.write((duty >> 8) & 0x0F);       // OFF_H
  }
  Wire.endTransmission();
}

// Helligkeit 0..255 -> PWM-Tastgrad mit Gamma, wie das ESPHome-Gerät
static uint16_t levelToDuty(float level) {
  if (level <= 0.5f) return 0;
  float f = powf(level / 255.0f, GAMMA);
  return (uint16_t)lroundf(f * 4095.0f);
}

// ---------- Fading-Engine ----------
static void setTarget(uint8_t ch, float target, uint16_t transitionMs) {
  Channel& c = channels[ch];
  c.target = target;
  float diff = fabsf(c.target - c.level);
  if (transitionMs == 0) {
    c.level = c.target;
    c.rate = 0;
  } else {
    c.rate = diff / (float)transitionMs;
  }
  if (target > 0) c.lastOnLevel = target;
}

static void fadeTick() {
  unsigned long now = millis();
  float dt = (float)(now - lastTick);
  lastTick = now;
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    Channel& c = channels[ch];
    if (c.level != c.target) {
      float step = c.rate * dt;
      if (c.level < c.target) c.level = fminf(c.target, c.level + step);
      else                    c.level = fmaxf(c.target, c.level - step);
      if (c.rate == 0) c.level = c.target;
    }
    uint16_t duty = levelToDuty(c.level);
    if (duty != c.lastDuty) {
      pcaSetDuty(ch, duty);
      c.lastDuty = duty;
    }
  }
}

// ---------- MQTT ----------
static void topicFor(char* buf, size_t len, uint8_t ch, const char* suffix) {
  snprintf(buf, len, "xh12v/%s/ch%02u/%s", uid, ch + 1, suffix);
}

static void publishState(uint8_t ch) {
  Channel& c = channels[ch];
  bool on = c.target > 0;
  StaticJsonDocument<96> doc;
  doc["state"] = on ? "ON" : "OFF";
  doc["brightness"] = (int)lroundf(on ? c.target : 0);
  char payload[96];
  serializeJson(doc, payload, sizeof(payload));
  topicFor(topic, sizeof(topic), ch, "state");
  mqtt.publish(topic, payload, true);
}

static void publishDiscovery(uint8_t ch) {
  char objectId[40];
  snprintf(objectId, sizeof(objectId), "%s_ch%02u", uid, ch + 1);

  StaticJsonDocument<768> doc;
  doc["name"] = CHANNEL_NAMES[ch];
  doc["unique_id"] = objectId;
  doc["schema"] = "json";
  doc["brightness"] = true;
  doc["brightness_scale"] = 255;
  doc["suggested_area"] = "Labor";

  char buf[96];
  topicFor(buf, sizeof(buf), ch, "set");
  doc["command_topic"] = buf;
  topicFor(buf, sizeof(buf), ch, "state");
  doc["state_topic"] = buf;
  snprintf(buf, sizeof(buf), "xh12v/%s/availability", uid);
  doc["availability_topic"] = buf;

  JsonObject dev = doc.createNestedObject("device");
  dev["identifiers"][0] = uid;
  dev["name"] = "Testdimmer";
  dev["manufacturer"] = "xtreme house";
  dev["model"] = "16-Kanal-Dimmer (D1 mini)";

  char payload[768];
  size_t n = serializeJson(doc, payload, sizeof(payload));
  (void)n;
  char cfgTopic[96];
  snprintf(cfgTopic, sizeof(cfgTopic), "homeassistant/light/%s/config", objectId);
  mqtt.publish(cfgTopic, payload, true);
}

static void handleCommand(uint8_t ch, const char* payload) {
  StaticJsonDocument<192> doc;
  if (deserializeJson(doc, payload)) return;

  uint16_t transitionMs = DEFAULT_TRANSITION_MS;
  if (doc.containsKey("transition")) {
    float s = doc["transition"].as<float>();
    if (s >= 0 && s <= 600) transitionMs = (uint16_t)(s * 1000.0f);
  }

  const char* state = doc["state"] | "";
  Channel& c = channels[ch];
  if (strcmp(state, "OFF") == 0) {
    setTarget(ch, 0, transitionMs);
  } else if (strcmp(state, "ON") == 0 || doc.containsKey("brightness")) {
    float target;
    if (doc.containsKey("brightness")) {
      target = constrain(doc["brightness"].as<float>(), 1.0f, 255.0f);
    } else {
      target = c.lastOnLevel > 0 ? c.lastOnLevel : 255.0f;
    }
    setTarget(ch, target, transitionMs);
  } else {
    return;
  }
  publishState(ch);
}

static void onMessage(char* t, byte* payload, unsigned int length) {
  // Topic: xh12v/<uid>/chNN/set
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    char expected[96];
    topicFor(expected, sizeof(expected), ch, "set");
    if (strcmp(t, expected) == 0) {
      char body[192];
      unsigned int n = length < sizeof(body) - 1 ? length : sizeof(body) - 1;
      memcpy(body, payload, n);
      body[n] = '\0';
      handleCommand(ch, body);
      return;
    }
  }
}

static void mqttConnectAndSetup() {
  char avail[64];
  snprintf(avail, sizeof(avail), "xh12v/%s/availability", uid);
  if (!mqtt.connect(uid, MQTT_USER, MQTT_PASS, avail, 0, true, "offline")) return;

  mqtt.publish(avail, "online", true);
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    publishDiscovery(ch);
    topicFor(topic, sizeof(topic), ch, "set");
    mqtt.subscribe(topic);
    publishState(ch);
  }
}

// ---------- Setup / Loop ----------
void setup() {
  Serial.begin(115200);

  // Alle Kanäle aus beim Start (wie restore_mode ALWAYS_OFF)
  for (uint8_t ch = 0; ch < CHANNELS; ch++) {
    channels[ch] = {0, 0, 0, 0, 0};
  }

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);
  pcaInit();
  for (uint8_t ch = 0; ch < CHANNELS; ch++) pcaSetDuty(ch, 0);

  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(uid, sizeof(uid), "xh12v_%02x%02x%02x%02x%02x%02x",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(900);
  mqtt.setCallback(onMessage);

  lastTick = millis();
}

void loop() {
  static unsigned long lastReport = 0;
  if (millis() - lastReport >= 5000) {
    lastReport = millis();
    Serial.printf("wifi=%d ip=%s rssi=%d mqtt=%d uid=%s\n",
                  (int)WiFi.status(), WiFi.localIP().toString().c_str(),
                  (int)WiFi.RSSI(), mqtt.state(), uid);
  }
  if (WiFi.status() == WL_CONNECTED && !mqtt.connected()) {
    static unsigned long lastTry = 0;
    if (millis() - lastTry > 5000) {
      lastTry = millis();
      mqttConnectAndSetup();
    }
  }
  mqtt.loop();

  static unsigned long lastFade = 0;
  if (millis() - lastFade >= TICK_MS) {
    lastFade = millis();
    fadeTick();
  }
}
