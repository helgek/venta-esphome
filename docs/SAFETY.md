# Risks and way back

This firmware is an independent hobby project without any warranty. You decide yourself whether you accept the risk.

## What can go wrong

- **The fan.** The firmware evaluates the same signals of the fan board as the Venta Original Firmware (water, housing, motor) and stops the fan if something is wrong. This is software, not a certified protection. Stopping when water is missing or the upper part is removed has been tested on the device; "housing open" was checked by the owner of the test device, without a separate record. **"Motor overloaded" has only been simulated.**
- **Continuing after refilling.** With this option the fan starts by itself, for a moment at intervals, to find out whether there is water again. It is off by default. **Unplug the device before you clean it, move it or reach into it.**
- **Permanent operation.** If the firmware crashes immediately at power-on, before its crash counter runs, it could restart again and again. Then the device would not return by itself.
- **No firmware starts any more.** Then only flashing by cable helps, e.g. using PCBite + USB to TTL serial adapter: the device has to be opened for it and must be **unplugged from the mains** the whole time. The owner of this project has tested it on an AH510. Success is not guaranteed, and it is only possible with a backup.
- **Warranty and support.** Claims may be lost, and Venta will probably not help with other firmware.

Unplug the device immediately if it smells, smokes, makes unusual noises or the fan does not stop. Never open it while it is plugged in: parts inside carry mains voltage.

## What protects you

- The installation writes only to the second firmware partition. If that still holds an older version from Venta, that one is lost. The Venta Original Firmware in the first one and its settings are not changed.
- The first runs are limited: 30 minutes or 24 hours. The Venta Original Firmware is already selected for the next start during this time, so unplugging is enough.
- Before every return the firmware verifies the image of the Venta Original Firmware.
- Unknown device or version: fan and display stay locked, nothing connected to the chip is touched.
- Updates from ESPHome (from version 1.1.0) are refused until you have turned on permanent operation and allowed overwriting. The first one replaces the Venta Original Firmware on the device, see [Updates](UPDATES.md). The build stops if this protection is missing.

The way back was confirmed on one AH510. On other devices the memory can be divided differently, see [what can go wrong on another device](DEVICES.md#what-can-go-wrong-on-another-device). The technical report shows it after the first start; continue only if it contains both lines:

```
Memory layout: same as AH510
Way back to the Venta Original Firmware: available
```

If it says "not available", do not unplug and [ask for help](https://github.com/helgek/venta-esphome/issues/new/choose) first.

## Your data and your network

- The firmware sends no readings or usage data to the project or to Venta.
- The controls work in your home network without a login. Protected areas (Wi-Fi, backups, firmware, password) need the password. After the installation the device joins the saved Wi-Fi by itself, and until you change it only the published default password `venta-esphome` protects these areas. Change it right away.
- The page uses HTTP without encryption, and the ESPHome page on port 8080 has no password. Use the device only in a network you trust and never make it reachable from the internet.
- The connection to Home Assistant is encrypted. Each device has its own key.
- A backup **with settings** contains your Wi-Fi password in readable form. Keep it at home. For an [analysis](ANALYSIS.md) the backup without Wi-Fi data is enough; if you upload the other one to your private repository, everyone you invite can read the password.
- Every backup contains the program of Venta. Never publish one.
