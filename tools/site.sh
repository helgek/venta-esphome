#!/usr/bin/env bash
# Builds the project page, the installation page and the demo into build/site.
# The demo needs: pip install esp-idf-nvs-partition-gen==0.4.0 pyyaml==6.0.3
set -euo pipefail
cd "$(dirname "$0")/../site"
python3 -W ignore build.py; python3 -W ignore setup.py
python3 - <<'PY'
import hashlib,json,sys
from pathlib import Path
r=json.loads(Path('release.json').read_text())
if r is None:print('No release yet: the pages say that there is no file to install');sys.exit()
assert r and set(r)<={'firmware','diagnostic'}
for kind,x in r.items(): # the offered files have to exist and to match
    f=Path('firmware')/x['url'].rsplit('/',1)[1];b=f.read_bytes()
    assert x['url']==f'https://helgek.github.io/venta-esphome/firmware/{f.name}' and x['version'] in f.name
    assert f.name.startswith({'firmware':'venta-ah510-','diagnostic':'venta-diagnostic-'}[kind])
    assert hashlib.md5(b).hexdigest()==x['md5'] and len(b)==x['bytes']
    assert b[16:32]==hashlib.md5(b[32:]).digest() and b[32]==0xe9
    print('Release',kind,x['version'],'verified')
PY
out=../build/site;rm -rf "$out";mkdir -p "$out/firmware"
cp index.html setup.html release.json "$out/";cp -r img "$out/"
find firmware -name '*.update' -exec cp {} "$out/firmware/" \;
../demo/build.sh
cp -r ../build/demo "$out/demo"
touch "$out/.nojekyll"
