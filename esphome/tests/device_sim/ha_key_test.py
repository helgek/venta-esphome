"""Key handed over by Home Assistant: stored, offered again before the API starts, reset by the owner. Files as in browser_test.py."""
import subprocess,socket,time,glob,sys,json,urllib.request,os
from playwright.sync_api import sync_playwright
exe=next(iter(glob.glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None);O='http://192.168.77.10';ok=[];bad=[]
def ck(n,c,x=''):(ok if c else bad).append(n);print('ok  ' if c else 'FAIL',n,x if not c else '',flush=True)
def ctl(c):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode())
    while s.recv(9999):pass
def start():
    p=subprocess.Popen(['./sim','sim_wifi.bin','known','k_keep.bin'],stdout=subprocess.PIPE,stderr=open('sim.err','a'),text=True);p.stdout.readline();k=p.stdout.readline().strip();time.sleep(4);return p,k
state=lambda:json.load(urllib.request.urlopen(O+'/state',timeout=5))
if os.path.exists('k_keep.bin'):os.remove('k_keep.bin')
open('sim.err','w').close();p,k=start();ck('no key at first',k=='key=0' and state()['ha_key']=='Open',k)
ctl('hakey=77');ck('accepted at once',p.stdout.readline().strip()=='stored=1');time.sleep(1);ck('set',state()['ha_key']=='Set')
p.kill();p.wait();p,k=start();ck('offered before the API starts',k=='key=77' and state()['ha_key']=='Set',k)
with sync_playwright() as w:
  b=w.chromium.launch(executable_path=exe,args=['--no-proxy-server']);g=b.new_context(locale='de-DE',viewport={'width':620,'height':900}).new_page();er=[];g.on('pageerror',lambda e:er.append(str(e)));g.goto(O+'/#settings');g.wait_for_timeout(1500)
  g.fill('form[action="/login"] input','venta-esphome');g.click('form[action="/login"] button');g.wait_for_timeout(1500)
  if g.locator('form[action="/setup/model"] button').count():g.click('form[action="/setup/model"] button');g.wait_for_timeout(1500)
  g.click('button[data-fold=keep]');t=g.inner_text('#settings');ck('shown','Verbindung zu Home Assistant' in t and 'Eingerichtet' in t);ck('key never on the page','4d4d4d' not in g.content().lower() and 'TU1N' not in g.content())
  g.click('form[action="/setup/ha-reset"] button');g.wait_for_timeout(2500);ck('reset','Noch nicht eingerichtet' in g.inner_text('#settings') and state()['ha_key']=='Open');ck('no script errors',not er,er);b.close()
try:urllib.request.urlopen(urllib.request.Request(O+'/setup/ha-reset',b'x=1',{'Origin':O,'Content-Type':'application/x-www-form-urlencoded'}));r={'ok':False}
except urllib.error.HTTPError:r={'ok':False}
p.kill();p.wait();p,k=start();ck('stays reset',k=='key=0',k);p.kill()
e=open('sim.err').read();ck('no memory errors','ERROR' not in e and 'runtime error' not in e,e[:900]);print(f'{len(ok)}/{len(ok)+len(bad)}');sys.exit(bool(bad))
