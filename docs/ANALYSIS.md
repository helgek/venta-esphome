# Your model is not supported yet?

[Deutsch](ANALYSIS.de.md)

With a backup of your device we can find out what is missing for your model. You need a free GitHub account.

1. **Backup:** the diagnostic firmware from the [installation page](https://helgek.github.io/venta-esphome/setup.html) creates it. It controls nothing on your device.
2. **Private repository:** [create it with one click](https://github.com/new?template_owner=helgek&template_name=venta-esphome-analysis&name=my-venta&visibility=private) and upload the backup there, best the file **without Wi-Fi data**.
3. **Analysis:** starts by itself on GitHub, with Ghidra. After about three minutes the result appears in the Issues of your repository.
4. **Support:** depending on the result the existing firmware is extended, or your model gets a separate one. See [how a new device is added](NEW_DEVICE.md).

## Ask for help privately

The result contains two links: one to invite `helgek` into your private repository, one to report the device with the facts filled in. After that we talk in the Issues of your repository, which only you and the people you invited can read. Nobody needs an e-mail address or a phone number.

## Analyse it yourself

The result also contains a link that hands the open questions to Claude. This needs a paid Claude plan with Claude Code. Any other tool works as well: the program is in your repository as C text.

## Good to know

- Support for a model is not promised.
- The program belongs to Venta. Never publish the backup or the translated program.
- **Backup with Wi-Fi data:** anyone you invite can read your Wi-Fi password, and uploaded files stay in the history.
- Keep the backup with Wi-Fi data at home too. It is for restoring your own device.
