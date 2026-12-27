#!/usr/bin/env bash
# Builds the diagnostic firmware in a container with a fixed ESP-IDF version, without network access. Needs Docker, nothing else.
# Result: build/venta-diagnostic.bin (program only). It never contacts a device.
set -euo pipefail
cd "$(dirname "$0")/.."
IMAGE="${IDF_IMAGE:-espressif/idf@sha256:05cbfc42ed2e987b8026722c15bf1d8523d3e4fd1b4ac04d2e4056f5e0918b99}" # v5.5.2
mkdir -p build/diagnostic
docker run --rm --network none -v "$PWD:/src:ro" -v "$PWD/build/diagnostic:/out" "$IMAGE" sh -c '
  sh /src/diagnostic-firmware/build.sh /src /out >/tmp/build.log 2>&1 || { grep -m 20 -iE "error|failed|undefined" /tmp/build.log || tail -n 20 /tmp/build.log; exit 1; }
  chown "$(stat -c %u:%g /out)" /out/*'
cp build/diagnostic/venta-diagnostic.bin build/
echo "build/venta-diagnostic.bin is ready"
