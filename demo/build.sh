#!/usr/bin/env bash
# Builds the demo into build/demo: the firmware for the browser and the page around it.
# Uses emcc from the PATH, otherwise a fixed version of Emscripten in build/emsdk.
set -euo pipefail
cd "$(dirname "$0")/.."
version=7.0.5
if ! command -v em++ >/dev/null; then
  [ -d build/emsdk ] || git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$version" https://github.com/emscripten-core/emsdk build/emsdk
  build/emsdk/emsdk install "$version" >/dev/null; build/emsdk/emsdk activate "$version" >/dev/null
  # shellcheck disable=SC1091
  EMSDK_QUIET=1 source build/emsdk/emsdk_env.sh
fi
mkdir -p build/demo-tmp build/demo
python3 demo/make_nvs.py build/demo-tmp/demo_nvs.h
python3 demo/make_entities.py build/demo-tmp/entities.h
# The page of ESPHome itself, from the same version that builds the firmware.
esphome="$(sed -n 's|.*ghcr.io/esphome/esphome:\([0-9.]*\)@.*|\1|p' tools/build.sh)"
[ -f build/esphome-"$esphome"-py3-none-any.whl ] || python3 -m pip download --quiet --no-deps --dest build "esphome==$esphome"
# The newest version in the changelog is the one that the simulated device reports.
release="$(sed -n 's/^## \[\([0-9.]*\)\].*/\1/p' CHANGELOG.md | head -n 1)"
em++ -std=c++17 -O2 -fwasm-exceptions -DVENTA_DEMO -DDEMO_VERSION="\"$release\"" -Wno-format-security \
  -I demo/stubs -I build/demo-tmp -I esphome/tests/device_sim -I esphome/components/venta_panel -I esphome demo/device.cpp -o build/demo/device.js \
  -sMODULARIZE -sEXPORT_NAME=ventaDevice -sENVIRONMENT=web,node -sINITIAL_MEMORY=48MB -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=1MB \
  -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8
python3 demo/page.py build/demo build/esphome-"$esphome"-py3-none-any.whl
