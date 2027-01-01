# Updates from your own ESPHome

> **Done twice so far**, on one AH510 on 31 December 2026. Going back to the previous version with the Power key worked too; the automatic way back after crashes is only simulated. Current state: [Test status](TEST_STATUS.md).

From version 1.1.0 on, the Venta ESPHome Firmware accepts updates over Wi-Fi from your own ESPHome. Versions 1.0.x have no update function: [transfer 1.1.0 or newer](INSTALL.md#new-versions) through the Venta Original Firmware first.

**The first update replaces the Venta Original Firmware on the device.** ESPHome always writes into the firmware partition that is not running, and that is where the Venta Original Firmware is stored. You can bring it back [with your complete backup](#back-to-the-venta-original-firmware), normally without a cable. If you do not need updates from ESPHome, stay with the transfer through the Venta Original Firmware.

## Prepare

1. On the page of the device, turn on permanent operation and download the complete backup. Keep it: without it, nothing brings the Venta Original Firmware back.
2. Let the page check the backup and allow overwriting. "Updates with ESPHome" then shows "Yes" twice.
3. Press **Create ESPHome configuration** there. The [installation page](https://helgek.github.io/venta-esphome/setup.html) opens at step 7, with the address and the name of the device filled in. They stay in your browser.
4. Download the configuration. In ESPHome (2026.12 or newer) choose **Add new device > Import from file**.
5. Switch the device off, then choose **Install > On the network**. Do not unplug it in the meantime.

Keep the file. It contains a random update password, created in your browser. The first update does not need it yet; from then on the device accepts only updates with this password.

Later updates: choose **Install** again. ESPHome fetches the current state of this repository.

## Without the installation page

The template is [`site/esphome.yaml`](../site/esphome.yaml). Replace `@NAME@` with the name of the device (`venta-ah510-` and the last six characters of the MAC address in lower case), `@IP@` with its address and `@PASSWORD@` with a long random password. You can change the display name and use `!secret` for the password. Do not change the partitions, `safe_mode` or the `ota` platform: `venta_guard` stops the build.

## When the device refuses

The log of the device then shows "Update refused" and the reason. ESPHome only reports a general error. Before the first update these have to be true:

- the model is confirmed,
- permanent operation is on,
- overwriting is allowed,
- the new firmware fits: at most 1,949,696 bytes, because the end of the partition holds your settings.

The fan stops before anything is written.

## If a new version does not work

- A new version has to run without a fault for a minute. Until then the previous one stays selected for the next start, so unplugging is enough.
- After three crashes the previous version starts.
- Hold **Power for 10 seconds** to start the previous version.

After the first update, the "previous version" is the Venta ESPHome Firmware that you installed before. If neither version starts any more, only flashing by cable helps.

## Back to the Venta Original Firmware

After the first update the device no longer holds the Venta Original Firmware. Your complete backup brings it back. Normally you do not need a cable:

1. Switch the device off and open **Settings > Original Venta firmware** in the web interface.
2. If the page asks you to prepare the device, do this first. It restarts once.
3. Choose the complete backup (`.zip` or the `.bin` in it). The device writes the Venta Original Firmware back to its place, checks it and restarts with it.

Keep the page open and do not unplug the device meanwhile. Until the check has passed, the Venta ESPHome Firmware stays selected: after an interruption it starts again, and you can repeat the step. Only the Venta Original Firmware 1.0.0.6 is accepted. Its own settings stay on the device and are not taken from the backup.

**This way is only simulated so far, not tested on a device.** Flashing by cable is the fallback if no firmware starts any more. The owner of this project has tested that on an AH510.

Do not send the Venta Original Firmware to the device as an ESPHome update. Remains of the previous version would stay behind it, and the Venta ESPHome Firmware would later treat the device as an unknown model.
