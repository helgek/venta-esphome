"""Lasting settings, power failure, Power key held, protection of the original. Same folder and
addresses as browser_test.py. Each start of ./sim is one power-on with the same settings area."""
import socket,subprocess,time,os,json,io,zipfile,sys
from playwright.sync_api import sync_playwright
H='http://192.168.77.10';A='http://4.3.2.1';K='keep.bin';bad=[];ok=0
def ck(n,x,i=''):
    global ok
    if x:ok+=1
    else:bad.append(n);print('FAIL',n,str(i)[:400],flush=True)
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while(x:=s.recv(9999)):b+=x
    return b.decode()
val=lambda k:(' '+ctl()).split(f' {k}=')[1].split()[0]
def till(f,t=12):
    e=time.time()+t
    while time.time()<e:
        if f():return True
        time.sleep(.1)
    return False
P=None
def boot(f='sim_wifi.bin',mode='known'):
    global P
    if P:P.kill();P.wait();time.sleep(.3)
    P=subprocess.Popen(['./sim',f,mode,K],stdout=subprocess.DEVNULL,stderr=open('keep.err','a'));time.sleep(3)
if os.path.exists(K):os.remove(K)
open('keep.err','w').close()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path=next(iter(__import__('glob').glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None),args=['--no-proxy-server']);er=[]
    def page(u=H):
        g=b.new_context(locale='de-DE',viewport={'width':420,'height':1300},accept_downloads=True).new_page();g.on('pageerror',lambda e:er.append(str(e)));g.goto(u);g.wait_for_timeout(900);return g
    js=lambda g:g.evaluate("fetch('/state').then(r=>r.json())")
    post=lambda g,k,v:(g.evaluate(f"fetch('/control',{{method:'POST',headers:{{'Content-Type':'application/x-www-form-urlencoded'}},body:'k={k}&v={v}'}}).then(r=>r.status)"),time.sleep(.15))
    def login(g,pw='venta-esphome'):
        if g.locator('[data-tab=settings]').is_visible():g.click('[data-tab=settings]')
        g.fill('#settings [name=password]',pw);g.click('#settings button.main');g.wait_for_timeout(1300)
    def fold(g,i):
        if not g.locator(f'button[data-fold={i}][aria-expanded=true]').count():g.click(f'button[data-fold={i}]');g.wait_for_timeout(200)
    msg=lambda g:g.inner_text('#msg')
    boot();g=page();login(g);ck('nothing stored before the model is confirmed',val('saves')=='0')
    g.click('form[action="/setup/model"] button');ck('first save',till(lambda:val('saves')=='1'),ctl()[:300])
    for k,v in(('stage',2),('target',60),('brightness',4),('dim',1),('sleep_display',1),('restart',1),('restart_every',15)):post(g,k,v)
    ck('shown while waiting',js(g)['kept']=='Saving');ck('one record for all changes',till(lambda:js(g)['kept']=='Saved') and val('saves')=='2',val('saves'))
    n=val('saves');post(g,'stage',2);time.sleep(4);ck('no write without a change',val('saves')==n)
    boot();g=page();j=js(g);want=dict(stage=2,target=60,brightness=4,dim=True,sleep_display=1,restart=True,restart_every=15,resume=False,mode='Off')
    ck('kept after power failure',all(j[k]==v for k,v in want.items()),{k:j[k] for k in want});ck('model stays confirmed',j['confirm_model'] is False and j['model']=='AH510 confirmed')
    # power failure while running: stays off by default, continues only by choice
    post(g,'mode',1);ck('runs',till(lambda:val('stage')=='2'));time.sleep(4);boot();time.sleep(7);ck('stays off by default',val('stage')=='0' and val('pulses')=='0')
    g=page();fold(g,'fan');g.click('[data-k=resume][data-v="1"]');g.wait_for_timeout(900);ck('choice shown','von selbst' in g.inner_text('#controls') or 'selbst wieder ein' in g.inner_text('#controls'));time.sleep(3.5)
    boot();time.sleep(7);ck('was off: stays off',val('stage')=='0');g=page();post(g,'mode',2);time.sleep(5);post(g,'mode',1);ck('running',till(lambda:val('stage')=='2'));time.sleep(4.5)
    boot();ck('continues by itself',till(lambda:val('stage')=='2',14),ctl()[:300]);g=page();ck('same mode',js(g)['mode']=='Manual')
    post(g,'mode',0);till(lambda:val('stage')=='0');time.sleep(4);boot();time.sleep(8);ck('switched off by hand stays off',val('stage')=='0')
    g=page();post(g,'resume',0)
    # many changes while the fan turns: nothing is erased, the last value survives
    post(g,'mode',1);till(lambda:val('stage')=='2');time.sleep(2);e=val('erases')
    for i in range(6):post(g,'target',[40,45,50,55,60,65][i]);time.sleep(3.3)
    ck('saves while turning',js(g)['kept'] in('Saved','Saving') and val('stage')=='2');ck('no erase while turning',val('erases')==e);time.sleep(1.5);boot();g=page();ck('last value',js(g)['target']==65,js(g)['target'])
    # own password and Wi-Fi
    login(g);fold(g,'pass');g.locator('form[action="/setup/password"]').evaluate('f=>f.closest("details").open=true');
    for i in g.locator('form[action="/setup/password"] input[type=password]').all():i.fill('mein-neues-pw')
    g.click('form[action="/setup/password"] button');g.wait_for_timeout(4500);boot();ck('hotspot password kept','appass=mein-neues-pw' in ctl());g=page();login(g);ck('old password refused',js(g)['unlocked'] is False);login(g,'mein-neues-pw');ck('new password kept',js(g)['unlocked'])
    ck('no secret in diagnostics','neues-pw' not in ctl().split('\n',1)[1])
    # protection of the original
    fold(g,'orig');T=lambda:g.inner_text('#settings');ck('protected at first','Die Venta Original Firmware ist geschützt' in T());ck('switch blocked',g.locator('button:text-is("Überschreiben erlauben")').is_disabled())
    def dl(sel,n):
        if g.locator(sel+' input[type=checkbox]').count():g.check(sel+' input[type=checkbox]')
        with g.expect_download(timeout=60000) as d:g.click(sel+' button')
        d.value.save_as(n);g.wait_for_timeout(300);g.reload();g.wait_for_timeout(900);fold(g,'orig')
    dl('form[action="/setup/recovery-private"]','k_priv.zip');dl('form[action="/setup/recovery-reset"]','k_reset.zip');dl('form[action="/setup/backup"]','k_app.zip')
    raw=zipfile.ZipFile('k_priv.zip').read('original-recovery.bin');open('k_raw.bin','wb').write(raw);x=bytearray(raw);x[0x50000]^=1;open('k_bad.bin','wb').write(x);open('k_short.bin','wb').write(raw[:3000000]);z=zipfile.ZipFile('k_packed.zip','w',zipfile.ZIP_DEFLATED);z.writestr('original-recovery.bin',raw);z.close()
    y=bytearray(open('k_priv.zip','rb').read());y[-200000]^=1;open('k_dmg.zip','wb').write(y)
    def up(f):
        g.set_input_files('form[data-upload] input',f);g.click('form[data-upload] button');
        till(lambda:msg(g)!='' and g.locator('.busy').count()==0,40);g.wait_for_timeout(300);return msg(g)
    r=g.evaluate("(async()=>{const s=await(await fetch('/state')).json();return (await fetch('/setup/overwrite',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'token='+s.form+'&value=1'})).json()})()");ck('no shortcut around the check',r['ok'] is False,r)
    for f,w in(('k_app.zip','nur das Programm'),('k_bad.bin','stimmt nicht'),('k_short.bin','nur das Programm'),('k_packed.zip','nur das Programm'),('k_dmg.zip','beschädigt')):
        m=up(f);ck('refused '+f,w in m,m);ck('still blocked '+f,not js(g)['checked'])
    fm=lambda f:g.evaluate("async d=>{const s=await(await fetch('/state')).json();const b=Uint8Array.from(atob(d),c=>c.charCodeAt(0));return (await fetch('/setup/original-check',{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Token':s.form},body:b})).json()}",__import__('base64').b64encode(open(f,'rb').read()).decode())
    for f in('k_reset.zip','k_raw.bin'):m=fm(f);ck('accepted '+f,m['ok'],m)
    m=fm('k_bad.bin');ck('a later wrong file blocks again',not m['ok'] and not js(g)['checked']);g.reload();g.wait_for_timeout(900);fold(g,'orig')
    m=up('k_priv.zip');ck('accepted in the page','passt zu diesem Gerät' in m,m);ck('two places','an zwei Orten' in T());g.screenshot(path='keep_ok.png',full_page=True)
    g.click('button:text-is("Überschreiben erlauben")');g.wait_for_timeout(1500);ck('allowed',js(g)['overwrite']==1,msg(g));g.reload();g.wait_for_timeout(900);code=js(g)['token']
    boot();g=page();login(g,'mein-neues-pw');fold(g,'orig');ck('allowed after power failure',js(g)['overwrite']==1);ck('not in the settings code',js(g)['token']==code)
    g.click('button:text-is("Wieder schützen")');g.wait_for_timeout(1500);ck('protected again',js(g)['overwrite']==0)
    # without a backup: warning, box and password
    ex='form[action="/setup/overwrite"]';g.click('details.risk summary');ck('clear warning','nie wieder zurück' in T());g.screenshot(path='keep_risk.png',full_page=True)
    g.fill(ex+' [name=password]','mein-neues-pw');g.click(ex+' button');g.wait_for_timeout(600);ck('box needed',js(g)['overwrite']==0);g.check(ex+' [name=accept]');g.fill(ex+' [name=password]','falsch-falsch');g.click(ex+' button');g.wait_for_timeout(1200);ck('password needed',js(g)['overwrite']==0 and 'Falsches' in msg(g),msg(g))
    g.fill(ex+' [name=password]','mein-neues-pw')
    if not g.is_checked(ex+' [name=accept]'):g.check(ex+' [name=accept]')
    g.click(ex+' button');g.wait_for_timeout(1500);ck('allowed at own risk',js(g)['overwrite']==2,msg(g))
    # erase everything
    g.reload();g.wait_for_timeout(900);fold(g,'keep');f='form[action="/setup/erase"]';g.check(f+' [name=accept]');g.click(f+' button');g.wait_for_timeout(1500);ck('erased',js(g)['kept']=='Erased' and 'nächsten Start' in msg(g),msg(g));time.sleep(4);ck('area empty',set(open(K,'rb').read())=={255})
    boot();g=page();j=js(g);ck('factory state',j['confirm_model'] and j['target']==50 and j['default_password'] and j['overwrite']==0,j['target']);login(g);ck('standard password again',js(g)['unlocked'])
    # own Wi-Fi survives; the saved one of the original is not used then
    g.click('form[action="/setup/model"] button');time.sleep(4)
    # Power key on the device: short, held 4, 7 and 10 seconds
    till(lambda:'panel=2' in ctl(),8)
    def key(sec):ctl('key=23');time.sleep(sec);ctl('key=0');time.sleep(1)
    key(.3);ck('short press on',js(g)['mode']!='Off');ck('fan runs',till(lambda:val('stage')=='1'));key(4);ck('four seconds is a normal press',js(g)['mode']=='Off');till(lambda:val('stage')=='0');time.sleep(3)
    ctl('key=23');time.sleep(5.6);seen={val('light') for _ in range(14) if not time.sleep(.09)};ctl('key=0');time.sleep(1);ck('blinks',{'0/0','1024/0'}<=seen,seen);ck('letting go changes nothing',js(g)['mode']=='Off' and val('restart')=='0');time.sleep(4);ck('still here',val('restart')=='0')
    post(g,'mode',1);ck('running again',till(lambda:val('stage')=='1'));ctl('key=23');time.sleep(10.4);ctl('key=0');ck('fan stops first',till(lambda:val('stage')=='0',5));ck('original starts',till(lambda:val('restart')=='1',8) and val('next')==str(0x10000),ctl()[:200])
    boot();time.sleep(1);g=page();ck('settings survive the way back',js(g)['model']=='AH510 confirmed' and js(g)['running_black'] is False)
    # black while running, but a message always lights the display
    post(g,'running_black',1);post(g,'mode',1);till(lambda:val('stage')=='1');ck('lit at first',js(g)['visible']);ck('dark while running',till(lambda:not js(g)['visible'] and val('light')=='0/0',18),val('light'));ck('fan keeps running',val('stage')=='1')
    # water warning on: the way back works all the same
    ctl('dry=1');ck('warning lights the display',till(lambda:js(g)['water'] and js(g)['visible'],12));till(lambda:js(g)['water']);ctl('key=23');time.sleep(10.5);ctl('key=0');ck('works with a warning',till(lambda:val('restart')=='1',10))
    boot(mode='unknown');g=page();ck('unknown model stores nothing',js(g)['kept']=='Not available' and val('saves')=='0')
    ck('no script errors',not er,er);ck('sanitizer clean',not open('keep.err').read(),open('keep.err').read()[:600])
P.kill()
for f in os.listdir('.'):
    if f.startswith('k_'):os.remove(f)
print(ok,'ok',len(bad),'fail');sys.exit(bool(bad))
