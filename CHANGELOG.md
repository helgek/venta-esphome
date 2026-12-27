# Changelog

## [1.0.1]

First public version, development version B138. This build has only been simulated so far; earlier builds ran on one AH510. Supported device: Venta AH510 with the Venta Original Firmware 1.0.0.6.

- Web interface in 11 languages, with history and log
- Home Assistant through ESPHome, ha-venta keeps working
- Display completely black, dimmed or bright for each state
- Continues after refilling water (optional)
- Switch-off timer, quiet Automatic, key lock, correction of the readings, fixed IP address
- Joins the Wi-Fi saved in the Venta Original Firmware by itself; a hotspot opens only if this does not work
- Running time of 30 minutes, 24 hours or permanent, with return to the Venta Original Firmware, also by a button in Home Assistant
- Backup, technical report, locked controls on unknown devices
- Separate diagnostic firmware for devices that are not supported yet: technical report and backups with or without Wi-Fi data
- Backups of devices that are not supported yet are analysed automatically in a private repository of the owner, with Ghidra

What has been tested on a device is listed in the [test status](https://github.com/helgek/venta-esphome/blob/main/docs/TEST_STATUS.md).
