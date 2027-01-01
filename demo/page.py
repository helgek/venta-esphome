"""Puts the demo page together: the web interface of the firmware, unchanged, and the page around it.
Usage: page.py <folder that already holds device.js and device.wasm> <esphome-....whl>"""
import gzip,json,re,sys,zipfile
from pathlib import Path
D=Path(__file__).resolve().parent;W=D.parent/'esphome/web/b136';OUT=Path(sys.argv[1])
NAMES=dict(re.findall(r"(\w\w):'([^']+)'",re.search(r'const LANGS=\{(.*?)\};',(W/'app.js').read_text())[1]))
words=json.loads((D/'words.json').read_text());assert set(words)|{'en'}==set(NAMES)
# Every text on the page exists in every language, and no other.
page=(D/'index.html').read_text();js=(D/'demo.js').read_text()
used=set(re.findall(r'data-(?:t|al)="([^"]+)"',page))
quoted=set(re.findall(r"'((?:[^'\\\n]|\\.)*)'",js))
for l,d in words.items():
    assert not used-set(d),(l,used-set(d));assert set(d)<=used|quoted,(l,set(d)-used-quoted)
    assert set(d)==set(words['de']),(l,set(d)^set(words['de']))
    assert all(v.strip() and v.count('$1')==k.count('$1') for k,v in d.items()),l
said={k for k in re.findall(r"(?<![.\w])(?:t|note|fill|dialog)\('([^']+)'",js)}|{k for k in quoted if re.match(r'[A-Z][a-z’]+ .*[a-z]{2}',k) and not re.search(r'[:=\\]\s*$|HTTP|^Cookie|^Set-|^Accept|^Origin|^User-|^Content-',k)}
assert not said-set(words['de']),said-set(words['de'])
swap=lambda s,*p:[s:=s.replace(a,b) for a,b in p if s.count(a)==1 or sys.exit(f'changed: {a[:60]}')][-1]
langs=''.join(f'<option value="{k}">{v}</option>' for k,v in sorted(NAMES.items(),key=lambda x:x[1].lower()))
(OUT/'index.html').write_text(swap(page,('@@CSS@@',(D.parent/'site/page.css').read_text()+(D/'demo.css').read_text()),('@@LANGS@@',langs),('@@WORDS@@',json.dumps(words,ensure_ascii=False,separators=(',',':')).replace('</','<\\/'))))
(OUT/'app.html').write_text(swap((W/'index.html').read_text(),('href="/app.css"','href="app.css"'),('<script src="/app.js">','<script src="frame.js"></script><script src="app.js">')))
# The interface gets the stand-ins of frame.js instead of the network functions of the browser.
app=(W/'app.js').read_text();assert not re.search(r'window\.|\btop\.|WebSocket|EventSource|sendBeacon',app)
(OUT/'app.js').write_text('((location,history,fetch,XMLHttpRequest)=>{'+app+'\n})(demoLocation,demoHistory,demoFetch,DemoRequest);\n')
(OUT/'app.css').write_text((W/'app.css').read_text());(OUT/'portal.js').write_text((W/'portal.js').read_text())
# The page of ESPHome (GPL-3.0/MIT), unchanged, with its icons: a real one fetches them from the internet, the demo does not.
source=zipfile.ZipFile(sys.argv[2]).read('esphome/components/web_server/server_index_v3.h').decode();source=source[source.index('INDEX_GZ[] PROGMEM = {'):]
dash=gzip.decompress(bytes(int(x,16) for x in re.findall('0x([0-9a-f]{2})',source[:source.index('}')]))).decode()
icons=json.loads((D/'icons.json').read_text());named=set(re.findall(r'mdi:([a-z0-9-]*[a-z0-9])(?![-\w$])',dash+(D.parent/'build/demo-tmp/entities.h').read_text()))
assert not named-set(icons['icons']),named-set(icons['icons']);assert dash.count('EventSource')==1 and not re.search('XMLHttpRequest|WebSocket|sendBeacon|localStorage',dash)
(OUT/'dash.html').write_text(swap(dash,('<meta charset=UTF-8>','<meta charset=UTF-8><script>window.IconifyPreload='+json.dumps(icons,separators=(',',':'))+'</script><script src="dash.js"></script>')))
for n in('demo.js','frame.js','dash.js'):(OUT/n).write_text((D/n).read_text())
print('demo page',len(used|quoted&set(words['de'])),'texts,',len(words)+1,'languages')
