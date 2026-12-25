#!/usr/bin/env bash
# Tests of the firmware logic on a PC. Needs g++ and Python 3 with esp-idf-nvs-partition-gen (pip).
set -euo pipefail
cd "$(dirname "$0")/../esphome"
out="$(mktemp -d)"; trap 'rm -rf "$out"' EXIT
export out
one() {
  n="$(basename "$1" .cpp)"; san=undefined; [ "$n" = test_wifi_import_b136 ] && san=undefined,address
  g++ -std=c++17 -pthread -Wall -Wextra -Werror -pedantic -fsanitize=$san -fno-sanitize-recover=all \
    -I components/venta_panel -I . "$1" -o "$out/$n" && {
    if [ "$n" = test_wifi_import_b136 ]; then python3 tools/test_b136_wifi_import.py "$out/$n"; else "$out/$n"; fi
  } >"$out/$n.log" 2>&1 && echo "ok   $n" || { echo "FAIL $n"; tail -n 20 "$out/$n.log"; exit 1; }
}
export -f one
printf '%s\0' tests/test_*.cpp | xargs -0 -n 1 -P "$(nproc)" bash -c 'one "$1"' _
python3 tests/test_source_rules.py
python3 tools/make_web_b136.py --check
