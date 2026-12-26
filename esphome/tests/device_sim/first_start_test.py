"""First start: nothing is taken over without a choice. Same folder and addresses as keep_test.py."""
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
def boot(new=False,mode='known'):
    global P
    if P:P.kill();P.wait();time.sleep(.3)
    if new and os.path.exists(K):os.remove(K)
    P=subprocess.Popen(['./sim','sim_wifi.bin',mode,K],env={**os.environ,'SIM_FIRST':'1'},stdout=subprocess.DEVNULL,stderr=open('first.err','a'));time.sleep(3)
open('first.err','w').close()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path=next(iter(__import__('glob').glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None),args=['--no-proxy-server']);er=[]
    def page(u=A):
        g=b.new_page(viewport={'width':390,'height':1200},locale='de-DE');g.on('pageerror',lambda e:er.append(str(e)));g.goto(u);g.wait_for_timeout(1500);return g
    js=lambda g:g.evaluate("fetch('/state').then(r=>r.json())")
    boot(True);ck('hotspot only',till(lambda:val('ap')=='1') and val('sta')=='0',ctl());g=page();j=js(g)
    ck('asks',j['wifi_choice'] and j['original_network'] and 'Welches WLAN' in g.inner_text('#notice'),j);g.screenshot(path='first.png');time.sleep(6);ck('waits for the choice',val('sta')=='0')
    g.click('#notice button:has-text("übernehmen")');ck('joins',till(lambda:val('sta')=='1',30),ctl())
    time.sleep(5);g=page(H);j=js(g);ck('chosen',not j['wifi_choice'] and 'Welches WLAN' not in g.inner_text('#notice'))
    g.click('[data-tab=settings]');g.fill('[name=password]','venta-esphome');g.click('#settings button.main');g.wait_for_timeout(1500);g.click('button:has-text("AH510")');ck('saved',till(lambda:int(val('saves'))>0 and js(g)['kept']=='Saved'));time.sleep(4)
    boot();ck('own setting after restart',till(lambda:val('sta')=='1'))
    boot(True);till(lambda:val('ap')=='1');g=page();g.click('#notice button:has-text("Nur den Hotspot")');g.wait_for_timeout(1500);ck('hotspot chosen',not js(g)['wifi_choice'] and val('sta')=='0')
    g.click('[data-tab=settings]');g.wait_for_timeout(500);g.click('button:has-text("AH510")');ck('saved without network',till(lambda:int(val('saves'))>0));time.sleep(4)
    boot();till(lambda:val('ap')=='1');g=page();ck('stays hotspot, no question',not js(g)['wifi_choice'] and val('sta')=='0')
    g.click('[data-tab=settings]');g.wait_for_timeout(500);x=g.locator('button[data-fold="wifi"]:visible').first;x.get_attribute('aria-expanded')=='true' or x.click();g.wait_for_timeout(500);t=g.inner_text('#settings');g.screenshot(path='first2.png');ck('take over later',"Gespeichertes WLAN übernehmen" in t,t[:900])
    boot(True,'other');ck('unknown model asks too',till(lambda:val('ap')=='1') and js(g:=page())['wifi_choice'] and 'Welches WLAN' in g.inner_text('#notice'))
    ck('page errors',not er,er)
P.kill();print('sanitizer',open('first.err').read()[:900] or 'clean');print(ok,'ok',len(bad),'fail',bad)
