#!/usr/bin/env bash
# Builds the firmware in a container with a fixed ESPHome version. Needs Docker, nothing else.
# Result: build/venta-ah510.bin (program only). It never contacts a device.
#   tools/build.sh           build
#   tools/build.sh --check   also prove that the build check refuses unsafe configurations
# More options for "docker run": DOCKER_ARGS="..." tools/build.sh
set -euo pipefail
cd "$(dirname "$0")/.."
IMAGE="${ESPHOME_IMAGE:-ghcr.io/esphome/esphome:2026.12.0@sha256:d44877f4c99d11ab34546d2b101e78b76a3e8c583fed2de17ea673edffaaf5ec}"
CHECK=0; [ "${1:-}" = "--check" ] && CHECK=1
mkdir -p build
# shellcheck disable=SC2086
docker run --rm --entrypoint /bin/bash -e CHECK="$CHECK" ${DOCKER_ARGS:-} \
  -v "$PWD/esphome:/source:ro" -v "$PWD/build:/out" "$IMAGE" -c '
  set -euo pipefail
  mkdir /work; cp -r /source/. /work; cd /work
  show() { grep -m 20 -iE "error|invalid|failed|undefined|cannot" "$1" || tail -n 20 "$1"; }
  refused() { # <text of the refusal> <extra yaml>
    { cat venta-ah510.yaml; echo; echo "$2"; } >refuse.yaml
    if esphome config refuse.yaml >refuse.log 2>&1; then echo "Not refused: $1 / $2"; exit 1; fi
    grep -q "$1" refuse.log || { echo "Refused for another reason: $2"; show refuse.log; exit 1; }
    rm refuse.yaml
  }
  [ "$CHECK" = 0 ] || refused "ESPHome is not hardened" ""
  package="$(python3 -c "import esphome,pathlib;print(pathlib.Path(esphome.__file__).resolve().parent)")"
  python3 tools/protect_no_nvs_init.py --package-root "$package"
  python3 tools/keep_api_key.py --package-root "$package"
  if [ "$CHECK" = 1 ]; then
    for extra in "ota: [{platform: esphome}]" "ota: [{platform: web_server}]" "safe_mode: {}"; do
      refused "would overwrite the original Venta firmware" "$extra"
    done
    echo "The build check refuses unsafe configurations"
  fi
  esphome compile venta-ah510.yaml >compile.log 2>&1 || { show compile.log; exit 1; }
  python3 tools/check_build.py .esphome/build/venta-ah510
  cp .esphome/build/venta-ah510/build/venta-ah510.bin /out/venta-ah510.bin
  chown "$(stat -c %u:%g /out)" /out/venta-ah510.bin
'
echo "build/venta-ah510.bin is ready"
