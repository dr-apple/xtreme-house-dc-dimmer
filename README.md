# xtreme house 12-V-Dimmer

**English** · [Deutsch](README.de.md)

Custom firmware for a 16-channel 12-V dimmer on a Wemos D1 mini (ESP8266) with a PCA9685 PWM driver.
Fading runs in the firmware, Home Assistant finds the 16 lights through MQTT discovery.

## Wiring

| D1 mini | PCA9685 |
|---|---|
| D1 (GPIO5) | SCL |
| D2 (GPIO4) | SDA |
| 3V3, GND | VCC, GND |

The PCA9685 uses address `0x40`, PWM frequency 1 kHz, gamma 2.8 (the same values as the former ESPHome dimmer).

## Setup

1. Copy `src/secrets.h.example` to `src/secrets.h` and enter your Wi-Fi and MQTT values. The file stays local.
2. Build and flash with PlatformIO: `pio run -e d1_mini -t upload`.
3. The 16 lights appear in Home Assistant under the device *12V-Dimmer* (MQTT discovery).

## Fading

- Default transition: 1.5 s. Home Assistant can send its own `transition` in seconds.
- Brightness goes from 0 to 255 in steps of 20 ms.
- At start all channels are off.

## License

Free for private use, commercial use only with permission. Same terms as the other xtreme house repositories.
