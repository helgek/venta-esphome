#!/bin/sh
# Builds the firmware without network access. Usage: build.sh <repository> <output folder>
set -e
work=$(mktemp -d); mkdir -p "$work/esphome/web/b136" "$work/esphome/components/venta_panel"
cp -r "$1/diagnostic-firmware" "$work/"; cp "$1/esphome/venta_backup_export.h" "$work/esphome/"
cp "$1/esphome/web/b136/portal.json" "$work/esphome/web/b136/"
cp "$1"/esphome/components/venta_panel/captive_dns*_b135.h "$1/esphome/components/venta_panel/wifi_import_b136.h" "$work/esphome/components/venta_panel/"
cd "$work/diagnostic-firmware"; idf.py build
cp build/venta-diagnostic.bin build/venta-diagnostic.elf sdkconfig "$2/"
