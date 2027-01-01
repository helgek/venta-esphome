# Changelog

## Unreleased

- The web interface brings the Venta Original Firmware back from a complete backup after updates have replaced it, without a cable (only simulated so far)

## [1.1.0]

What ran on the device is listed in the [test status](https://github.com/helgek/venta-esphome/blob/main/docs/TEST_STATUS.md).

- Updates over Wi-Fi from your own ESPHome, after permanent operation is on and overwriting is allowed. The first update replaces the Venta Original Firmware on the device.
- Operation without the Venta Original Firmware: full controls, way back to the previous version after three crashes or by holding Power for 10 seconds (the way back after crashes is only simulated so far)
- The installation page creates a filled-in ESPHome configuration
- The device no longer checks by itself whether an address offered by the router is in use. The check could mistake an old entry of the device for another one, which is the likely reason for changing addresses (not confirmed yet). A fixed address is still checked.
- Fewer values in the Advanced view: fan, display, water and cleaning show only what can be used
- Demo on the project page: the real program with a simulated device in the browser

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
