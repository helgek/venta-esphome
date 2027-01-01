# Structure of the firmware

The firmware is an ESPHome configuration, [`esphome/venta-ah510.yaml`](../esphome/venta-ah510.yaml), with its own C++ headers. ESPHome provides Wi-Fi, the connection to Home Assistant and the log. Everything about the device is in [`esphome/components/venta_panel`](../esphome/components/venta_panel).

Most of the logic does not know the ESP32. Decisions are in classes that can be tested on a PC; a thin file with `esp32` in its name connects them to the chip.

## File names

A suffix such as `_b138` is the development step in which the file was created or last redesigned. It is not a version. The names were kept so that the published code is the tested code.

| Topic | Files |
|---|---|
| Coordination | `integration_runtime_b136.h` (main loop), `integrated_runtime_b107.h` (state of the device), `entity_bridge_b108.h` (common entrance for page, Home Assistant and keys) |
| **Fan** | `motor_b137.h` (control and monitoring), `motor_esp32_b137.h` (the only file that moves the pins), `checked_motor_port.h`, `motor_adapter.h`, `pulse_output.h`, `stage_cycle_plan.h`, `stop_intent_arbiter.h`, `motor_feedback_qualification.h`, `refill_coordinator_b102.h` |
| Automatic | `humidity_model.h`, `original_auto_trace.h`, `fan_model.h` |
| Display and keys | `panel_session_b138.h`, `panel_live_renderer.h`, `panel_protocol.h`, `display_contract.h`, `night_display.h`, `network_display.h`, `touch_model.h`, `panel_buttons_b138.h` |
| Sensor and bus | `shared_bus_b136.h`, `climate_probe_b128.h`, `sensor_pair.h` |
| **Start and way back** | `boot_b136.h`, `unknown_boot_b136.h`, `lasting_b138.h`, `start_guard_b138.h`, `recovery_probe_b130.h`, `recovery_policy_b129.h`, `backup_return_b123.h`, `app0_integrity.h` |
| **Own settings** | `store_b138.h`, `keeper_b138.h`, `store_esp32_b138.h` (the only file that writes settings to the flash) |
| **Way back after updates** | `original_restore_b138.h`, `original_restore_esp32_b139.h` (writes only the program slot that does not run, and only if the Venta Original Firmware has been replaced) |
| Web page | `setup_http_b136.h`, `web_access_b135.h`, `web_assets_b136.h` (generated from `esphome/web/b136`) |
| Wi-Fi | `wifi_control_b135.h`, `wifi_esp32_b136.h`, `wifi_import_b136.h`, `address_b138.h`, `captive_dns_b135.h` |
| Backup and report | `recovery_image_b136.h`, `original_check_b138.h`, `venta_backup_*.h`, `compatibility_report_b136.h` |
| Other | `venta_api_b138.h` (for ha-venta), `venta_counters_b138.h`, `comfort_b138.h`, `log_b138.h`, `api_key_esp32_b138.h` |

## Rules

[`test_source_rules.py`](../esphome/tests/test_source_rules.py) checks them on every change:

1. **Only one file moves the fan.** It runs in its own task on the second core every 20 ms. Without a sign of life from the main loop, without a confirmed model or with implausible signals the fan stops.
2. **Only one file writes to the flash**, and only to the last 16 KB of the second firmware partition. Settings are appended with a checksum, so that a power failure leaves either the old or the new state.
3. **The areas of the Venta Original Firmware are only read.**
4. **The next start** is changed in few, known places. The Venta Original Firmware is verified before it is selected.
5. **Only the guarded update function.** It refuses every update unless permanent operation is on and overwriting is allowed, see [Updates](UPDATES.md). The component `venta_guard` stops the build if the protection is missing or a second way to update is added.

## Changes to ESPHome

An unchanged ESPHome opens the settings area (NVS) of the Venta Original Firmware and could format it. The component [`venta_guard`](../esphome/components/venta_guard/__init__.py) therefore puts changed copies of three ESPHome files into the build. The installed ESPHome stays as it is:

| Script in `esphome/tools` | Effect |
|---|---|
| `protect_esphome.py`, `protect_no_nvs_init.py` | NVS is not opened, Wi-Fi data stay in RAM, the settings area is never formatted |
| `guard_updates.py` | updates are asked for first, keep the own settings and stay unproven until they have run for a minute |
| `keep_api_key.py` | the key for Home Assistant is stored in the own area instead of NVS |

If one of the places to change is missing or different, the build stops. If only other parts of these files differ from the reviewed version, it continues with a warning, so that a newer ESPHome usually works.
