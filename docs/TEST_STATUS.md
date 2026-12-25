# Test status

As of 25 December 2026, development version B138. One device: Venta AH510, hardware 1, Venta Original Firmware 1.0.0.6.

**Longest completed run on the device: 30 minutes.** A run of 24 hours has been started. Permanent operation has not been tested on the device yet.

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
| Permanent operation, crash protection, restart | | ✓ |
| Unknown device or version: locks and report | | ✓ |
| Comparing an uploaded backup with the device | | ✓ |

Reported by the owner as working, without a separate record for each function: switch-off timer, key lock, quiet Automatic, correction of the readings.

Open: continuing after the water really ran out and was refilled, the transfer from an `https` address, restoring a backup by cable, any other device.
