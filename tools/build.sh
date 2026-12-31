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
  -v "$PWD:/repo:ro" -v "$PWD/build:/out" "$IMAGE" -c '
  set -euo pipefail
  cp -r /repo/esphome /work; cd /work
  show() { grep -m 20 -iE "error|invalid|failed|undefined|cannot|not possible" "$1" || tail -n 20 "$1"; }
  refused() { # <text of the refusal> <extra yaml>
    { cat venta-ah510.yaml; echo; echo "$2"; } >refuse.yaml
    if esphome config refuse.yaml >refuse.log 2>&1; then echo "Not refused: $1 / $2"; exit 1; fi
    grep -q "$1" refuse.log || { echo "Refused for another reason: $2"; show refuse.log; exit 1; }
    rm refuse.yaml
  }
  if [ "$CHECK" = 1 ]; then
    refused "safe_mode. has to stay disabled" "safe_mode: {disabled: false}"
    refused "layout has to stay" "esp32: {partitions: venta-ah510-partitions.csv}"
    cp venta-ah510.yaml keep.yaml
    changed() { sed "$2" keep.yaml >venta-ah510.yaml; refused "$1" ""; cp keep.yaml venta-ah510.yaml; }
    changed "bootloader have to stay" "s/^  - platform: esphome$/&\n    allow_partition_access: true/"
    changed "exactly one" "s/^  - platform: esphome$/&\n  - platform: web_server/"
    changed "exactly one" "/^ota:/,\$d"
    # A changed ESPHome is only accepted while the protected places are unchanged.
    package="$(python3 -c "import esphome,pathlib;print(pathlib.Path(esphome.__file__).resolve().parent)")"
    f="$package/components/ota/ota_backend_esp_idf.cpp"; cp "$f" /tmp/keep.cpp; sed -i "s/image_size > this->partition_->size/image_size >= this->partition_->size/" "$f"
    refused "differs from the ones checked" ""; cp /tmp/keep.cpp "$f"
    echo "The build check refuses unsafe configurations"
    # The configuration that the installation page fills in, with this state of the repository as "main".
    python3 tools/check_update_config.py /repo
  fi
  esphome compile venta-ah510.yaml >compile.log 2>&1 || { show compile.log; exit 1; }
  python3 tools/check_build.py .esphome/build/venta-ah510
  # The final settings of ESP-IDF, not only the wish in the configuration.
  h="$(find .esphome/build/venta-ah510 -name sdkconfig.h | head -n 1)"
  if ! grep -q "define CONFIG_LWIP_DHCP_DOES_NOT_CHECK_OFFERED_IP 1" "$h"; then
    echo "The check of the offered address is still on ($h)"; grep -rn "DHCP_DOES" .esphome/build/venta-ah510 --include="sdkconfig*" | head; exit 1
  fi
  cp .esphome/build/venta-ah510/build/venta-ah510.bin /out/venta-ah510.bin
  chown "$(stat -c %u:%g /out)" /out/venta-ah510.bin
'
echo "build/venta-ah510.bin is ready"
