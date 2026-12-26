"""Permanent operation, 24 hours and restart with Chromium. Simulation only. Same folder and files as browser_test.py."""
import subprocess,socket,time,glob,sys,json,urllib.request,urllib.parse,os,re
from playwright.sync_api import sync_playwright
exe=next(iter(glob.glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None)
O='http://192.168.77.10';ok=[];bad=[];OWN=0x1f0000;ORIG=0x10000
SW,CRASH,POWER=3,4,1 # esp_reset_reason
def ck(n,c,x=''):(ok if c else bad).append(n);print('ok  ' if c else 'FAIL',n,x if not c else '',flush=True)
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while(k:=s.recv(9999)):b+=k
    return b.decode()
def nxt():return int(re.search(r'next=(\d+)',ctl()).group(1))
def restarted():return 'restart=1' in ctl()
def start(why=POWER,build=7,up=0,rtc='l_rtc.bin'):
    e=dict(os.environ,SIM_RESET=str(why),SIM_BUILD=str(build),SIM_UPTIME=str(up),SIM_RTC=rtc)
    p=subprocess.Popen(['./sim','sim_wifi.bin','known','l_keep.bin'],stdout=subprocess.PIPE,stderr=open('sim.err','a'),text=True,env=e);p.first=p.stdout.readline();time.sleep(4);return p
def end(p):p.kill();p.wait()
def state():return json.load(urllib.request.urlopen(O+'/state',timeout=5))
def post(k,v):return json.load(urllib.request.urlopen(urllib.request.Request(O+'/control',urllib.parse.urlencode({'k':k,'v':v}).encode(),{'Origin':O,'Content-Type':'application/x-www-form-urlencoded'}),timeout=8))
def until(f,s=90):
    t=time.time()
    while time.time()-t<s:
        try:
            if f():return time.time()-t
        except Exception:pass
        time.sleep(.5)
    return 0
for f in('l_keep.bin','l_rtc.bin'):
    if os.path.exists(f):os.remove(f)
open('sim.err','w').close();p=start()
with sync_playwright() as w:
  b=w.chromium.launch(executable_path=exe,args=['--no-proxy-server']);er=[]
  g=b.new_context(locale='de-DE',viewport={'width':620,'height':900}).new_page();g.on('pageerror',lambda e:er.append(str(e)))
  def login():
    g.goto('about:blank');g.goto(O+'/#settings');g.wait_for_timeout(1500)
    if g.locator('form[action="/login"] input').count():g.fill('form[action="/login"] input','venta-esphome');g.click('form[action="/login"] button');g.wait_for_timeout(1500)
  def send(path,**v):return g.evaluate('''async([p,v])=>{const s=await(await fetch('/state')).json();const r=await fetch(p,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({token:s.form||'',...v})});return [r.status,await r.text()]}''',[path,v])
  def fold():
    if not g.locator('button[data-fold=stay][aria-expanded=true]').count():g.click('button[data-fold=stay]');g.wait_for_timeout(300)
  words=lambda:g.inner_text('#settings')
  g.goto(O+'/');a=send('/setup/stay',value='1');a2=send('/setup/restart');ck('no access without password',state()['stay']==0 and '"ok":true' not in a[1]+a2[1],(a,a2))
  login();g.click('form[action="/setup/model"] button');g.wait_for_timeout(2500)
  z=state();ck('starts as before',[z['stay'],z['stay_state'],z['gave_up'],z['can_restart']]==[0,'Trial',False,False] and nxt()==ORIG,(z['stay_state'],nxt()))
  ck('30 minutes',28<=z['return_minutes']<=30,z['return_minutes'])
  # page
  g.reload();g.wait_for_timeout(1500);fold()
  for x in('Laufzeit dieser Firmware','30 Minuten','24 Stunden','Dauerhaft verwenden','vollständige Sicherung'):ck('shown: '+x,x in words())
  ck('no restart offered',g.locator('form[action="/setup/restart"]').count()==0)
  a=send('/setup/restart');ck('restart refused',not restarted() and state()['stay']==0,a);a=send('/setup/stay',value='2');ck('needs confirmation',state()['stay']==0,a);send('/setup/stay',value='3');ck('invalid refused',state()['stay']==0)
  # 24 hours
  send('/setup/stay',value='1');time.sleep(1);z=state();ck('day',z['stay_state']=='Day' and 1438<=z['return_minutes']<=1440 and nxt()==ORIG,(z['stay_state'],z['return_minutes'],nxt()))
  send('/setup/stay',value='0');time.sleep(1);z=state();ck('back to 30 minutes',z['stay_state']=='Trial' and 29<=z['return_minutes']<=30,z['return_minutes'])
  # permanent: by click, while the fan runs it only waits
  post('mode',2);g.reload();g.wait_for_timeout(1500);fold()
  f=g.locator('form:has(input[value=lasting])');f.locator('input[type=checkbox]').check();f.locator('button').click();g.wait_for_timeout(1500);z=state()
  ck('chosen by click',z['stay']==2 and z['stay_state'] in('Checking','Waiting') and nxt()==ORIG,(z['stay_state'],nxt()))
  ck('waits for standstill',until(lambda:state()['stay_state']=='Waiting') and nxt()==ORIG,(state()['stay_state'],nxt()))
  time.sleep(5);ck('still the original while running',nxt()==ORIG);post('mode',0)
  ck('permanent after switching off',until(lambda:state()['stay_state']=='On',40) and nxt()==OWN,(state()['stay_state'],nxt()))
  g.wait_for_timeout(2500);ck('restart offered',g.locator('form[action="/setup/restart"]').count()==1);ck('state shown','Der Dauerbetrieb ist aktiv' in words())
  fold();g.screenshot(path='l_page.png',full_page=True)
  g.set_viewport_size({'width':360,'height':800})
  for l in('de','en','es','fr','it','pl','pt','ro','ru','tr','uk'):
    g.select_option('#lang',l);g.wait_for_timeout(500);fold();ck('width '+l,g.evaluate('document.documentElement.scrollWidth')<=360)
  g.select_option('#lang','de')
  post('mode',2);time.sleep(1);send('/setup/restart');time.sleep(2);ck('no restart while running',not restarted());post('mode',0);time.sleep(4)
  ck('still permanent',until(lambda:state()['stay_state']=='On',10));send('/setup/restart');ck('restart',until(restarted,10) and nxt()==OWN);end(p)
  p=start(SW);z=state();ck('stays after restart',z['stay_state']=='On' and nxt()==OWN,(p.first,z['stay_state'],nxt()));end(p)
  p=start(POWER);z=state();ck('stays after power cut',z['stay_state']=='On' and nxt()==OWN,(p.first,z['stay_state'],nxt()));end(p)
  p=start(POWER,up=4294967-60);until(lambda:False,75);z=state();ck('49 days: clock overflow',z['stay_state']=='On' and nxt()==OWN and not restarted(),(z['stay_state'],z['return_minutes']));end(p)
  # another build must prove itself first
  p=start(SW,build=9);z=state();ck('new build is guarded',z['stay_state']=='Checking' and nxt()==ORIG,(p.first,z['stay_state'],nxt()));ck('then permanent',until(lambda:nxt()==OWN and state()['stay_state']=='On'));end(p)
  # selecting fails: original stays selected
  p=start(SW,build=11);ctl('select=0');t=until(lambda:state()['stay_state']=='Failed',240);ck('failure reported',t and nxt()==ORIG,(state()['stay_state'],nxt()));end(p)
  p=start(SW,build=11);until(lambda:nxt()==OWN);end(p)
  # crashes
  p=start(CRASH,build=11);ck('crash 1: original selected',nxt()==ORIG and state()['stay_state']=='Checking');ck('crash 1: healthy again',until(lambda:nxt()==OWN));end(p)
  p=start(CRASH,build=11);ck('crash 2: original selected',nxt()==ORIG);ck('crash 2: healthy again',until(lambda:nxt()==OWN));end(p)
  p=start(CRASH,build=11);ck('crash 3: returns by itself',until(restarted,20) and nxt()==ORIG,ctl());end(p)
  p=start(POWER,build=11);z=state();ck('told afterwards',z['gave_up'] is True and z['stay']==0 and z['stay_state']=='Trial' and nxt()==ORIG,(z['gave_up'],z['stay'],nxt()))
  login();fold();ck('notice shown','dreimal hintereinander' in words())
  send('/setup/stay',value='2',accept='lasting');ck('can be chosen again',until(lambda:state()['stay_state']=='On') and nxt()==OWN and state()['gave_up'] is False,(state()['stay_state'],state()['gave_up']))
  # way back out of permanent operation
  send('/setup/stay',value='1');ck('back to 24 hours',until(lambda:state()['stay_state']=='Day',10) and until(lambda:nxt()==ORIG,10) and state()['return_minutes']<=1440,(state()['stay_state'],nxt()))
  send('/setup/stay',value='2',accept='lasting');ck('on again',until(lambda:nxt()==OWN,15));time.sleep(2);ctl('key=23');t=until(restarted,25);ck('Power 10 s returns to the original',t and nxt()==ORIG,(t,ctl()))
  end(p);p=start(POWER,build=11);until(lambda:state()['stay_state']=='On');ret=lambda:ctl().split(' return=')[1].split('\n')[0]
  # the same from Home Assistant
  until(lambda:ret().startswith('Possible'),30);ck('button: possible',nxt()==OWN and ret().startswith('Possible'),ret())
  post('mode',2);time.sleep(3);ctl('hareturn');time.sleep(1);ctl('hareturn');time.sleep(3);ck('button: refused while running',ret().startswith('Not possible') and not restarted() and nxt()==OWN,ret())
  post('mode',0);until(lambda:ret().startswith('Possible'),60);ctl('hareturn');time.sleep(1);w1=ret();time.sleep(5);ck('button: first press only tells',w1.startswith('Please confirm') and len(w1)<=255 and not restarted() and nxt()==OWN,w1)
  until(lambda:ret().startswith('Possible'),70);ck('button: notice ends',ret().startswith('Possible') and not restarted(),ret())
  ctl('hareturn');time.sleep(3);ctl('hareturn');t=until(restarted,25);ck('button: second press returns to the original',t and nxt()==ORIG,(t,ctl()))
  end(p);ck('no script errors',not er,er);b.close()
e=open('sim.err').read();ck('no memory errors','ERROR' not in e and 'runtime error' not in e,e[:1500])
print(f'{len(ok)}/{len(ok)+len(bad)}');sys.exit(bool(bad))
