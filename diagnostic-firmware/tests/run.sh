#!/bin/sh
# Usage: run.sh [memory copy]. Builds the simulator and tests it in its own network name space.
set -e
here=$(cd "$(dirname "$0")" && pwd); out=$(mktemp -d); s="$here/../../esphome"
python3 "$here/../web/build.py" "$out/page.html"
g++ -w -std=c++20 -g -O1 -fsanitize=address,undefined -pthread -I "$s/tests/device_sim" "$here/sim.cpp" -lcrypto -o "$out/sim"
unshare -n sh -c 'ip link set lo up; ip addr add 4.3.2.1/32 dev lo; ip addr add 192.168.77.10/32 dev lo; exec python3 "$@"' sh "$here/test_diagnostic.py" "$out/sim" "$out/page.html" "$@"
