# xtreme house 12-V-Dimmer

[English](README.md) · **Deutsch**

Eigene Firmware für einen 16-Kanal-12-V-Dimmer auf einem Wemos D1 mini (ESP8266) mit PCA9685-PWM-Treiber.
Das Fading läuft in der Firmware, Home Assistant findet die 16 Lichter über MQTT-Discovery.

## Verdrahtung

| D1 mini | PCA9685 |
|---|---|
| D1 (GPIO5) | SCL |
| D2 (GPIO4) | SDA |
| 3V3, GND | VCC, GND |

Der PCA9685 hat die Adresse `0x40`, PWM-Frequenz 1 kHz, Gamma 2.8 (dieselben Werte wie beim bisherigen ESPHome-Dimmer).

## Einrichtung

1. `src/secrets.h.example` nach `src/secrets.h` kopieren und WLAN- und MQTT-Daten eintragen. Die Datei bleibt lokal.
2. Mit PlatformIO bauen und flashen: `pio run -e d1_mini -t upload`.
3. Die 16 Lichter erscheinen in Home Assistant unter dem Gerät *12V-Dimmer* (MQTT-Discovery).

## Fading

- Standard-Übergang: 1,5 s. Home Assistant kann einen eigenen `transition`-Wert in Sekunden senden.
- Helligkeit von 0 bis 255 in Schritten von 20 ms.
- Beim Start sind alle Kanäle aus.

## Lizenz

Kostenlos für den privaten Gebrauch, kommerzielle Nutzung nur mit Erlaubnis. Gleiche Bedingungen wie die anderen xtreme-house-Repositories.
