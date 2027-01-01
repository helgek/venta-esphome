# Test status

As of 1 January 2027, version 1.1.0. One device: Venta AH510, hardware 1, Venta Original Firmware 1.0.0.6.

**Longest uninterrupted run on the device: about 48 hours** (29 to 31 December 2026), with a test build of version 1.1.0: no restart, no fault. The fan was off almost all the time. An earlier build ran for about 17.5 hours. Version 1.0.1 has run on this AH510 as well, as reported by the owner, including joining the saved Wi-Fi. How long it ran is not recorded; the other points come from earlier builds.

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
| Flashing by cable (e.g. using PCBite + USB to TTL serial adapter), confirmed by the owner | ✓ | |
| [Updates from ESPHome](UPDATES.md) with test builds of 1.1.0 (31 December 2026): refused while overwriting is not allowed; first and second update started by the owner; settings, counters and permanent operation kept; back to the previous version with Power held for 10 seconds | ✓ | |
| Operation without the Venta Original Firmware: 24 hours without a restart or fault (31 December 2026 to 1 January 2027, same source as 1.1.0), fan off the whole time | ✓ | |
| Updates from ESPHome: the other refusals, new version that crashes, power failure while writing | | ✓ |
| Bringing the Venta Original Firmware back from a backup in the web interface: wrong and damaged files, interruption, power failure, later installation | | ✓ |
| Analysis with Ghidra: tested with the AH510 program and with changed copies of it, not with another model | | ✓ |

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

Open: message E2, any other device.
