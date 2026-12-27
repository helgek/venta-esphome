"""End-to-end check of the simulated device with Chromium. Run in a folder that holds the built
./sim, sim_none.bin and sim_wifi.bin (private owner backup, the latter with invented Wi-Fi data).
Both stay outside the repository. Needs 4.3.2.1 and 192.168.77.10 on the loopback device."""
import subprocess,socket,time,glob,zipfile,io,sys,hashlib,json,re
from playwright.sync_api import sync_playwright
exe=next(iter(glob.glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None)
H='http://192.168.77.10';A='http://4.3.2.1';ok=[];bad=[]
def ck(n,c,x=''):(ok if c else bad).append(n);print('ok  ' if c else 'FAIL',n,x if not c else '')
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while(k:=s.recv(9999)):b+=k
    return b.decode()
class Sim:
    def __init__(s,f,m):
        s.p=subprocess.Popen(['./sim',f,m],stdout=subprocess.PIPE,stderr=open('sim.err','a'),text=True);s.boot=s.p.stdout.readline().strip();time.sleep(2.6)
    def end(s):r=s.p.poll();s.p.kill();s.p.wait();time.sleep(.3);return r
def dl(g,sel):
    with g.expect_download(timeout=60000) as d:g.click(sel)
    return open(d.value.path(),'rb').read()
def fold(g,i):
    if not g.locator(f'button[data-fold={i}][aria-expanded=true]').count():g.click(f'button[data-fold={i}]')
open('sim.err','w').close()
flash=open('sim_wifi.bin','rb').read()
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=exe,args=['--no-proxy-server']);er=[]
  def page(url,**k):
    c=b.new_context(locale='de-DE',viewport={'width':620,'height':900},accept_downloads=True,**k);g=c.new_page();g.on('pageerror',lambda e:er.append(str(e)));g.on('console',lambda m:er.append(m.text) if m.type=='error' and 'favicon' not in m.text and '503' not in m.text else 0);g.goto(url);g.wait_for_timeout(700);return g
  W=lambda g,t=900:g.wait_for_timeout(t)
  # --- reviewed device, saved Wi-Fi taken over
  s=Sim('sim_wifi.bin','known');ck('start known',s.boot.startswith('boot=1 page=1 writes=1 next=0x10000'),s.boot)
  c=ctl();ck('joined home Wi-Fi by itself','sta=1' in c and 'ap=0' in c and 'wifi_import=1' in c,c);ck('no credentials in diagnostics','goodnet' not in c and 'geheim' not in c)
  g=page(H);ck('German page',g.inner_text('[data-tab=home]')=='Bedienung');W(g,4500);g.reload();W(g);ck('climate','46,3 %' in g.inner_text('#controls') and '23,4' in g.inner_text('#controls'),g.inner_text('#controls')[:300])
  ck('locked until label',g.locator('[data-go=settings]').count()==1)
  fold(g,'fan');g.click('[data-k=mode][data-v="1"]');W(g);ck('explains missing label','bestätige zuerst das Modell' in g.inner_text('#msg'),g.inner_text('#msg'));g.dispatch_event('[data-press="23"]','pointerdown',{'button':0});ck('drawing explains too','bestätige zuerst' in g.inner_text('#msg'));g.dispatch_event('[data-press="23"]','pointerup')
  r=g.evaluate("fetch('/setup/model',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'token='+'0'.repeat(64)+'&model=AH510'}).then(r=>r.json())");ck('no login -> refused',r['ok'] is False,r)
  st=g.evaluate("fetch('/state').then(r=>r.json())");ck('no token without login',st['form']=='' and not st['unlocked'] and 'report' not in st)
  g.click('[data-tab=settings]');g.fill('[name=password]','falsch-falsch');g.click('#settings button.main');W(g);ck('wrong password',g.inner_text('#msg')=='Falsches Passwort.',g.inner_text('#msg'))
  g.fill('[name=password]','venta-esphome');g.click('#settings button.main');W(g);ck('login',g.locator('form[action="/setup/model"]').count()==1)
  g.click('form[action="/setup/model"] button');W(g,2200);ck('label confirmed',g.locator('form[action="/setup/model"]').count()==0)
  fold(g,'wifi');ck('another saved network offered','Gespeichertes WLAN übernehmen' in g.inner_text('#settings'))
  g.click('[data-tab=home]');W(g,400)
  for k,v,f in(('mode',1,'mode'),('stage',2,'stage')):g.click(f'[data-k={k}][data-v="{v}"]');W(g,500);ck('set '+k,'on' in g.get_attribute(f'[data-k={k}][data-v="{v}"]','class'))
  fold(g,'air');g.click('[data-k=target][data-d="1"]');W(g,500);ck('target 55',g.locator('output').first.inner_text()=='55 %')
  fold(g,'disp');g.click('[data-k=sleep_display][data-v="1"]');W(g,500);ck('dimmed',' light=2/0 ' in ctl() or g.evaluate("fetch('/state').then(r=>r.json())")['pwm'])
  g.click('[data-k=brightness][data-d="-1"]');W(g,500);g.click('[data-k=dim]');W(g,500);ck('switch',g.get_attribute('[data-k=dim]','aria-checked')=='true')
  g.click('[data-k=sleep_display][data-v="2"]');W(g,400);fold(g,'care');g.click('[data-k=service]');W(g,500);ck('reminder','neu gestartet' in g.inner_text('#msg'))
  g.click('[data-view=advanced]');W(g,300);fold(g,'dev');ck('settings code',len(g.inner_text('#code'))==32,g.inner_text('#code'))
  # drawing: real segments, short and long press
  def tap(x,k,ms=120):
    b=x.locator(f'[data-press="{k}"]').bounding_box();x.mouse.move(b['x']+b['width']/2,b['y']+b['height']/2);x.mouse.down();x.wait_for_timeout(ms);x.mouse.up();x.wait_for_timeout(1100)
  js="fetch('/state').then(r=>r.json())";g.evaluate('scrollTo(0,0)');g.click('[data-k=mode][data-v="1"]');W(g,1500);g.evaluate('scrollTo(0,0)')
  n=lambda c:g.locator('.lcd .'+c).count();ck('drawing lit',n('on')>10)
  a=g.evaluate(js)['stage'];tap(g,13);ck('plus raises stage',g.evaluate(js)['stage']==min(3,a+1))
  tap(g,14);ck('AUTO blinks',g.evaluate(js)['mode']=='Automatic' and 'blink' in g.locator('text.on.blink',has_text='AUTO').first.get_attribute('class'))
  tap(g,14,3300);W(g,600);b4=g.evaluate(js)['target'];tap(g,13);tap(g,14,3300);ck('hold AUTO edits target',g.evaluate(js)['target']==min(70,b4+5),g.evaluate(js)['target'])
  tap(g,34);ck('SLEEP',g.evaluate(js)['mode']=='Sleep');W(g,4500);ck('drawing goes black',g.locator('.lcd.black').count()==1);tap(g,23);ck('first tap only wakes',g.evaluate(js)['mode']=='Sleep' and g.locator('.lcd.black').count()==0);tap(g,23);ck('second tap switches off',g.evaluate(js)['mode']=='Off')
  g.click('[data-view=advanced]');W(g,400);fold(g,'wl');x=g.inner_text('.group[aria-label=WLAN]');ck('Wi-Fi facts','Net "x" ä' in x and '-57 dBm' in x and 'WPA2' in x and '192.168.77.1' in x,x)
  g.click('[data-view=esphome]');ck('dashboard in new tab',g.get_attribute('#esp','target')=='_blank');g.click('[data-view=compact]');g.click('[data-k=mode][data-v="1"]');W(g,500)
  # downloads need Off
  g.click('[data-tab=settings]');fold(g,'orig');ck('backup locked while on',g.is_disabled('form[action="/setup/backup"] button'))
  g.click('[data-tab=home]');g.click('[data-k=mode][data-v="0"]');W(g,2600);g.click('[data-tab=settings]');W(g,3300)
  z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/backup"] button')));ck('program backup',z.testzip() is None and z.read('original-app.bin')==flash[0x10000:0x10000+1254832])
  W(g,300);z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/recovery-reset"] button')));i=z.read('original-recovery.bin');ck('complete without settings',z.testzip() is None and len(i)==4194304 and i[0x10000:0x1f0000]==flash[0x10000:0x1f0000] and set(i[0x9000:0xe000])=={255} and set(i[0x3d0000:])=={255} and b'goodnet' not in i)
  g.check('form[action="/setup/recovery-private"] input[type=checkbox]');z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/recovery-private"] button')));i=z.read('original-recovery.bin');ck('complete with settings on home network',i[0x9000:0xe000]==flash[0x9000:0xe000] and i[0x3d0000:]==flash[0x3d0000:])
  fold(g,'help');t=dl(g,'form[action="/setup/report"] button').decode();ck('raw data name their limits',g.evaluate("fetch('/venta/diagnostics').then(r=>r.text())").rstrip().endswith('the technical report is required (Settings, Help and support).'));ck('report known','1.0.0.6 (recognised)' in t and 'AH510 (confirmed' in t and 'goodnet' not in t,t)
  # password
  fold(g,'pass');g.click('#settings details:has(form[action="/setup/password"]) summary');g.fill('form[action="/setup/password"] [name=password]','neues-passwort');g.fill('[name=repeat]','anders-anders');g.click('form[action="/setup/password"] button');W(g);ck('repeat differs','nicht gleich' in g.inner_text('#msg'),g.inner_text('#msg'))
  g.fill('form[action="/setup/password"] [name=password]','neues-passwort');g.fill('[name=repeat]','neues-passwort');g.click('form[action="/setup/password"] button');W(g,1500);ck('password changed',g.locator('form[action="/login"]').count()==1 and 'appass=neues-passwort' in ctl(),g.inner_text('#msg'))
  g.fill('[name=password]','neues-passwort');g.click('#settings button.main');W(g,1200)
  # wrong network: device returns
  fold(g,'wifi');g.fill('[name=ssid]','falsches-netz');g.fill('form[action="/setup/wifi"] [name=password]','irgendwas-123');g.click('form[action="/setup/wifi"] button');W(g,2500);ck('leaves network','sta=0' in ctl(),g.inner_text('#msg'))
  g.wait_for_timeout(64000);ck('returns after failure','sta=1' in ctl());g.reload();W(g,1500);ck('failure is explained','fehlgeschlagen' in g.inner_text('#settings'),g.inner_text('#settings')[:200])
  # hotspot from the page
  g.click('form[action="/setup/hotspot"] button');W(g,2500);ck('hotspot on','ap=1' in ctl(),ctl()[:80])
  h=page(A);ck('hotspot page unlocked',h.evaluate("fetch('/state').then(r=>r.json()).then(s=>s.unlocked&&s.hotspot)"))
  W(h,3500);fold(h,'hs');x=h.inner_text('.group[aria-label=Hotspot]');ck('three clients','Verbundene Geräte (3)' in x and '6A:1F:0C:52:3A:7F' in x and '4.3.2.2' in x and 'dieses Gerät' in x and 'Chrome' in x,x[:400])
  import urllib.request
  class N(urllib.request.HTTPRedirectHandler):
    def redirect_request(s,*a):return None
  o=urllib.request.build_opener(urllib.request.ProxyHandler({}),N)
  def raw(path,host,ua='x',al=''):
    try:r=o.open(urllib.request.Request(A+path,headers={'Host':host,'User-Agent':ua,'Accept-Language':al}));return r.status,r.read().decode()
    except urllib.error.HTTPError as e:return e.code,e.headers.get('Location')
  ck('any address leads here',raw('/x','irgendwas.de')==(302,A+'/'),raw('/x','irgendwas.de'));ck('sign-in window',raw('/generate_204','connectivitycheck.gstatic.com')==(302,A+'/open'))
  ck('sign-in page in Turkish','Tarayıcınızda' in raw('/open','4.3.2.1',al='tr-TR,tr;q=0.9')[1])
  q=h.context.new_page();q.goto(A+'/open');q.click('#copy');ck('copy button',q.inner_text('#copy') in('Kopiert','Bitte selbst kopieren'),q.inner_text('#copy'));q.screenshot(path='portal2.png')
  ck('hotspot keeps display on',h.locator('.lcd.black').count()==0)
  h.click('[data-tab=settings]');fold(h,'wifi');x=h.inner_text('#settings');ck('saved networks offered','Zuletzt benutzt' in x and 'Aus der Venta Original Firmware' in x and 'geheim' not in x,x[:300])
  h.locator('.saved form').first.locator('button').click();W(h,4000);ck('last network joined','sta=1' in ctl() and 'ap=0' in ctl(),ctl()[:80])
  g=page(H+'/#settings');g.fill('[name=password]','neues-passwort');g.click('#settings button.main');W(g,3500);fold(g,'wifi');g.click('form[action="/setup/hotspot"] button');W(g,2500);h=page(A);W(h,2500)
  h.click('[data-tab=settings]');fold(h,'wifi');h.locator('.saved form').last.locator('button').click();W(h,5000);ck('original network joined','sta=1' in ctl() and 'ap=0' in ctl(),ctl()[:80])
  g=page(H+'/#settings');g.fill('[name=password]','neues-passwort');g.click('#settings button.main');W(g,3500);fold(g,'wifi');g.click('form[action="/setup/hotspot"] button');W(g,2500);h=page(A);W(h,2500)
  h.click('[data-tab=settings]');fold(h,'wifi');h.fill('[name=ssid]','goodnet');h.fill('form[action="/setup/wifi"] [name=password]','geheimes-wlan');h.click('form[action="/setup/wifi"] button');W(h,6000);ck('joined through form','sta=1' in ctl() and 'ap=0' in ctl())
  g=page(H+'/#settings');g.fill('[name=password]','neues-passwort');g.click('#settings button.main');W(g,3500);fold(g,'orig')
  g.check('form[action="/setup/return"] input[type=checkbox]');g.click('form[action="/setup/return"] button');W(g,2500);ck('return to Venta firmware','restart=1' in ctl() and 'next=65536' in ctl(),ctl()[:90]);ck('sim alive known',s.end() is None)
  # --- nothing saved
  s=Sim('sim_none.bin','known');ck('nothing saved -> hotspot','ap=1' in ctl() and 'wifi_import=2' in ctl());s.end()
  # --- reviewed original firmware, but another model on the label
  s=Sim('sim_wifi.bin','known');g=page(H);W(g,4500);J=lambda:g.evaluate("fetch('/state').then(r=>r.json())");post=lambda u,d:g.evaluate("([u,d])=>fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:d}).then(r=>r.json())",[u,d])
  g.click('[data-tab=settings]');g.fill('[name=password]','venta-esphome');g.click('#settings button.main');W(g,1500)
  ck('other label offered','anderes Modell' in g.inner_text('#settings') and g.locator('.group[aria-label*="Laufzeit"]').count()==0,g.inner_text('#settings')[:400]);g.screenshot(path='other.png',full_page=True)
  r=post('/setup/stay','token='+J()['form']+'&value=1');ck('no longer time before confirming',r['ok'] is False,r)
  g.click('form[action="/setup/risk"] button');W(g);ck('other label needs tick',J()['risk'] is False);g.check('form[action="/setup/risk"] [name=accept]');g.click('form[action="/setup/risk"] button');W(g,2500);j=J()
  ck('other label unlocked',j['risk'] and j['identity']=='known' and not j['confirm_model'] and j['model']=='Other model, own risk' and 'eigene Gefahr' in g.inner_text('#notice'),j['model'])
  fold(g,'fan');g.click('[data-k=mode][data-v="1"]');W(g,1500);ck('other label controls work',J()['mode']=='Manual',g.inner_text('#msg'))
  for v in('1','2'):r=post('/setup/stay','token='+J()['form']+'&accept=lasting&value='+v);ck('other label: no longer time '+v,r['ok'] is False and J()['return_minutes']<=30,r)
  r=post('/setup/model','token='+J()['form']+'&model=AH510');ck('no confirmation while unlocked',r['ok'] is False,r)
  g.click('[data-k=mode][data-v="0"]');W(g,3500);t=g.evaluate("([d])=>fetch('/setup/report',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:d}).then(r=>r.text())",['consent=yes&token='+J()['form']]);ck('report other label','unlocked at own risk' in t and 'please add' in t and '1.0.0.6 (recognised)' in t,t[:300])
  g.click('#notice [data-open=orig]');W(g,3000);ck('other label: no promise to save',g.locator('.group[aria-label="Einstellungen auf dem Gerät"]').count()==0);z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/backup"] button')));ck('backup at own risk',z.testzip() is None)
  g.click('#notice form[action="/setup/risk"] button');W(g,2500);j=J();ck('other label locked again',not j['risk'] and j['confirm_model'] and post('/control','k=mode&v=1')['mode']=='Off',j['model'])
  ck('sensor keeps running',j['temperature'] is not None and 'fault=0' in ctl());ck('sim alive other label',s.end() is None)
  # --- unknown model
  s=Sim('sim_wifi.bin','unknown');ck('start unknown',s.boot.startswith('boot=2 page=1 writes=1 next=0x10000'),s.boot);c=ctl();ck('unknown: no pin, no bus touched','pins=0 bus=0' in c and 'sta=1' in c,c[:120])
  g=page(H);ck('first screen','noch nicht unterstützt' in g.inner_text('#start') and not g.is_visible('#tabs'));x=g.evaluate("fetch('/control',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'k=mode&v=1'}).then(r=>r.json()).then(s=>s.mode)");ck('unknown: control refused',x=='Off')
  g.fill('#start [name=password]','venta-esphome');g.click('form[action="/login"] button');W(g,3500);t=g.input_value('#report');ck('report unknown','9.9.9-other (not recognised)' in t and 'same as AH510' in t and re.search(r'SHA-256\): [0-9a-f]{64}',t) and 'goodnet' not in t,t)
  z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/backup"] button')));ck('unknown program',z.testzip() is None and hashlib.sha256(z.read('original-app.bin')).hexdigest() in t)
  z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/recovery-reset"] button')));ck('unknown complete without settings',b'goodnet' not in z.read('original-recovery.bin'))
  g.check('form[action="/setup/recovery-private"] input[type=checkbox]');z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/recovery-private"] button')));ck('unknown complete with settings',b'goodnet' in z.read('original-recovery.bin'))
  ctl('mask=16');g.click('form[action="/setup/risk"] button');ck('risk needs tick',g.is_visible('#start'));g.check('[name=accept]');g.click('form[action="/setup/risk"] button');W(g,1800);ck('own risk opens controls',g.is_visible('#controls') and 'pins=0' not in ctl(),ctl()[:90])
  fold(g,'fan');g.click('[data-k=mode][data-v="1"]');W(g);W(g,6000);ck('implausible signals still block',' pulses=0 ' in ctl() and g.evaluate("fetch('/state').then(r=>r.json())")['water'],ctl()[:200])
  ctl('mask=0');W(g,1000);g.click('[data-k=mode][data-v="1"]');W(g);ck('plausible signals allow','on' in g.get_attribute('[data-k=mode][data-v="1"]','class'),g.inner_text('#msg'));g.screenshot(path='risk2.png')
  g.click('#notice form button');W(g,1800);ck('locked again',g.is_visible('#start'))
  g.check('[name=attestation]');g.click('form[action="/setup/return"] button');W(g,2500);ck('unknown returns','restart=1' in ctl());ck('sim alive unknown',s.end() is None)
  # --- sensor starts only after the decision and survives lock and unlock
  s=Sim('sim_wifi.bin','unknown');g=page(H);g.fill('#start [name=password]','venta-esphome');g.click('form[action="/login"] button');W(g,1500)
  for n in('first','second'):
    g.check('[name=accept]');g.click('form[action="/setup/risk"] button');W(g,9000);ck('sensor after '+n+' unlock','46,3 %' in g.inner_text('#controls') and 'fault=0' in ctl(),ctl())
    g.click('#notice form button');W(g,2500);ck('locked after '+n,g.is_visible('#start'))
  s.end()
  # --- unknown layout / damaged original
  s=Sim('sim_wifi.bin','layout');g=page(H);g.fill('#start [name=password]','venta-esphome');g.click('form[action="/login"] button');W(g,3500);ck('layout listed','different from AH510' in g.input_value('#report') and re.search(r'storage +type 1/130, data, SPIFFS',g.input_value('#report')),g.input_value('#report'))
  g.click('form[action="/setup/recovery-reset"] button');W(g,2500);ck('unsafe file refused, page stays','konnte nicht erstellt' in g.inner_text('#msg') and g.is_visible('#start'),g.url+g.inner_text('#msg'))
  g.check('form[action="/setup/recovery-private"] input[type=checkbox]');z=zipfile.ZipFile(io.BytesIO(dl(g,'form[action="/setup/recovery-private"] button')));i=z.read('original-recovery.bin');ck('raw copy complete',len(i)==4194304 and i[:0x10000]==flash[:0x10000]);s.end()
  s=Sim('sim_wifi.bin','damaged');ck('damaged original never selected',s.boot.startswith('boot=3 page=1 writes=0'),s.boot);g=page(H);g.fill('#start [name=password]','venta-esphome');g.click('form[action="/login"] button');W(g,3500);ck('return disabled',g.is_disabled('form[action="/setup/return"] button') and 'not available' in g.input_value('#report'));s.end()
  print('page errors',er)
e=open('sim.err').read();print('sanitizer',e[:1500] or 'clean');print(len(ok),'ok',len(bad),'fail',bad)
