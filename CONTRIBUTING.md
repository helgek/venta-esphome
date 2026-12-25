# Contribute

Thank you for helping. English and German are both welcome.

- **You own a Venta device:** [report it](https://github.com/helgek/venta-esphome/issues/new/choose). [Devices](docs/DEVICES.md) explains what helps.
- **You speak one of the 11 languages:** correct the texts in `esphome/web/b136/lang` and `site/tr`. Most were translated by machine.
- **You program:** start with [Build, test, simulate](docs/DEVELOPMENT.md). Please open an issue before larger changes.

## Never upload

- firmware of the manufacturer, backups, or code decompiled from them
- passwords, serial numbers, MAC addresses, names of Wi-Fi networks

Describe in your own words what you found out. Code must be written independently.

## Pull requests

- `tools/test.sh` and `tools/build.sh --check` pass.
- Say what was tested on a device and what was not. An untested change is fine if it is marked as untested.
- Changes to the fan, to the storage or to the way back need a reason, a test and a run on a device. If `test_source_rules.py` fails, that is a request for a review, not for a new number.
- In texts, always write "Venta Original Firmware" and "Venta ESPHome Firmware".

By contributing you agree that your contribution is published under GPL-3.0-or-later.
