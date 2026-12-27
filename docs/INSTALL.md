# Installation

The easiest way is the [installation page](https://helgek.github.io/venta-esphome/setup.html). It checks the requirements, shows the two values to copy and links to your device. This page explains what happens and how to do it without the installation page.

Which firmware probably fits depends on the model and the installed version:

| Device | Firmware |
|---|---|
| AH510 with version 1.0.0.6 | probably the **Venta ESPHome Firmware**, described here |
| other model or version, probably with an ESP32 | **[Venta Diagnostic Firmware](DIAGNOSTIC_FIRMWARE.md)**: only creates the technical report and backups, then returns. How it goes on: [Your model is not supported yet?](ANALYSIS.md) |
| other chip, or no update page | none |

**Nothing here proves which chip is inside.** The MAC address shows only its manufacturer (Espressif), and only one AH510 has been examined. Another device, even with the same model name and version, may contain a different chip. Read [what can go wrong](DEVICES.md#what-can-go-wrong-on-another-device) first.

## Before you start

- Read [Risks and way back](SAFETY.md).
- Your device is a Venta AH510. For another device first read [what can go wrong](DEVICES.md#what-can-go-wrong-on-another-device).
- The device is connected to your Wi-Fi, assembled, filled with water, **switched off** and shows no warning.
- The device can reach the internet. It loads the file itself.

## Transfer

1. Look up the IP address of the device in your router ("Venta" or "LWx5-device") and open `http://<address>/main.html`.
2. Choose **Update** in the menu. "Current Firmware" shows the installed version. The installation was tested with 1.0.0.6.
3. Enter the internet address and the md5 value from [`release.json`](https://helgek.github.io/venta-esphome/release.json), section `firmware`, or `diagnostic` for the diagnostic firmware.
4. Press **Download & Install** exactly once and wait about one minute. Do not unplug the device.

The Venta Original Firmware loads the file, verifies the checksum and writes it to the second firmware partition. It does not replace itself.

The same from a command line:

```sh
curl -X POST "http://<address>/api/upd" -H "Content-Type: application/json" \
  -d '{"url":"<url from release.json>","md5":"<md5 from release.json>"}'
```

The answer can time out although the transfer works. Check the device before you try again.

## First start

1. Open the page of the device. The firmware joins the Wi-Fi that is saved in the Venta Original Firmware, without asking. The device then usually has the same IP address as before.
2. If that does not work, the hotspot "Venta AH510 Setup" opens after about a minute, password `venta-esphome`. Connect to it, open `http://4.3.2.1` and choose your Wi-Fi there.
3. Sign in under Settings with the password `venta-esphome` and **set your own password right away**. Until then only this publicly known password protects the page in your home network.
4. Download the **technical report** and a **complete backup** while the controls are still locked. Keep the backup private: with settings it contains your Wi-Fi password. Continue only if the report contains the two lines from [Risks and way back](SAFETY.md#what-protects-you).
5. Confirm the model on the label. Until then fan and display stay locked.

## How long does it stay?

Settings > Running time of this firmware:

| Choice | What happens |
|---|---|
| **30 minutes** (default) | The device returns to the Venta Original Firmware by itself, also after a crash or a power failure. |
| **24 hours** | The same, but after 24 hours. |
| **Permanent** | Stays after a power failure too. Starts to apply after 60 seconds without faults with the fan standing. After three crashes in short succession the Venta Original Firmware starts. |

24 hours and Permanent exist only if version 1.0.0.6 of the Venta Original Firmware was recognised. On every other device each transfer runs for at most 30 minutes.

Start with 30 minutes, then 24 hours. Choose Permanent only after both ran without faults and you have a complete backup.

## Way back

- Web interface: Settings > Return to the Venta Original Firmware
- On the device: hold **Power for 10 seconds**. The display blinks from about 5 seconds on.
- In Home Assistant: press the button **Return to Venta Original Firmware (press twice)** twice, see [Home Assistant](HOME_ASSISTANT.md#return-to-the-venta-original-firmware).

Wi-Fi and settings of the Venta Original Firmware are still there afterwards.

## New versions

Return to the Venta Original Firmware and transfer the new version in the same way. Your settings are kept in an area of their own. There is deliberately no update function in the firmware: ESPHome always writes an update into the partition that is not running, and that is where the Venta Original Firmware is stored.
