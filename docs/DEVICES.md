# Devices

| Device | Status |
|---|---|
| **Venta AH510**, Original Connect | supported; [tested](TEST_STATUS.md) with the Venta Original Firmware 1.0.0.6 |

## Same type in another size, or another version

The firmware compares the Venta Original Firmware on the device with the known version. If it does not match, fan and display stay locked and no pin is touched. You can then download a copy, create a technical report and return.

If you understand the risk, you can unlock the controls. The protection of the fan has **not been verified** for your device then. Check the two lines in [Risks and way back](SAFETY.md#what-protects-you) first.

Devices with additional functions, such as an air purifier, are not suitable. The firmware does not know these parts and cannot control them safely.

## Help to support your device

1. **Report it** with the [form](https://github.com/helgek/venta-esphome/issues/new/choose): model on the label, version, keys and symbols, number of fan speeds. English or German.
2. **Contribute information.** Photos of the display help. Photos of the circuit board only if the device is open anyway; unplug it first.
3. **Test together.** Only when fan, protective signals and way back are understood for your model does a short trial follow. You decide whether you take part.

Please never upload firmware or backups, and cover serial number, MAC address and Wi-Fi names.

## What has to be known before a device is added

- Memory layout, with both firmware partitions and the way back
- Checksum and version of the Venta Original Firmware
- Pins of the fan board: request lines, feedback, water, housing
- Display: address, segments, keys, light
- Sensor type and address
- Behaviour when the upper part is removed, observed on the device in a supervised short run

The technical report answers the first two points and shows whether display and sensor answer.
