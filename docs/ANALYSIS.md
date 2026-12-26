# Your model is not supported yet?

[Deutsch](ANALYSIS.de.md)

Every Venta device with Wi-Fi whose Venta Original Firmware can load the Venta ESPHome Firmware can provide a backup and a technical report, also devices with additional functions such as an air purifier. **Leave the controls locked**: the fan protection has not been checked for your model.

For both ways you need a free GitHub account and two files from the web page of your device:

| File | What for |
|---|---|
| **Backup: program only** (`venta-original-app.zip`) | for the analysis. Contains no Wi-Fi data and no settings |
| **Technical report** | chip, memory layout, way back |

Also download **Backup: complete, with your settings** and keep it at home. It is for restoring your own device, can contain your Wi-Fi password and never belongs on GitHub, not even in a private repository.

## Analyse it yourself

The [template](https://github.com/helgek/venta-esphome-analysis) is a prepared workplace: tools, task for Claude and a form for the results. You create your own private copy, upload the two files and start the prepared task. The analysis with Claude needs a paid Claude plan with Claude Code. You can also use the tools without Claude.

**[Open the template and follow the steps](https://github.com/helgek/venta-esphome-analysis#1-create-your-private-copy)**

## Ask for help privately

Create the same private copy, upload the two files and invite `helgek`. Then you talk in the issues of your copy, which only the two of you can read. Nobody needs an e-mail address or a phone number.

**[Open the template and follow the steps](https://github.com/helgek/venta-esphome-analysis#ask-for-help-privately)**

## What happens then?

The results show whether the display, the sensor and the fan are connected as in the AH510. Only when fan, protection signals and way back are understood does a short supervised trial follow, and you decide whether to take part. Support for a model is not promised.

The Venta Original Firmware belongs to Venta. Never publish it, neither as a file nor as disassembly.
