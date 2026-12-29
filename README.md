# Venta ESPHome Firmware

[Deutsch](README.de.md) · [Project page](https://helgek.github.io/venta-esphome/) (11 languages) · [Installation](docs/INSTALL.md) · [Report your device](https://github.com/helgek/venta-esphome/issues/new/choose)

An alternative firmware for Venta humidifiers with Wi-Fi. It is based on [ESPHome](https://esphome.io), brings its own web interface and connects the device directly to Home Assistant. The device is not opened for the installation, and the Venta Original Firmware stays on it as the way back.

<p>
<img src="site/img/s_en_1.webp" width="260" alt="Web interface with a picture of the display, humidity and temperature">
<img src="site/img/s_en_air.webp" width="260" alt="History of humidity and temperature">
<img src="site/img/s_en_water.webp" width="260" alt="Settings for refilling water">
</p>

*The pictures show the simulation with sample values.*

> [!WARNING]
> **Use at your own risk.** This firmware controls a mains-powered device with a fan and water. It has only been tested with one device, a Venta AH510 with the Venta Original Firmware 1.0.0.6. Warranty claims may be lost. Read [Risks and way back](docs/SAFETY.md) before you install it.

## What it can do

- **Display completely black**, separately for running, sleep mode and switched off
- **Continues by itself after refilling water** (optional, off by default)
- **Web interface on the device**, without an app or cloud: controls, history over 24 hours, messages in plain language, log
- **Home Assistant** finds the device by itself, with an encrypted connection and entities for all functions
- **[ha-venta](https://github.com/Michsior14/ha-venta) keeps working**, so existing automations can be moved step by step
- Switch-off timer, quiet Automatic, key lock, correction of the readings, fixed IP address

What the Venta Original Firmware does better, for example its app and support by Venta, is listed in the [comparison](https://helgek.github.io/venta-esphome/#comparison).

## Which devices?

| Device | Status |
|---|---|
| Venta AH510 (Original Connect) with 1.0.0.6 | supported, tested on one device |
| Same type in another size, or another version of the Venta Original Firmware | not tested, possible at your own risk; the controls stay locked until you unlock them |
| Devices with additional functions, such as an air purifier | not supported yet; the diagnostic firmware creates a backup and a report for the analysis |

What exactly has been tested on the device and what only in the simulation: [Test status](docs/TEST_STATUS.md). You have another device? [Please report it](https://github.com/helgek/venta-esphome/issues/new/choose), you do not need to be able to program. More in [Devices](docs/DEVICES.md) and [Your model is not supported yet?](docs/ANALYSIS.md).

## Installation

The [installation page](https://helgek.github.io/venta-esphome/setup.html) leads through it in five steps in the browser. It uses the update page that is built into the Venta Original Firmware. The new firmware first runs for 30 minutes, then the device returns by itself. Only you decide whether it stays longer.

**Way back:** in the web interface, or hold Power on the device for 10 seconds.

## Documentation

| For everyone | For developers |
|---|---|
| [Installation](docs/INSTALL.md) | [Structure of the firmware](docs/ARCHITECTURE.md) |
| [Risks and way back](docs/SAFETY.md) | [Hardware of the AH510](docs/HARDWARE.md) |
| [Home Assistant](docs/HOME_ASSISTANT.md) | [Build, test, simulate](docs/DEVELOPMENT.md) |
| [Help with problems](docs/TROUBLESHOOTING.md) | [Contribute](CONTRIBUTING.md) |
| [Updates from ESPHome](docs/UPDATES.md) | |
| [Test status](docs/TEST_STATUS.md) | [Publish a version](docs/RELEASING.md) |

## Licence

[GPL-3.0-or-later](LICENSE), like the C++ part of ESPHome that is contained in the finished firmware.

This is an independent hobby project. It is not affiliated with Venta Luftwäscher GmbH. "Venta" is a trademark of this company and is only used here to identify the supported devices. The Venta Original Firmware is not published here; please never upload it either.
