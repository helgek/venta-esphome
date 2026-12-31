"""Puts the demo page together: the web interface of the firmware, unchanged, and the page around it.
Usage: page.py <folder that already holds device.js and device.wasm>"""
import json,re,sys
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
for n in('demo.js','frame.js'):(OUT/n).write_text((D/n).read_text())
print('demo page',len(used|quoted&set(words['de'])),'texts,',len(words)+1,'languages')
