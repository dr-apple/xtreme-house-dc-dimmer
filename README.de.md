# xtreme house DC-Dimmer

[English](README.md) · **Deutsch**

Eigene Firmware für einen 16-Kanal-DC-Dimmer auf einem Wemos D1 mini (ESP8266) mit PCA9685-PWM-Treiber.
Das Fading läuft in der Firmware, Home Assistant findet die 16 Lichter über MQTT-Discovery, und alles lässt sich auch in der Weboberfläche einrichten.

## Funktionen

- 16 Kanäle mit Namen und Räumen, über MQTT-Discovery in Home Assistant
- Fading mit einstellbarem Standard-Übergang (Standard 1,5 s)
- Einstellbarer Dimmbereich (min./max. in %) und Auflösung (100, 255 oder 4096 Schritte)
- Letzter Stand nach einem Neustart wiederherstellen (optional)
- Weboberfläche auf Deutsch und Englisch, helles und dunkles Design
- Optionales Passwort für die Weboberfläche (HTTP Basic, aus dem xtreme-house-Core)
- Gesicherter (verschlüsselter) oder einfacher Export und Import der Konfiguration
- Firmware-Updates aus den GitHub-Releases oder Upload einer `.bin`-Datei
- Statuszeile über die serielle Schnittstelle alle 5 Sekunden zum Debuggen

## Verdrahtung

| D1 mini | PCA9685 |
|---|---|
| D1 (GPIO5) | SCL |
| D2 (GPIO4) | SDA |
| 3V3, GND | VCC, GND |

Der PCA9685 hat die Adresse `0x40`, PWM-Frequenz 1 kHz, Gamma 2.8 (dieselben Werte wie beim bisherigen ESPHome-Dimmer).

## Einrichtung

1. `src/secrets.h.example` nach `src/secrets.h` kopieren und WLAN- und MQTT-Daten eintragen. Die Datei bleibt lokal und gehört nicht zum Repository.
2. Mit PlatformIO bauen und flashen: `pio run -e d1_mini -t upload`.
3. Die Weboberfläche unter `http://dc-dimmer.local` öffnen oder unter der IP-Adresse aus der seriellen Ausgabe.
4. Kommt 60 Sekunden lang keine WLAN-Verbindung zustande, öffnet das Gerät einen eigenen Access Point `DC-Dimmer-Setup`.

## Home Assistant

Das Gerät erscheint unter *DC-Dimmer* mit einem Licht pro Kanal. Gerätename und Raum lassen sich in der Weboberfläche unter *Einstellungen* ändern; Kanalnamen und Räume werden im Reiter *Status* bearbeitet.

## Fading

- Standard-Übergang: 1,5 s, einstellbar in der Weboberfläche. Home Assistant kann einen eigenen `transition`-Wert in Sekunden senden.
- Nach dem Start sind alle Kanäle aus, außer *Nach Neustart* steht auf *Letzter Stand*.

## Lizenz

Kostenlos für den privaten Gebrauch, kommerzielle Nutzung nur mit Erlaubnis. Gleiche Bedingungen wie die anderen xtreme-house-Repositories.
