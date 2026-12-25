# Home Assistant

## Connect

Home Assistant finds the device in the home network and shows it under **Settings > Devices & services** as a new ESPHome device. Confirm it there. ESPHome itself or the Device Builder is not needed. Both agree on a key for the encrypted connection by themselves. If Home Assistant is set up again, reset the key in the web interface: Settings > Settings on the device > Connection to Home Assistant.

If the ESPHome Device Builder offers to adopt the device: do not install from there. See [New versions](INSTALL.md#new-versions).

## Entities

| Kind | Entities |
|---|---|
| Selection | Mode, Display in sleep mode, Log level |
| Number | Target humidity, Fan speed, Highest fan speed in Automatic, Display brightness when dimmed, Refill check interval, Switch-off timer, Humidity correction, Temperature correction |
| Switch | Display black while running, Display black when switched off, Continue after refilling, Continue after power failure, Lock keys on the device |
| Button | Switch off, Restart cleaning reminder, Restart (permanent operation only) |
| Sensor | Humidity, Temperature, Actual fan speed, Calculated fan speed, Operating time, Time until cleaning, Time until switch-off, Wi-Fi signal, Uptime |
| Binary sensor | Refill water, Cleaning due, Display on, Sensor data available, Fan ready |
| Text | Error, Water status, Fan status, Model, Running time, IP address, Reason of the last restart, Network status and others for diagnosis |

## Example: display black when the bedroom light goes out

Replace the entity names with yours.

```yaml
alias: Humidifier dark at night
triggers:
  - trigger: state
    entity_id: light.bedroom
    to: "off"
actions:
  - action: switch.turn_on
    target:
      entity_id: switch.venta_ah510_display_black_while_running
```

## ha-venta

The firmware answers the local interface that [ha-venta](https://github.com/Michsior14/ha-venta) by Michsior14 uses (`/api/telemetry`, protocol 3.0). Existing entities and automations keep working if the device keeps its address; assign it in the router or set a fixed address in the web interface. Differences: Automatic and sleep mode exclude each other, and the shown version is that of ESPHome.

## View the log

In the options of the ESPHome integration, switch on "Subscribe to logs from the device". The detail is set with the entity "Log level".
