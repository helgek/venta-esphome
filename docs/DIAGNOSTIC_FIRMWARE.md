# Venta Diagnostic Firmware

For devices that the Venta ESPHome Firmware does not support yet. It only creates the technical report and backups, then returns to the Venta Original Firmware.

**Status:** version 1.0.0 ran on one AH510 through its hotspot on 27 December 2026. It had been loaded from an https address by the update function of the device. Version 1.0.1, which joins the saved home network, is built with ESP-IDF 5.5.2. The owner confirmed on the same day that it works on the AH510.

## What it does

1. First step after the start: find the program that ran before (older entry of the start selection, then the factory slot, then any other complete program), verify it completely and select it for the next start. This is the only flash write. From then on every restart, crash or power cut leads back.
2. Read the Wi-Fi saved by the Venta Original Firmware (raw flash reads, nothing is changed or shown) and join it. The MAC address stays the same, so the router normally hands out the same IP address; the name in the router is `venta-diagnostic`.
   Without readable data, without a connection within 45 seconds, or after 60 seconds without the network it opens the hotspot "Venta Diagnostic" instead (password `venta-esphome`, one guest at a time, `http://4.3.2.1`) and stays with it.
3. Offer three downloads: backup without Wi-Fi data, backup with Wi-Fi data, technical report only. The page has 11 languages.
4. Restart after "Start now", or after 30 minutes. A running download is finished first.

If there is no complete original program, nothing is selected, the firmware stays, and the page and the report say so. The firmware touches no pins and never changes the saved settings. Of these it uses only the name and password of the Wi-Fi.

## Backups

`venta-backup-without-wifi.zip` and `venta-backup-with-wifi.zip` both contain `firmware.bin` (from address 0, size of the flash), `manifest.json` (`venta-diagnostic-v1`), `report.md` and `checksums.sha256`.

Without Wi-Fi data means an allowlist, read from the partition table of the device: boot loader, partition table, start selection and complete programs up to the end of each program. Everything else is `0xFF`: settings, file systems, unknown or unassigned areas, data behind a program, and the slot of this firmware. With flash encryption these parts are stored decrypted (`"decrypted": true`).

A program can itself contain fixed secrets. The backup must therefore stay private.

## Limits

- It runs only on the ESP32. Other chips need their own build.
- Flash up to 16 MB is read; the image itself is built for 4 MB. Larger flash and flash encryption have only been simulated or reviewed, not tried.
- If it crashes before step 1 is finished, the device keeps restarting.
- In the home network every device can open the page for up to 30 minutes and load the report and the backup without Wi-Fi data. The backup with Wi-Fi data needs the Wi-Fi password there. The connection is not encrypted (http).
- The hotspot password is public. One guest at a time reduces the risk that someone nearby loads the backup with Wi-Fi data; it does not remove it.

## Build and test

```
diagnostic-firmware/tests/run.sh [own memory copy]     # needs root for its own network name space
tools/build_diagnostic.sh
```

It uses `esphome/venta_backup_export.h`, `esphome/web/b136/portal.json` and `captive_dns*_b135.h`, `wifi_import_b136.h` from `esphome/components/venta_panel/`; the tests also use `esphome/tests/device_sim/`.
