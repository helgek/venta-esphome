# Build, test, simulate

## Tests on the PC

Needs g++ and Python 3 on Linux or WSL.

```sh
python3 -m pip install esp-idf-nvs-partition-gen==0.4.0
tools/test.sh     # logic, source rules, web files
tools/site.sh     # project page into build/site
```

## Build the firmware

Needs Docker.

```sh
tools/build.sh           # result: build/venta-ah510.bin
tools/build.sh --check   # also proves that unsafe configurations are refused
```

Do not compile `venta-ah510.yaml` directly with ESPHome or the Device Builder. The build stops, because the [changes to ESPHome](ARCHITECTURE.md#changes-to-esphome) are missing.

## Make an installation file

The update page only accepts files in the format of the Venta Original Firmware. One of its checksums covers a short piece of the Venta Original Firmware 1.0.0.6. It is not published here, so the tool reads it from a backup of your own AH510:

```sh
tools/package.py build/venta-ah510.bin my.update --original my-backup.bin
```

`my-backup.bin` is `original-recovery.bin` from the backup of the web interface. Offer `my.update` with a simple web server in your home network, for example `python3 -m http.server`, and [transfer it](INSTALL.md#transfer).

## Web interface

Edit the files in `esphome/web/b136`, then:

```sh
python3 esphome/tools/make_web_b136.py                # rebuilds web_assets_b136.h
python3 esphome/web/b136/preview.py preview.html      # page with sample data, opens without a device
```

Texts are written in English in the code; `lang/*.json` contains the translations. Except for German and English they were made by machine. Corrections by native speakers are very welcome.

## Simulator

The simulator runs the real firmware logic with the real web page on Linux, with a simulated fan board, display and Wi-Fi. It needs a complete backup of your own AH510 (4 MB), because the firmware checks the Venta Original Firmware at the start. Keep these files outside the repository.

```sh
repo=$PWD; mkdir -p ~/venta-sim; cd ~/venta-sim
g++ -std=c++20 -O1 -pthread -I "$repo/esphome/tests/device_sim" -I "$repo/esphome/components/venta_panel" -I "$repo/esphome" \
  "$repo/esphome/tests/device_sim/main.cpp" -o sim -lcrypto
python3 "$repo/esphome/tests/device_sim/make_flash.py" my-backup.bin .
for a in 4.3.2.1 192.168.77.10 192.168.77.20 192.168.77.30; do sudo ip addr add $a/32 dev lo; done
sudo ./sim sim_wifi.bin known        # then open http://192.168.77.10
```

Instead of `known`, use `unknown`, `layout` or `damaged` to try the behaviour with other devices. The tests in the same folder control the page with Playwright, for example `python3 "$repo/esphome/tests/device_sim/keep_test.py"`.

## Test on a device

Only with a backup, filled and assembled, and only while you are present. Start with 30 minutes. Write down model, version and result in the pull request.
