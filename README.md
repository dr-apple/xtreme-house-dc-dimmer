# xtreme house DC-Dimmer

**English** · [Deutsch](README.de.md)

Custom firmware for a 16-channel DC dimmer on a Wemos D1 mini (ESP8266) with a PCA9685 PWM driver.
Fading runs in the firmware, Home Assistant finds the 16 lights through MQTT discovery, and everything can also be set up in the web interface.

## Features

- 16 channels with names and rooms, sent to Home Assistant through MQTT discovery
- Fading with an adjustable default transition (default 1.5 s)
- Adjustable dim range (min./max. in %) and resolution (100, 255 or 4096 steps)
- Restore the last state after a reboot (optional)
- Web interface in German and English, light and dark theme
- Optional password for the web interface (HTTP Basic, from the xtreme house core)
- Encrypted or plain backup export and import of the configuration
- Firmware updates from GitHub releases, or upload of a `.bin` file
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

## Home Assistant

The device appears under *DC-Dimmer* with one light per channel. The default name and room can be changed in the web interface under *Settings*; channel names and rooms are edited in the *Status* tab.

## Fading

- Default transition: 1.5 s, adjustable in the web interface. Home Assistant can send its own `transition` in seconds.
- All channels are off after a start, unless *After reboot* is set to *Last state*.

## License

Free for private use, commercial use only with permission. Same terms as the other xtreme house repositories.
