# Test status

As of 27 December 2026, version 1.0.1 (development version B138). One device: Venta AH510, hardware 1, Venta Original Firmware 1.0.0.6.

**Longest recorded run up to version 1.0.1: about 17.5 hours**, with an earlier build of B138: no restart, no fault, one interruption of the Home Assistant connection of less than 2 seconds. Version 1.0.1 has run on this AH510 as well, as reported by the owner, including joining the saved Wi-Fi. How long it ran is not recorded; the other points come from earlier builds. A run of several days has not been completed.

The test build 1.1.0-test1 has run for more than 47 hours without a restart or fault (29 to 31 December 2026), switched off all the time, so without the fan.

| Function | On the device | Simulated only |
|---|:-:|:-:|
| Transfer through the update function of the Venta Original Firmware, from the home network | ✓ | |
| Return after 30 minutes and with Power held for 10 seconds | ✓ | |
| Fan: start, stop, all speeds | ✓ | |
| Fan stops when the upper part is removed, continues after it is put back | ✓ | |
| Display, keys, display completely black while running | ✓ | |
| Humidity and temperature | ✓ | |
| Taking over the Wi-Fi of the Venta Original Firmware | ✓ | |
| Settings, operating time and cleaning counter survive return and new transfer | ✓ | |
| Complete backup, log in the web interface, fixed IP address | ✓ | |
| ha-venta: connection, readings, controls | ✓ | |
| Home Assistant discovers the device | ✓ | |
| Permanent operation switches itself on | ✓ | |
| Venta Diagnostic Firmware 1.0.0: hotspot and use reported by the owner as working without problems | ✓ | |
| Message E2 (motor overloaded): not confirmed on the device | | ✓ |
| Venta ESPHome Firmware joins the saved Wi-Fi without asking, confirmed by the owner | ✓ | |
| Venta Diagnostic Firmware joins the saved Wi-Fi, confirmed by the owner | ✓ | |
| Transfer of a file from an `https` address (GitHub) through the update page | ✓ | |
| Analysis with Ghidra: tested with the AH510 program and with changed copies of it, not with another model | | ✓ |
| [Updates from ESPHome](UPDATES.md): an update is refused while overwriting is not allowed (31 December 2026, test build 1.1.0-test1) | ✓ | |
| First update from ESPHome, started by the owner: restart, settings, counters and permanent operation (31 December 2026, test build) | ✓ | |
| Updates from ESPHome (from version 1.1.0, not published yet): the other refusals, new version that crashes, power failure while writing | | ✓ |
| Operation without the Venta Original Firmware: running since 31 December 2026, not yet for a day | ✓ | |

**Checked by the owner on the device**, as stated on 27 December 2026, without a separate record for each point:

- Message E1 (housing)
- Choice of the Wi-Fi in the hotspot
- Key exchange with Home Assistant, version without personal data
- Crash protection, restart in permanent operation
- Button in Home Assistant for the return to the Venta Original Firmware
- Key lock with two variants, check of a fixed address without a false alarm
- Unknown device or version: locks and report
- Comparing an uploaded backup with the device
- Switch-off timer, key lock, quiet Automatic, correction of the readings
- Continuing after the water really ran out and was refilled

Open: a run of several days, message E2, flashing by cable (e.g. using PCBite + USB to TTL serial adapter), any other device.
