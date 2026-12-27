# Test status

As of 27 December 2026, version 1.0.0 (development version B138). One device: Venta AH510, hardware 1, Venta Original Firmware 1.0.0.6.

**Longest uninterrupted run on the device: about 17.5 hours**, with an earlier build of B138: no restart, no fault, one interruption of the Home Assistant connection of less than 2 seconds. **Version 1.0.0 itself has not run on any device yet**. The diagnostic firmware 1.0.0 has. A run of several days has not been completed.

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
| Messages E1 (housing) and E2 (motor) | | ✓ |
| Choice of the Wi-Fi at the first start | | ✓ |
| Key exchange with Home Assistant, version without personal data | | ✓ |
| Permanent operation switches itself on | ✓ | |
| Crash protection, restart in permanent operation | | ✓ |
| Button in Home Assistant for the return to the Venta Original Firmware | | ✓ |
| Key lock with two variants, check of a fixed address without a false alarm | | ✓ |
| Unknown device or version: locks and report | | ✓ |
| Comparing an uploaded backup with the device | | ✓ |
| Venta Diagnostic Firmware 1.0.0: hotspot and use reported by the owner as working without problems | ✓ | |
| Venta Diagnostic Firmware 1.0.1: connection to the home network | | ✓ |
| Transfer of a file from an `https` address (GitHub) through the update page | ✓ | |
| Analysis with Ghidra: tested with the AH510 program and with changed copies of it, not with another model | | ✓ |

Reported by the owner as working, without a separate record for each function: switch-off timer, key lock (earlier form), quiet Automatic, correction of the readings.

Open: continuing after the water really ran out and was refilled, restoring a backup by cable, any other device.
