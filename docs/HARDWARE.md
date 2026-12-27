# Hardware of the AH510

Results for one Venta AH510, hardware 1, Venta Original Firmware 1.0.0.6. Found by analysing the behaviour of the device and confirmed in supervised runs, unless marked otherwise. Other models, and other units of the AH510, can differ.

**Never measure on the open device while it is plugged in.** Parts inside carry mains voltage.

## Overview

- ESP32 (classic, revision 1.0), 4 MB flash, DIO, 80 MHz, 2.4 GHz Wi-Fi
- Display with keys, connected by I²C, light by PWM
- Humidity and temperature sensor SHTC3, on the same I²C bus
- Separate fan board. The ESP32 does not drive the motor; it requests "on/off" and "next speed" with short pulses, and the board answers with six lines. The contact for the water ends on the fan board.

## Pins

| Pin | Direction | Function |
|---|---|---|
| GPIO21 / GPIO22 | bus | I²C data / clock, 100 kHz |
| GPIO34 | input | a key was touched |
| GPIO4 / GPIO12 | output | display light while running / in standby, PWM 5 kHz, 10 bit |
| GPIO27 | output | fan on or off, pulse of 50 ms |
| GPIO32 | output | next fan speed, pulse of 50 ms |
| GPIO23 | input, active low | fan is running |
| GPIO19 / GPIO18 / GPIO17 | input, active low | speed 1 / 2 / 3 |
| GPIO13 | input, active low | water is missing (only valid while the fan is running) |
| GPIO35 | input, active low | housing is open |

GPIO12 is also a boot strapping pin. GPIO36 is used by the Venta Original Firmware to detect the board. GPIO25/26 form a second bus without a known device.

## Behaviour of the fan board

- The speeds follow each other in a ring: 1, 2, 3, 1. Going from 3 to 2 therefore passes 1. Feedback arrives about 80 ms after the pulse.
- If the upper part is removed or water is missing, the board drops the speed but stays switched on until it receives the off pulse.
- It stores missing water until it is switched off. While the fan stands still there is **no signal** that water is there again. That is why continuing after refilling needs short trial starts.

## I²C

| Address | Part | Use |
|---|---|---|
| 0x38 | Display and keys | Frame: `33 00`, `31 00`, five times `32 <data>`, `33 00`, each as its own transaction. Key code: read one byte after `2F`. |
| 0x70 | SHTC3 | Wake up, measure, sleep; two words with CRC-8 (polynomial 0x31, start 0xFF) |

The five data bytes of the display carry 38 segments and symbols. The mapping is in [`panel_live_renderer.h`](../esphome/components/venta_panel/panel_live_renderer.h).

## Memory

| Start | Size | Name | Content |
|---|---|---|---|
| 0x001000 | 32 KB | | boot program and partition table (at 0x008000) |
| 0x009000 | 20 KB | nvs | Wi-Fi data of the Venta Original Firmware |
| 0x00E000 | 8 KB | otadata | which firmware starts |
| 0x010000 | 1920 KB | app0 | Venta Original Firmware |
| 0x1F0000 | 1920 KB | app1 | Venta ESPHome Firmware; the last 16 KB (from 0x3CC000) hold its settings |
| 0x3D0000 | 32 KB | eeprom | settings and counters of the Venta Original Firmware |
| 0x3D8000 | 160 KB | spiffs | more data of the Venta Original Firmware |

## Interfaces of the Venta Original Firmware

| Address | Use |
|---|---|
| `POST /api/telemetry` | state, readings, warnings; with `?request=set` control |
| `GET /main.html` | page with the menus Configure and Update |
| `POST /api/upd` | JSON with `url` and `md5`: loads an update file into the partition that is not running |

An update file consists of 32 bytes of checksums and the program, see [`tools/package.py`](../tools/package.py).
