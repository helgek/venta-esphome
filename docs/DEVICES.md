# Devices

| Device | Status |
|---|---|
| **Venta AH510**, Original Connect | supported; [tested](TEST_STATUS.md) on a single device with the Venta Original Firmware 1.0.0.6. Other units of the same model may be built differently |

## Any other Venta device, probably with an ESP32

Begin with the [Venta Diagnostic Firmware](DIAGNOSTIC_FIRMWARE.md). It touches no pins, creates the technical report and the backups, and then returns to the Venta Original Firmware. It also works with additional functions such as an air purifier, and is the basis for the [analysis](ANALYSIS.md). Version 1.0.0 ran on one AH510; it has not been tried on any other model.

## If the Venta ESPHome Firmware runs on another device

The firmware compares the Venta Original Firmware on the device with the known version. If it does not match, fan and display stay locked and no pin is touched. You can then download a copy, create a technical report and return.

24 hours and permanent operation exist only with the recognised version 1.0.0.6. Every other device runs for at most 30 minutes per transfer.

If you understand the risk, you can unlock the controls. The protection of the fan has **not been verified** for your device then. Check the two lines in [Risks and way back](SAFETY.md#what-protects-you) first.

Devices with additional functions, such as an air purifier, cannot be operated: the firmware does not know these parts and cannot control them safely. **Leave the controls locked.**

## What can go wrong on another device

Derived from the source and from the Venta Original Firmware 1.0.0.6. **Not tried on any device.** Other units of the AH510 can be affected too. The update function of other models can behave differently.

| Case | Expected result |
|---|---|
| Other ESP32 variant (S3, C3) | The examined version 1.0.0.6 should reject the file, then nothing changes. Unknown for other versions |
| ESP8266 | Theoretical worst case: the file is accepted and overwrites the Venta Original Firmware at the restart. Unknown whether any Venta device uses this chip |
| Chip of another maker | The update page with the two fields is probably missing: stop there |
| No second firmware partition, or smaller than about 1.3 MB | The file is normally rejected, nothing changes |
| Other addresses, enough space | The firmware starts, the way back is normally available, the controls stay locked |
| Memory larger than 4 MB with the Venta Original Firmware beyond 4 MB | The firmware starts, but there is no way back and no complete backup |
| Crash before the way back is secured | The device restarts again and again; only opening it and flashing by cable help |

## Help to support your device

1. **Report it** with the [form](https://github.com/helgek/venta-esphome/issues/new/choose): model on the label, version, keys and symbols, number of fan speeds. English or German.
2. **Contribute information.** Photos of the display help. Photos of the circuit board only if the device is open anyway; unplug it first.
3. **Have the backup analysed** in your own private repository, automatically on GitHub: [Your model is not supported yet?](ANALYSIS.md)
4. **Test together.** Only when fan, protective signals and way back are understood for your model does a short trial follow. You decide whether you take part.

Please never upload firmware or backups to a public place, and cover serial number, MAC address and Wi-Fi names.

## What has to be known before a device is added

- Memory layout, with both firmware partitions and the way back
- Checksum and version of the Venta Original Firmware
- Pins of the fan board: request lines, feedback, water, housing
- Display: address, segments, keys, light
- Sensor type and address
- Behaviour when the upper part is removed, observed on the device in a supervised short run

The technical report answers the first two points and shows whether display and sensor answer. The analysis answers most of the others. How a model is then added: [NEW_DEVICE.md](NEW_DEVICE.md).
