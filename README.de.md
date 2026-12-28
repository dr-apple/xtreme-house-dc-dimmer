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
- Zeitschaltuhr mit 16 Schaltzeiten je Wochentag, läuft im Gerät auch ohne Home Assistant, siehe [unten](#zeitschaltuhr) (ab 0.2.26)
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
3. Die Weboberfläche unter `http://dc-dimmer.local` öffnen (ab 0.2.29 mit eigenem Gerätenamen `http://<gerätename>.local`) oder unter der IP-Adresse aus der seriellen Ausgabe.
4. Kommt 60 Sekunden lang keine WLAN-Verbindung zustande, öffnet das Gerät einen eigenen Access Point `DC-Dimmer-Setup`. Dort `http://192.168.4.1` öffnen und unter *Einstellungen → Netzwerk* das WLAN eintragen. *WLAN suchen* zeigt die Netze in der Nähe, antippen übernimmt den Namen (ab 0.2.25).

**WLAN zurücksetzen:** Fünfmal kurz hintereinander den Strom aus- und einschalten (jeweils unter 10 s). Nur die WLAN-Daten werden gelöscht, der Access Point öffnet sich sofort (ab 0.2.25).

**Update-Prüfung vor 0.2.25:** GitHub hat am 26.12.2026 das Zertifikat gewechselt. Ältere Versionen melden beim Prüfen seitdem `http -1`. Dann einmal die neue Firmware-Datei unter *Einstellungen → Firmware* hochladen oder das Update in Home Assistant installieren.

**WLAN nicht wiedergefunden:** Findet das Modul 10 Minuten lang nicht ins WLAN zurück, startet es von selbst neu, aber nur solange kein Ausgang eingeschaltet ist. Ist jemand mit dem Setup-Netz verbunden, wartet es (ab 0.2.27). Uhrzeit und Zeitplan laufen über den Neustart weiter (ab 0.2.28). In 0.2.27 stand der Zeitplan danach still, bis wieder WLAN da war.

### Weboberfläche

Steuerung aller 16 Kanäle mit Schiebereglern und Ein-/Aus-Schalter:

![Weboberfläche: Steuerung](docs/images/web-steuerung.jpg)

Gerätestatus (Name, Raum, Version, IP, Signal, MQTT-Verbindung):

![Weboberfläche: Status](docs/images/web-status.jpg)

*Einstellungen → Konfiguration*: Gerätename, Raum und die 16 Kanäle:

![Weboberfläche: Kanäle](docs/images/web-konfiguration.jpg)

Darunter Dimmbereich, Auflösung, Standard-Übergang und Verhalten nach einem Neustart:

![Weboberfläche: Dimm-Einstellungen](docs/images/web-dimmen.jpg)

### Firmware über die Weboberfläche aktualisieren

- Im Firmware-Bereich der Weboberfläche auf Updates prüfen und die neueste Version aus den GitHub-Releases einspielen.
- Oder eine `.bin`-Datei hochladen (`xhdc-<Version>.bin` aus dem Release).

![Weboberfläche: Firmware](docs/images/web-firmware.jpg)

### Firmware per Kommandozeile aktualisieren

```bash
curl -F "firmware=@xhdc-0.2.29.bin;type=application/octet-stream" http://dc-dimmer.local/api/update
```

Erwartete Antwort: `{"ok":true}`. Danach startet das Gerät neu.

## Home Assistant

Das Gerät erscheint unter *DC-Dimmer* mit einem Licht pro Kanal. Jeder Kanal ist ein eigenes Gerät (`uid_chNN`), das sich in Home Assistant einem Raum zuordnen lässt.

Gerätename, Kanalnamen und Räume änderst du in der Weboberfläche unter *Einstellungen → Konfiguration*.

Gerätedetails in Home Assistant:

![Home Assistant: Gerät](docs/images/ha-geraet.png)

Eine Lampe während einer langsamen Fahrt, Home Assistant zeigt den aktuellen Wert:

![Home Assistant: Lampe während der Fahrt](docs/images/ha-lampe.png)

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

- Standard-Übergang: 1,5 s, in der Weboberfläche von 0 bis 60 s einstellbar.
- Mit `transition` aus Home Assistant kann jeder Befehl eine eigene Übergangszeit von 0 bis 600 s haben. Vor 0.2.21 liefen Werte über 65 s über und wurden zu kurz.
- Nach dem Start sind alle Kanäle aus, außer *Nach Neustart* steht auf *Letzter Stand*.

### Live-Meldung während der Fahrt

Während eine Fahrt läuft, meldet das Gerät die aktuelle Helligkeit in 1-%-Schritten an Home Assistant, höchstens alle 50 ms je Kanal. Am Ende kommt immer der genaue Zielwert.

- **Übergang 0:** Die Lampe springt direkt auf das Ziel, es gibt nur eine Meldung.
- **Ausschalten:** Home Assistant zeigt sofort *aus*, auch wenn die Lampe noch ausblendet.
- **Kleine Schritte bis 5 %**, wie beim Dimmen mit gehaltenem Taster: Der Wert wird innerhalb von 0,2 s bis zum Ziel gemeldet. So rechnet Home Assistant den nächsten Schritt vom richtigen Wert aus.

**Hinweis:** Die Übergangszeit der Weboberfläche gilt nur für Befehle ohne eigenen Wert. Ein Befehl über die HTTP-Schnittstelle (`/api/ch`) verwendet immer die Übergangszeit aus der Konfiguration.

## Zeitschaltuhr

Ab 0.2.26 gibt es den Reiter *Zeitplan* mit bis zu 16 Schaltzeiten. Jede hat eine Uhrzeit, Wochentage, einen Kanal und eine Aktion: an, aus oder eine Helligkeit in Prozent. Einzelne Zeiten oder die ganze Zeitschaltuhr lassen sich pausieren.

![Weboberfläche: Zeitplan](docs/images/web-zeitplan.jpg)

- Der Plan liegt im Gerät und läuft auch ohne Home Assistant, MQTT und WLAN. Sommer- und Winterzeit stellt es selbst um
- *An* schaltet auf die letzte Helligkeit. Alle Aktionen fahren mit dem Standard-Übergang
- Die Uhrzeit kommt aus dem Netz. Nach einem Stromausfall schaltet der Plan erst wieder, wenn das Gerät sie einmal geholt hat. Verpasstes holt es nicht nach
- Ist der MQTT-Server nicht erreichbar, schaltet der Plan bis zu 5 s später
- In Home Assistant: Schalter *Zeitschaltuhr* und Sensor *Nächste Schaltung*. Bearbeiten lässt sich der Plan dort mit der [xtreme-house-Integration](https://github.com/dr-apple/xtreme-house-integration) ab 0.1.53: Gerät öffnen → *Besuchen*

## MQTT

Das Gerät verwendet die Topics unter `xhdc/<uid>/`:

| Topic | Inhalt |
|---|---|
| `xhdc/<uid>/chNN/state` | Zustand `ON`/`OFF` und `brightness` (0–255), retained |
| `xhdc/<uid>/chNN/set` | Befehl von Home Assistant, JSON mit `state` und/oder `brightness` und `transition` |
| `<uid>/availability` | Online-/Offline-Status des Geräts. Bis 0.2.25 unter `xhdc/<uid>/availability` |
| `<uid>/plan/state`, `<uid>/plan/set` | Zeitplan als JSON lesen und ersetzen (ab 0.2.26) |
| `<uid>/plan/info` | Kanäle und Aktionen, die sich planen lassen |
| `<uid>/plan_on/state`, `<uid>/plan_on/set` | Zeitschaltuhr `ON` oder `OFF` (pausiert) |
| `<uid>/plan_next/state` | Nächste Schaltung als Text |
| `<uid>/fw/state` | Firmware-Stand und IP-Adresse, JSON, retained (ab 0.2.24). Damit installiert die [xtreme-house-Integration](https://github.com/dr-apple/xtreme-house-integration) Updates |
| `<uid>/reboot/set` | Befehl `PRESS` startet das Gerät neu |
| `homeassistant/…` | MQTT-Discovery, wird beim Start gesendet |

`NN` ist die Kanalnummer mit zwei Stellen (`01` bis `16`). `<uid>` ist die Geräte-ID aus der MAC-Adresse.

## HTTP-Schnittstelle

| Endpunkt | Methode | Zweck |
|---|---|---|
| `/api/state` | GET | Gerätezustand, Kanäle und Helligkeit |
| `/api/config` | GET / POST | Konfiguration lesen und speichern |
| `/api/ch` | POST | Kanal setzen, z. B. `{"ch":0,"brightness":128}` oder `{"ch":0,"on":false}`. Der Kanal zählt ab **0** |
| `/api/plan` | GET / POST | Zeitplan lesen und speichern (ab 0.2.26) |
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
