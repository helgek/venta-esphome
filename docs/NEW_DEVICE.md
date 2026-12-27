# How a new device is added

For maintainers and helpers. The owner of the device begins with [the analysis](ANALYSIS.md).

## Extend this firmware or build a separate one?

The analysis makes a proposal in `findings/device.json`. It is a proposal from the program alone; a person decides.

| Result | Meaning | Way |
|---|---|---|
| `supported` | exactly the program of the AH510 | install the finished firmware, then add the model name |
| `existing` | all pins and I²C parts as in the AH510 | extend this firmware by a profile |
| `extend` | same kind of fan board and display, some pins or functions differ | extend this firmware by a profile and the additional functions |
| `separate` | fan or display are controlled in another way | separate firmware that reuses web page, Wi-Fi, backup and way back |
| `open` | not recognised | continue the analysis by hand or with Claude |

If the chip is not an ESP32, this firmware cannot be used.

## Steps

1. **Findings complete.** Fan, its protection signals and the way back have a source and are marked as certain. Until then the controls stay locked for this model.
2. **Profile.** Pins, protection signals, display and memory layout of the new model get their own profile. The AH510 is not changed by this, and an unknown device never falls back to a profile.
3. **Tests.** `tools/test.sh` and the simulator pass for the AH510 and for the new profile, including every protection signal.
4. **Supervised trial** by the owner, at most 30 minutes, beside the device: display, keys, sensor, then the fan, last the protection. The owner decides whether to take part.
5. **24 hours, then permanent.** Only then the model is listed under [Devices](DEVICES.md) and offered on the installation page.

Never copy the program of Venta or parts of it into this repository. Facts in own words are enough.
