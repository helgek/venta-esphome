"""First start: the saved Wi-Fi is joined without asking; the hotspot with a question comes only if that fails. Same folder and addresses as keep_test.py."""
import os,socket,subprocess,time
from playwright.sync_api import sync_playwright
A='http://4.3.2.1';H='http://192.168.77.10';K='first.bin';bad=[];ok=0;P=None
def ck(n,x,i=''):
    global ok
    if x:ok+=1
    else:bad.append(n);print('FAIL',n,str(i)[:400],flush=True)
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while(x:=s.recv(9999)):b+=x
    return b.decode()
val=lambda k:(' '+ctl()).split(f' {k}=')[1].split()[0]
def till(f,t=15):
    e=time.time()+t
    while time.time()<e:
        if f():return True
        time.sleep(.1)
    return False
def boot(new=False,mode='known',home='goodnet',f='sim_wifi.bin'):
    global P
    if P:P.kill();P.wait();time.sleep(.3)
    if new and os.path.exists(K):os.remove(K)
    P=subprocess.Popen(['./sim',f,mode,K],env={**os.environ,'SIM_HOME':home},stdout=subprocess.DEVNULL,stderr=open('first.err','a'));time.sleep(3)
open('first.err','w').close()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path=next(iter(__import__('glob').glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None),args=['--no-proxy-server']);er=[]
    def page(u=A):
        g=b.new_page(viewport={'width':390,'height':1200},locale='de-DE');g.on('pageerror',lambda e:er.append(str(e)));g.goto(u);g.wait_for_timeout(1500);return g
    js=lambda g:g.evaluate("fetch('/state').then(r=>r.json())")
    settings=lambda g:(g.click('[data-tab=settings]'),g.wait_for_timeout(500))
    model=lambda g:g.click('button:has-text("AH510")')
    ask='Welches WLAN'
    # reachable: joined without asking, own setting afterwards
    boot(True);ck('joins by itself',till(lambda:val('sta')=='1') and val('ap')=='0',ctl());g=page(H);j=js(g)
    ck('no question',not j['wifi_choice'] and ask not in g.inner_text('#notice'),j);ck('nothing stored before the model is confirmed',val('saves')=='0');g.screenshot(path='first.png')
    settings(g);g.fill('[name=password]','venta-esphome');g.click('#settings button.main');g.wait_for_timeout(1500);model(g);ck('saved',till(lambda:int(val('saves'))>0 and js(g)['kept']=='Saved'));time.sleep(4)
    boot(f='sim_none.bin');ck('own setting after restart, also without the original data',till(lambda:val('sta')=='1'))
    # not reachable: hotspot and question, nothing is kept
    boot(True,home='elsewhere');ck('hotspot if not reachable',till(lambda:val('ap')=='1') and val('sta')=='0',ctl());g=page();j=js(g)
    ck('asks',j['wifi_choice'] and j['original_network'] and ask in g.inner_text('#notice') and 'nicht erreichbar' in g.inner_text('#notice'),j);g.screenshot(path='first3.png')
    settings(g);model(g);ck('saved without a network',till(lambda:int(val('saves'))>0));time.sleep(4)
    boot();ck('tried again at the next start',till(lambda:val('sta')=='1') and not js(page(H))['wifi_choice'])
    # hotspot only: also ends the attempts in this run
    boot(True,home='elsewhere');till(lambda:val('ap')=='1');g=page();g.click('#notice button:has-text("Nur den Hotspot")');time.sleep(4);ctl('joined=goodnet');time.sleep(3)
    ck('hotspot chosen',till(lambda:val('ap')=='1') and val('sta')=='0' and not js(g:=page())['wifi_choice'],ctl())
    settings(g);model(g);ck('choice saved',till(lambda:int(val('saves'))>0));time.sleep(4)
    boot();till(lambda:val('ap')=='1');time.sleep(3);g=page();ck('stays hotspot, no question',not js(g)['wifi_choice'] and val('sta')=='0')
    settings(g);x=g.locator('button[data-fold="wifi"]:visible').first;x.get_attribute('aria-expanded')=='true' or x.click();g.wait_for_timeout(500);t=g.inner_text('#settings');g.screenshot(path='first2.png');ck('take over later',"Gespeichertes WLAN übernehmen" in t,t[:900])
    # another network entered on the hotspot replaces the saved one
    boot(True,home='othernet');till(lambda:val('ap')=='1');g=page();ck('another network',g.evaluate("""async()=>{const k=(await fetch('/state').then(r=>r.json())).form;const r=await fetch('/setup/wifi',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({token:k,ssid:'othernet',password:'abcdefgh1'})});return r.status}""")==200 and till(lambda:val('sta')=='1',30),ctl());time.sleep(5)
    j=js(page(H));ck('kept as own',not j['wifi_choice'] and j['known']=='othernet',j)
    # nothing saved, unknown model
    boot(True,f='sim_none.bin');ck('nothing saved',till(lambda:val('ap')=='1') and js(g:=page())['wifi_choice'] and ask in g.inner_text('#notice'))
    boot(True,'other');ck('unknown model joins too',till(lambda:val('sta')=='1') and not js(page(H))['wifi_choice'] and val('saves')=='0')
    ck('page errors',not er,er)
P.kill();print('sanitizer',open('first.err').read()[:900] or 'clean');print(ok,'ok',len(bad),'fail',bad)
