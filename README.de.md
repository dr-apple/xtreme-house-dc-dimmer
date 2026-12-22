# xtreme house DC-Dimmer

[English](README.md) · **Deutsch**

Eigene Firmware für einen 16-Kanal-DC-Dimmer auf einem Wemos D1 mini (ESP8266) mit PCA9685-PWM-Treiber.
Das Fading läuft in der Firmware, Home Assistant findet die 16 Lichter über MQTT-Discovery, und alles lässt sich auch in der Weboberfläche einrichten.

![Ablauf: Home Assistant, MQTT und Firmware](docs/images/dimmer-ablauf.de.svg)

## Funktionen

- 16 Kanäle mit Namen und Räumen, über MQTT-Discovery in Home Assistant
- Fading in der Firmware mit einstellbarem Standard-Übergang (Standard 1,5 s) oder eigenem `transition`-Wert aus Home Assistant
- Live-Meldung während der Fahrt im 1-%-Raster, damit Home Assistant den Verlauf zeigt (ab 0.2.19)
- Einstellbarer Dimmbereich (min./max. in %) und Auflösung (100, 255 oder 4096 Schritte)
- Gamma-Korrektur für gleichmäßig wirkendes Dimmen
- Letzter Stand nach einem Neustart wiederherstellen (optional)
- Weboberfläche auf Deutsch und Englisch, helles und dunkles Design
- Optionales Passwort für die Weboberfläche (HTTP Basic, aus dem xtreme-house-Core)
- Gesicherter (verschlüsselter) oder einfacher Export und Import der Konfiguration
- Firmware-Updates aus den GitHub-Releases oder Upload einer `.bin`-Datei
- Neustart-Schaltfläche in Home Assistant und über die Weboberfläche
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

### Weboberfläche

Steuerung aller 16 Kanäle mit Schiebereglern und Ein-/Aus-Schalter:

![Weboberfläche: Steuerung](docs/images/web-steuerung.jpg)

Gerätestatus (Name, Raum, Version, IP, Signal, MQTT-Verbindung):

![Weboberfläche: Status](docs/images/web-status.jpg)

### Firmware über die Weboberfläche aktualisieren

- Im Firmware-Bereich der Weboberfläche auf Updates prüfen und die neueste Version aus den GitHub-Releases einspielen.
- Oder eine `.bin`-Datei hochladen (`firmware.bin` aus dem Release).

![Weboberfläche: Firmware](docs/images/web-firmware.jpg)

### Firmware per Kommandozeile aktualisieren

```bash
curl -F "firmware=@firmware.bin;type=application/octet-stream" http://192.168.1.147/api/update
```

Erwartete Antwort: `{"ok":true}`. Danach startet das Gerät neu.

## Home Assistant

Das Gerät erscheint unter *DC-Dimmer* mit einem Licht pro Kanal. Jeder Kanal ist ein eigenes Gerät (`uid_chNN`), das sich in Home Assistant einem Raum zuordnen lässt.

Gerätename und Raum lassen sich in der Weboberfläche unter *Einstellungen* ändern; Kanalnamen und Räume werden im Reiter *Status* bearbeitet.

Gerätedetails in Home Assistant:

![Home Assistant: Gerät](docs/images/ha-geraet.jpg)

### Was Home Assistant senden kann

| Befehl | Wirkung |
|---|---|
| `light.turn_on` | Einschalten, letzte Helligkeit oder 255 |
| `light.turn_on` mit `brightness` (0–255) | Auf diese Helligkeit fahren |
| `light.turn_on` mit `brightness_pct` | Auf diesen Prozentwert fahren |
| `light.turn_on` mit `transition` (Sekunden, 0–600) | Eigene Übergangszeit für diesen Befehl |
| `light.turn_off` | Ausschalten |
| `light.turn_off` mit `transition` | Ausschalten mit Übergang |

Die Übergangszeit eines Befehls überschreibt den Standardwert aus der Weboberfläche.

## Fading

- Standard-Übergang: 1,5 s, einstellbar in der Weboberfläche.
- Mit `transition` aus Home Assistant kann jeder Befehl eine eigene Übergangszeit haben.
- Nach dem Start sind alle Kanäle aus, außer *Nach Neustart* steht auf *Letzter Stand*.

### Live-Meldung während der Fahrt

Während eine Fahrt läuft, meldet das Gerät die aktuelle Helligkeit an Home Assistant, sobald sie sich um 1 % (2,55 von 255) geändert hat. Die Lampe zeigt so den echten Verlauf statt nur den Zielwert.

- Die Meldung läuft nur während einer Fahrt mit Übergangszeit. Ein Sofortbefehl (Übergang 0) springt direkt auf das Ziel.
- Über `transition` aus Home Assistant bekommt man den sichtbaren Verlauf, zum Beispiel bei einem langen Tastendruck.

**Hinweis:** Die Übergangszeit der Weboberfläche gilt nur für Befehle ohne eigenen Wert. Ein Befehl über die HTTP-Schnittstelle (`/api/ch`) verwendet immer die Übergangszeit aus der Konfiguration.

## MQTT

Das Gerät verwendet die Topics unter `xhdc/<uid>/`:

| Topic | Inhalt |
|---|---|
| `xhdc/<uid>/chNN/state` | Zustand `ON`/`OFF` und `brightness` (0–255), retained |
| `xhdc/<uid>/chNN/set` | Befehl von Home Assistant, JSON mit `state` und/oder `brightness` und `transition` |
| `xhdc/<uid>/availability` | Online-/Offline-Status des Geräts |
| `homeassistant/…` | MQTT-Discovery, wird beim Start gesendet |

`NN` ist die Kanalnummer mit zwei Stellen (`01` bis `16`). `<uid>` ist die Geräte-ID aus der MAC-Adresse.

## HTTP-Schnittstelle

| Endpunkt | Methode | Zweck |
|---|---|---|
| `/api/state` | GET | Gerätezustand, Kanäle und Helligkeit |
| `/api/config` | GET / POST | Konfiguration lesen und speichern |
| `/api/ch` | POST | Kanal setzen, z. B. `{"ch":0,"brightness":128}`. Der Kanal zählt ab **0** |
| `/api/update/check` | POST | Nach neuen Firmware-Versionen suchen |
| `/api/update/info` | GET | Stand der Update-Prüfung |
| `/api/update` | POST | Firmware-Datei hochladen (`firmware=@…`) |
| `/api/reboot` | POST | Gerät neu starten |
| `/api/password` | POST | Passwort für die Weboberfläche setzen |
| `/api/export`, `/api/import` | POST | Konfiguration sichern und wiederherstellen |

Bei gesetztem Passwort brauchen alle Aufrufe HTTP Basic.

## Häufige Fragen

- **Die Lampe springt, statt zu dimmen:** Der Befehl hatte keine Übergangszeit. Mit `transition` in Home Assistant oder einem Standard-Übergang über 0 s in der Weboberfläche läuft der Verlauf sichtbar.
- **Home Assistant zeigt nur den Zielwert:** Das Gerät muss mindestens Version 0.2.19 haben. Die Version steht in `/api/state` im Feld `fw`.
- **Die Lampe ist nach dem Start aus:** Bei *Nach Neustart* auf *Letzter Stand* stellen.
- **Gerät nicht erreichbar:** Mit `ping dc-dimmer.local` prüfen oder die IP-Adresse aus dem Router holen. Bleibt das WLAN aus, startet der Access Point `DC-Dimmer-Setup`.

## Lizenz

Kostenlos für den privaten Gebrauch, kommerzielle Nutzung nur mit Erlaubnis. Gleiche Bedingungen wie die anderen xtreme-house-Repositories.
