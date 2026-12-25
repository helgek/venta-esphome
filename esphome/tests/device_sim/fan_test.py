"""Fan, water, housing and dimming through the real page against the simulated fan board."""
import json,socket,subprocess,sys,time
from playwright.sync_api import sync_playwright
H='http://192.168.77.10';D='./';bad=[];ok=0
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while(x:=s.recv(9999)):b+=x
    return b.decode()
def ck(n,x,i=''):
    global ok
    if x:ok+=1
    else:bad.append(n);print('FAIL',n,i,flush=True)
P=subprocess.Popen([D+'sim',D+'sim_wifi.bin','known'],stdout=subprocess.DEVNULL,stderr=open(D+'fan.err','w'));time.sleep(3)
st=lambda:int(ctl().split(' stage=')[1].split()[0]);pu=lambda:int(ctl().split(' pulses=')[1].split()[0]);li=lambda:ctl().split(' light=')[1].split()[0]
def till(f,x,t=9):
    e=time.time()+t
    while time.time()<e:
        if f()==x:return True
        time.sleep(.05)
    return False
try:
  with sync_playwright() as p:
    b=p.chromium.launch();g=b.new_page(viewport={'width':390,'height':1500},locale='de-DE');er=[];g.on('pageerror',lambda e:er.append(str(e)));g.goto(H);g.wait_for_timeout(1500)
    js=lambda:g.evaluate("fetch('/state').then(r=>r.json())")
    post=lambda k,v:g.evaluate(f"fetch('/control',{{method:'POST',headers:{{'Content-Type':'application/x-www-form-urlencoded'}},body:'k={k}&v={v}'}}).then(r=>r.status)")
    def fold(n):
        x=g.locator(f'button[data-fold="{n}"]:visible').first
        if x.get_attribute('aria-expanded')!='true':x.click();g.wait_for_timeout(200)
    g.click('[data-tab=settings]');g.fill('[name=password]','venta-esphome');g.click('#settings button.main');g.wait_for_timeout(1500)
    post('mode',1);time.sleep(1.5);ck('no fan before the model',st()==0 and pu()==0 and js()['fan']=='locked')
    g.click('button:has-text("AH510")');g.wait_for_timeout(2500)
    ck('ready, nothing moves by itself',js()['fan']=='ready' and pu()==0);ck('no release asked','freigeben' not in g.inner_text('body'))
    ck('standby light',li() in('0/200','1024/200'),li())
    post('mode',1);ck('starts at 1',till(st,1));time.sleep(1);j=js();ck('running shown',j['fan']=='running' and j['observed_stage']==1 and j['humidity'] is not None,j);ck('running light',li()=='1024/0',li())
    post('stage',3);ck('stage 3',till(st,3));time.sleep(1);ck('two pulses more',pu()==3,pu());post('stage',2);ck('stage 2',till(st,2))
    pairs=lambda:int(ctl().split('pairs=')[1].split(',')[0]);a=pairs();time.sleep(9);ck('sensor works while turning',pairs()>a)
    g.click('[data-tab=home]');g.wait_for_timeout(1200);k=g.locator('[data-press="13"]').bounding_box();g.mouse.click(k['x']+30,k['y']+20);ck('plus on drawing',till(st,3))
    post('mode',3);ck('sleep uses stage 1',till(st,1));post('sleep_display',1);post('brightness',5);time.sleep(.6);ck('dimmed',li()=='5/0',li());post('brightness',0);time.sleep(.6);ck('darkest',li()=='1/0',li());post('sleep_display',2);time.sleep(4);ck('black',li()=='0/0',li())
    post('mode',1);till(st,1);ctl('dry=1');ck('dry stops',till(st,0,3));time.sleep(1);j=js();ck('WATER shown',j['water'] and j['fan']=='fault',j['fan']);g.wait_for_timeout(1500);ck('no false cleaning card','Reinigung' not in g.inner_text('#notice'));ck('refill card','aus und wieder ein' in g.inner_text('#notice'));ck('light on for WATER',li()=='1024/0',li());g.screenshot(path=D+'fan_water.png')
    n=pu();time.sleep(4);ck('off by default: no try',pu()==n and not js()['restart'] and js()['restart_every']==5);ck('note shown','Venta Original Firmware ab' in (fold('water') or g.wait_for_timeout(1200) or g.inner_text('.group[aria-label=Wasser]')));g.click('[data-k=restart]');g.wait_for_timeout(1200);g.click('[data-k=restart_every][data-v="1"]');ctl('dry=0');ck('restarts by itself after refill',till(st,1,64) and (time.sleep(7) or not js()['water']))
    ck('restart setting kept',js()['restart'] and js()['restart_every']==1)
    # automatic restart: timed try on a dry device, then refill with the housing opened and closed
    post('stage',2);till(st,2);ctl('self=700');ctl('dry=1');ck('board stops itself: WATER, not E2',till(st,0,4) and (time.sleep(9) or (js()['water'] and js()['error']=='None')),js()['error']);n=pu();ck('tries by itself',till(pu,n+1,64));ck('try fails, WATER stays',till(st,0,4) and (time.sleep(9) or js()['water']))
    ctl('lid=1');time.sleep(1);ctl('dry=0');ctl('lid=0');ck('starts soon after closing',till(st,1,8));j=js();ck('WATER until proven',j['water']);ck('continues at chosen stage',till(st,2,16) and (time.sleep(1.5) or not js()['water']),ctl()[-500:]);ctl('self=1000000')
    ctl('dry=0')
    # upper part removed: recorded signals of the real device; then the keys on the display
    key=lambda k:(g.locator(f'[data-press="{k}"]').dispatch_event('pointerdown',{'button':0}),g.wait_for_timeout(80),g.locator(f'[data-press="{k}"]').dispatch_event('pointerup'),g.wait_for_timeout(900))
    ctl('top=1');time.sleep(3);j=js();ck('no upper part: WATER, not E2',j['water'] and j['error']=='None',j['error']);n=pu();time.sleep(63);ck('tries go on',pu()>n and js()['water']);key(13);ck('plus works while waiting',js()['stage']==3)
    key(23);ck('Power key switches off',js()['mode']=='Off');key(23);ck('Power key switches on',js()['mode']=='Manual');ctl('top=0');ck('runs again',till(st,3,70));time.sleep(6);ck('WATER gone',not js()['water'])
    # stepping down shows the chosen stage at once
    post('stage',2);seen=set()
    for _ in range(25):seen.add(g.evaluate("fetch('/state').then(r=>r.json()).then(s=>s.payload)"));time.sleep(.05)
    ck('display does not jump',len(seen)<=2,seen);ck('stage 2 reached',till(st,2,3))
    ck('event log','FAN,ms' in ctl())
    ctl('lid=1');ck('open housing stops',till(st,0,3));time.sleep(1);j=js();ck('E1',j['error']=='E1' and j['mode']=='Off',j['error']);g.wait_for_timeout(1500);ck('E1 card','Gehäuse offen' in g.inner_text('#notice'));post('mode',1);time.sleep(4);ck('no start while open',st()==0)
    ctl('lid=0');time.sleep(2.5);ck('E1 clears, stays off',js()['error']=='None' and st()==0);post('mode',1);ck('starts again',till(st,1))
    post('mode',2);time.sleep(1);ck('Auto keeps turning',st()>=1);ck('Auto chooses',till(st,2,25),st());post('target',30);ck('Auto stops when humid',till(st,0,95),st());post('target',50);post('mode',1);ck('manual again',till(st,2,12) or st()>0)
    post('mode',0);ck('off',till(st,0));time.sleep(3.5);g.click('[data-tab=settings]');g.wait_for_timeout(1200);fold('orig')
    e=time.time()+15
    with g.expect_download(timeout=15000) as d:g.locator('form[action="/setup/backup"] button').click()
    ck('download after fan use',d.value.suggested_filename.endswith('.bin') or bool(d.value.suggested_filename),d.value.suggested_filename);time.sleep(9)
    ctl('deadstop=1');post('mode',1);till(st,1);time.sleep(1);n=pu();post('mode',0);time.sleep(7);ck('refused stop: E2, one pulse only',js()['error']=='E2' and pu()==n+1,(js()['error'],pu()-n))
    ck('page errors',not er,er)
finally:P.kill()
print('sanitizer','clean' if not open(D+'fan.err').read() else open(D+'fan.err').read()[:900]);print(ok,'ok',len(bad),'fail',bad)
