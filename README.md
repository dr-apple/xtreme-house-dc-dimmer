# xtreme house DC dimmer

**English** · [Deutsch](README.de.md)

Custom firmware for a 16-channel DC dimmer on a Wemos D1 mini (ESP8266) with a PCA9685 PWM driver.
Fading runs in the firmware, Home Assistant finds the 16 lights through MQTT discovery, and everything can also be set up in the web interface.

![Flow: Home Assistant, MQTT and firmware](docs/images/dimmer-ablauf.de.svg)

## Features

- 16 channels with names and rooms, sent to Home Assistant through MQTT discovery
- Fading in the firmware with an adjustable default transition (default 1.5 s) or a per-command `transition` from Home Assistant
- Live report during a fade in 1 % steps, so Home Assistant shows the real curve (from 0.2.19)
- Adjustable dim range (min./max. in %) and resolution (100, 255 or 4096 steps)
- Gamma correction for even-looking dimming
- Restore the last state after a reboot (optional)
- Web interface in German and English, light and dark theme
- Optional password for the web interface (HTTP Basic, from the xtreme house core)
- Encrypted or plain backup export and import of the configuration
- Firmware updates from GitHub releases, or upload of a `.bin` file
- Reboot button in Home Assistant and in the web interface
- Serial status line every 5 seconds for debugging

## Wiring

| D1 mini | PCA9685 |
|---|---|
| D1 (GPIO5) | SCL |
| D2 (GPIO4) | SDA |
| 3V3, GND | VCC, GND |

The PCA9685 uses address `0x40`, PWM frequency 1 kHz, gamma 2.8 (the same values as the former ESPHome dimmer).

## Setup

1. Copy `src/secrets.h.example` to `src/secrets.h` and enter your Wi-Fi and MQTT values. The file stays local and is not part of the repository.
2. Build and flash with PlatformIO: `pio run -e d1_mini -t upload`.
3. Open the web interface at `http://dc-dimmer.local` or at the IP address shown in the serial output.
4. If no Wi-Fi connection is possible for 60 seconds, the device opens its own access point `DC-Dimmer-Setup`.

### Web interface

Control of all 16 channels with sliders and on/off switches:

![Web interface: control](docs/images/web-steuerung.jpg)

Device status (name, room, version, IP, signal, MQTT connection):

![Web interface: status](docs/images/web-status.jpg)

### Update the firmware in the web interface

- In the firmware area of the web interface, check for updates and install the latest release from GitHub.
- Or upload a `firmware.bin` file from a release.

![Web interface: firmware](docs/images/web-firmware.jpg)

### Update the firmware from the command line

```bash
curl -F "firmware=@firmware.bin;type=application/octet-stream" http://192.168.1.147/api/update
```

Expected response: `{"ok":true}`. The device then reboots.

## Home Assistant

The device appears under *DC-Dimmer* with one light per channel. Each channel is its own device (`uid_chNN`) and can be assigned to a room in Home Assistant.

The device name and room are changed in the web interface under *Settings*. Channel names and rooms are edited in the *Status* tab.

Device details in Home Assistant:

![Home Assistant: device](docs/images/ha-geraet.jpg)

### What Home Assistant can send

| Command | Effect |
|---|---|
| `light.turn_on` | Turn on at the last brightness, or 255 |
| `light.turn_on` with `brightness` (0–255) | Fade to this brightness |
| `light.turn_on` with `brightness_pct` | Fade to this percentage |
| `light.turn_on` with `transition` (seconds, 0–600) | Own transition time for this command |
| `light.turn_off` | Turn off |
| `light.turn_off` with `transition` | Turn off with a transition |

A transition sent with a command overrides the default from the web interface.

## Fading

- Default transition: 1.5 s, adjustable in the web interface.
- With `transition` from Home Assistant, each command can have its own transition time.
- After a start all channels are off, unless *After reboot* is set to *Last state*.

### Live report during a fade

While a fade runs, the device reports the current brightness to Home Assistant whenever it has changed by 1 % (2.55 of 255). The light therefore shows the real curve, not only the target value.

- The report only happens during a fade with a transition. A command with transition 0 jumps straight to the target.
- Use `transition` from Home Assistant to get a visible curve, for example for a long press.

**Note:** The transition set in the web interface applies only to commands without their own value. A command sent through the HTTP API (`/api/ch`) always uses the transition from the configuration.

## MQTT

The device uses topics under `xhdc/<uid>/`:

| Topic | Content |
|---|---|
| `xhdc/<uid>/chNN/state` | `ON`/`OFF` state and `brightness` (0–255), retained |
| `xhdc/<uid>/chNN/set` | Command from Home Assistant, JSON with `state` and/or `brightness` and `transition` |
| `xhdc/<uid>/availability` | Online/offline status of the device |
| `homeassistant/…` | MQTT discovery, sent at startup |

`NN` is the channel number with two digits (`01` to `16`). `<uid>` is the device ID derived from the MAC address.

## HTTP API

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/state` | GET | Device state, channels and brightness |
| `/api/config` | GET / POST | Read and save the configuration |
| `/api/ch` | POST | Set a channel, e.g. `{"ch":0,"brightness":128}`. Channels count from **0** |
| `/api/update/check` | POST | Check for new firmware versions |
| `/api/update/info` | GET | Status of the update check |
| `/api/update` | POST | Upload a firmware file (`firmware=@…`) |
| `/api/reboot` | POST | Reboot the device |
| `/api/password` | POST | Set the web interface password |
| `/api/export`, `/api/import` | POST | Back up and restore the configuration |

When a password is set, every call needs HTTP Basic.

## FAQ

- **The light jumps instead of fading:** The command had no transition. Use `transition` in Home Assistant or a default above 0 s in the web interface.
- **Home Assistant only shows the target value:** The device needs version 0.2.19 or later. The version is in the `fw` field of `/api/state`.
- **The light is off after a start:** Set *After reboot* to *Last state*.
- **Device not reachable:** Check with `ping dc-dimmer.local` or look up the IP address in your router. If Wi-Fi is down, the access point `DC-Dimmer-Setup` starts.

## License

Free for private use, commercial use only with permission. Same terms as the other xtreme house repositories.
