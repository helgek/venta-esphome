"""Timer, history, quiet Automatic, key lock and corrections with Chromium. Same folder and files as browser_test.py."""
import subprocess,socket,time,glob,sys,json,urllib.request,urllib.parse,os
from playwright.sync_api import sync_playwright
exe=next(iter(glob.glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None)
O='http://192.168.77.10';ok=[];bad=[]
def ck(n,c,x=''):(ok if c else bad).append(n);print('ok  ' if c else 'FAIL',n,x if not c else '',flush=True)
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while(k:=s.recv(9999)):b+=k
    return b.decode()
def start():
    p=subprocess.Popen(['./sim','sim_wifi.bin','known','c_keep.bin'],stdout=subprocess.PIPE,stderr=open('sim.err','a'),text=True);p.stdout.readline();time.sleep(4);return p
def state():return json.load(urllib.request.urlopen(O+'/state',timeout=5))
def post(k,v):
    try:return json.load(urllib.request.urlopen(urllib.request.Request(O+'/control',urllib.parse.urlencode({'k':k,'v':v}).encode(),{'Origin':O,'Content-Type':'application/x-www-form-urlencoded'}),timeout=8))
    except urllib.error.HTTPError as e:return e.code
if os.path.exists('c_keep.bin'):os.remove('c_keep.bin')
open('sim.err','w').close();p=start()
with sync_playwright() as w:
  b=w.chromium.launch(executable_path=exe,args=['--no-proxy-server']);er=[]
  g=b.new_context(locale='de-DE',viewport={'width':620,'height':900}).new_page();g.on('pageerror',lambda e:er.append(str(e)));g.goto(O+'/#settings');g.wait_for_timeout(1500)
  g.fill('form[action="/login"] input','venta-esphome');g.click('form[action="/login"] button');g.wait_for_timeout(1200);g.click('form[action="/setup/model"] button');g.wait_for_timeout(2500)
  z=state();ck('start values',[z['timer'],z['timer_left'],z['auto_limit'],z['keys_locked'],z['fix_humidity'],z['fix_temperature']]==[0,0,3,0,0,0],z)
  # corrections
  h,t=z['humidity'],z['temperature'];z=post('fix_humidity',-4);ck('humidity corrected',z['fix_humidity']==-4 and abs(z['humidity']-(h-4))<1.5,(h,z['humidity']));z=post('fix_temperature',-1.5);ck('temperature corrected',z['fix_temperature']==-1.5 and abs(z['temperature']-(t-1.5))<.5,(t,z['temperature']))
  for k,v in(('fix_humidity',11),('fix_humidity',.5),('fix_temperature',5.5),('fix_temperature',.3),('auto_limit',0),('auto_limit',4),('auto_limit',1.5),('keys_locked',3),('keys_locked',.5),('timer',13),('timer',-1)):
    a=state();z=post(k,v);ck(f'refused {k}={v}',z[k]==a[k])
  ck('timer refused while off',post('timer',1)['timer']==0)
  ck('limit',post('auto_limit',2)['auto_limit']==2);ck('locked',post('keys_locked',1)['keys_locked']==1)
  # locked keys: 34=SLEEP, 23=Power on the panel
  def touch(code):ctl(f'key={code}');time.sleep(.25);ctl('key=0');time.sleep(1.2)
  before=state();touch(34);ck('key ignored',state()['mode']==before['mode']=='Off');touch(23);ck('Power switches on',state()['mode']!='Off');touch(34);m=state()['mode'];touch(23);ck('Power switches off',state()['mode']=='Off',m)
  ck('all keys',post('keys_locked',2)['keys_locked']==2);touch(34);touch(23);ck('no key switches on',state()['mode']=='Off')
  z=post('press',23*2);time.sleep(1);ck('picture still works',state()['mode']!='Off',state()['mode']);touch(23);time.sleep(.5);touch(23);ck('no key switches off',state()['mode']!='Off');post('mode',0);post('keys_locked',0);touch(23);a=state()['mode'];ck('free again',a!='Off',a)
  z=post('timer',2);ck('timer runs',z['timer']==2 and z['timer_left']==120,z['timer_left']);z=post('timer',.005);t0=time.time()
  while state()['mode']!='Off' and time.time()-t0<40:time.sleep(.5)
  ck('timer switches off',12<time.time()-t0<30 and state()['timer']==0,time.time()-t0)
  post('mode',1);post('timer',1);post('mode',0);time.sleep(1);ck('switching off ends the timer',state()['timer']==0)
  # page
  ctl('past');j=json.load(urllib.request.urlopen(O+'/history'));ck('history',len(j['h'])==len(j['t'])==len(j['s'])==287 and None in j['h'] and 2 in j['s'],len(j['h']))
  post('mode',2);post('timer',4);g.goto(O+'/');g.wait_for_timeout(2500);g.click('[data-view=advanced]');g.wait_for_timeout(500)
  if g.locator('[data-all][data-to="1"]').count():g.click('[data-all][data-to="1"]')
  g.wait_for_timeout(1500);t=g.inner_text('#controls')
  for x in('Verlauf','Letzter Punkt','Nächster Punkt','alle 5 Minuten','So markierte Teile','Schaltet aus in 4 h','Höchste Stufe in Auto','Tasten am Gerät sperren','Messwerte korrigieren'):ck('shown: '+x,x in t)
  ck('two curves',g.locator('.curve path').count()==2);g.click('[data-k=fix_humidity][data-d="1"]');g.wait_for_timeout(1500);ck('step',state()['fix_humidity']==-3)
  g.click('[data-k=fix_temperature][data-d="1"]');g.wait_for_timeout(1500);ck('half step',state()['fix_temperature']==-1);g.click('[data-k=timer][data-v="1"]');g.wait_for_timeout(1500);ck('timer by click',state()['timer']==1)
  g.click('button[data-k=keys_locked][data-v="2"]');g.wait_for_timeout(1500);ck('lock by click',state()['keys_locked']==2)
  g.screenshot(path='c_full.png',full_page=True)
  t=g.inner_text('#controls');ck('raw data explained','Live-Rohdaten' in t and 'ist der technische Bericht erforderlich' in t and 'Diagnose' not in t);g.locator('[data-open=help]').scroll_into_view_if_needed();g.screenshot(path='c_raw.png');g.click('[data-open=help]');g.wait_for_timeout(500)
  ck('leads to the report',g.locator('#settings form[action="/setup/report"]').is_visible() and g.evaluate('document.querySelector(\'form[action="/setup/report"]\').getBoundingClientRect().top<innerHeight'));g.screenshot(path='c_report.png');g.click('[data-tab=home]');g.wait_for_timeout(300)
  g.set_viewport_size({'width':360,'height':800})
  for l in('de','en','es','fr','it','pl','pt','ro','ru','tr','uk'):
    g.select_option('#lang',l);g.wait_for_timeout(700);ck('width '+l,g.evaluate('document.documentElement.scrollWidth')<=360)
  post('mode',0);time.sleep(25);k=state()['kept'];p.kill();p.wait();p=start();z=state();ck('kept after restart',[z['auto_limit'],z['keys_locked'],z['fix_humidity'],z['fix_temperature'],z['timer']]==[2,2,-3,-1,0],(k,z['auto_limit'],z['keys_locked'],z['fix_humidity']))
  ctl('key=23');time.sleep(10.6);ctl('key=0');t0=time.time()
  while 'restart=1' not in ctl() and time.time()-t0<10:time.sleep(.3)
  ck('Power 10 s returns with all keys locked','restart=1' in ctl(),ctl());ck('no script errors',not er,er);b.close()
p.kill();e=open('sim.err').read();ck('no memory errors','ERROR' not in e and 'runtime error' not in e,e[:1500])
print(f'{len(ok)}/{len(ok)+len(bad)}');sys.exit(bool(bad))
