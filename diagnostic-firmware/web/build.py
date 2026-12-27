#!/usr/bin/env python3
"""Puts the page of the diagnostic firmware together: page.html, words.json and the sign-in texts."""
import json,pathlib,sys
here=pathlib.Path(__file__).resolve().parent
words=json.loads((here/'words.json').read_text())
portal=json.loads((here/'../../esphome/web/b136/portal.json').read_text())
keys=set(words['en'])
for lang,w in words.items():
    assert set(w)==keys and '{n}' in w['left'],lang
    w['open']=portal[lang]
page=(here/'page.html').read_text().replace('/*WORDS*/',json.dumps(words,ensure_ascii=False,separators=(',',':')).replace('<','\\u003c'))
pathlib.Path(sys.argv[1]).write_text(page)
