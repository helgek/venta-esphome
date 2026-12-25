#!/usr/bin/env bash
# Builds the project page and the installation page into build/site.
set -euo pipefail
cd "$(dirname "$0")/../site"
python3 -W ignore build.py; python3 -W ignore setup.py
python3 - <<'PY'
import hashlib,json,sys
from pathlib import Path
r=json.loads(Path('release.json').read_text())
if r is None:print('No release yet: the pages say that there is no file to install');sys.exit()
f=Path('firmware')/r['url'].rsplit('/',1)[1];b=f.read_bytes() # the offered file has to exist and to match
assert r['url']==f'https://helgek.github.io/venta-esphome/firmware/{f.name}' and r['version'] in f.name
assert hashlib.md5(b).hexdigest()==r['md5'] and len(b)==r['bytes']
assert b[16:32]==hashlib.md5(b[32:]).digest() and b[32]==0xe9
print('Release',r['version'],'verified')
PY
out=../build/site;rm -rf "$out";mkdir -p "$out/firmware"
cp index.html setup.html release.json "$out/";cp -r img "$out/"
find firmware -name '*.update' -exec cp {} "$out/firmware/" \;
touch "$out/.nojekyll"
