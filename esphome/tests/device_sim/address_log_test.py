"""Fixed address and log with Chromium against the simulated device. Same folder and files as browser_test.py;
needs 192.168.77.10 and 192.168.77.20 on the loopback device. 192.168.77.30 counts as used by another device."""
import subprocess,socket,time,glob,sys,json,urllib.request,os
from playwright.sync_api import sync_playwright
exe=next(iter(glob.glob('/opt/pw-browsers/chromium-*/chrome-linux*/chrome')),None)
O='http://192.168.77.10';N='http://192.168.77.20';ok=[];bad=[]
def ck(n,c,x=''):(ok if c else bad).append(n);print('ok  ' if c else 'FAIL',n,x if not c else '',flush=True)
def start(**env):
    p=subprocess.Popen(['./sim','sim_wifi.bin','known','addr_keep.bin'],env={**os.environ,**env},stdout=subprocess.PIPE,stderr=open('sim.err','a'),text=True);p.stdout.readline();time.sleep(3);return p
def state(h):
    try:return json.load(urllib.request.urlopen(h+'/state',timeout=3))
    except OSError:return {}
if os.path.exists('addr_keep.bin'):os.remove('addr_keep.bin')
open('sim.err','w').close();p=start()
with sync_playwright() as w:
  b=w.chromium.launch(executable_path=exe,args=['--no-proxy-server']);er=[]
  c=b.new_context(locale='de-DE',viewport={'width':620,'height':900},accept_downloads=True);g=c.new_page();g.on('pageerror',lambda e:er.append(str(e)))
  def fold(i):
    if not g.locator(f'button[data-fold={i}][aria-expanded=true]').count():g.click(f'button[data-fold={i}]')
  def login():
    g.wait_for_timeout(1500)
    if not g.locator('form[action="/login"]').count():return
    g.fill('form[action="/login"] input','venta-esphome');g.click('form[action="/login"] button');g.wait_for_timeout(1200)
    if g.locator('form[action="/setup/model"] button').count():g.click('form[action="/setup/model"] button');g.wait_for_timeout(1200)
  def fill(ip,**k):
    fold('wifi');g.locator('details:has(input[name=ip]) summary').click();g.fill('input[name=ip]',ip)
    for a,v in k.items():g.fill(f'input[name={a}]',v)
    g.click('form:has(input[name=ip]) button')
  g.goto(O+'/#settings');login();fold('wifi');t=g.inner_text('#settings')
  ck('starts with the router','Automatisch vom Router (DHCP)' in t);ck('current values offered',[g.input_value(f'input[name={x}]') for x in('ip','mask','gateway','dns')]==['192.168.77.10','255.255.255.0','192.168.77.1','192.168.77.1'],[g.input_value(f'input[name={x}]') for x in('ip','mask','gateway','dns')])
  g.wait_for_timeout(1500);r=g.request
  def raw(d):
    tok=state_tok();return r.post(O+'/setup/address',form={'token':tok,**d},headers={'Origin':O}).json()
  state_tok=lambda:g.evaluate("()=>fetch('/state').then(r=>r.json()).then(s=>s.form)")
  good={'mode':'fixed','ip':'192.168.77.20','mask':'255.255.255.0','gateway':'192.168.77.1','dns':'192.168.77.1'}
  for n,d in(('empty',{'ip':''}),('text',{'ip':'abc'}),('router',{'ip':'192.168.77.1'}),('broadcast',{'ip':'192.168.77.255'}),('other net',{'ip':'10.0.0.4'}),('mask',{'mask':'255.0.255.0'}),('dns',{'dns':'0.0.0.0'}),('mode',{'mode':'x'})):ck('refused: '+n,raw({**good,**d})=={'ok':False,'m':'Please check the addresses.'})
  ck('refused: wrong network',raw({**good,'ip':'10.0.0.4','gateway':'10.0.0.1'})['m']=='This address does not fit your network.')
  q=urllib.request.Request(O+'/setup/address',b'mode=router',{'Origin':O,'Content-Type':'application/x-www-form-urlencoded'})
  try:x=json.load(urllib.request.urlopen(q))
  except urllib.error.HTTPError as e:x={'ok':False}
  ck('refused without login',not x['ok'])
  g.reload();login();fill('192.168.77.30');g.wait_for_timeout(4000);ck('address in use',any('verwendet diese Adresse bereits' in g.inner_text(x) for x in('#msg','#settings')) and state(O)['link']['ip']=='192.168.77.10')
  # accepted, page follows to the new address
  g.reload();login();fill('192.168.77.20');g.wait_for_url(N+'/**',timeout=15000);g.wait_for_timeout(2000)
  ck('page follows',g.url.startswith(N));ck('asks without login','Die neue Adresse funktioniert' in g.inner_text('#notice'));ck('still signed in',not g.locator('form[action="/login"]').count() and g.locator('button[data-fold=wifi]').count()==1);ck('one-time value gone','once' not in g.url);z=state(N);ck('trial, not saved',z['address_trial'] and not z['address_fixed'])
  g.screenshot(path='addr_trial.png');g.click('[data-k=keep_address]');g.wait_for_timeout(1500);z=state(N);ck('kept',z['address_fixed'] and not z['address_trial'] and z['address_result']=='Kept');ck('question gone','neue Adresse' not in g.inner_text('#notice'))
  g.reload();login();fold('wifi');ck('shown as fixed','Feste Adresse' in g.inner_text('#settings'));g.locator('details:has(input[name=ip])').scroll_into_view_if_needed();g.screenshot(path='addr_set.png')
  # log
  fold('log');g.wait_for_timeout(3000);t=g.inner_text('#log');ck('log has own lines',all(x in t for x in('venta: Mode: Off','venta: Address: 192.168.77.20 (fixed)','venta: Model: AH510 confirmed')),t);ck('no details at first','sensor: State' not in t)
  ck('no secrets','venta-esphome' not in t and 'password' not in t.lower())
  g.click('[data-k=log_level][data-v="5"]');deadline=time.time()+45
  while 'sensor: State' not in g.inner_text('#log') and time.time()<deadline:g.wait_for_timeout(1000)
  ck('details on request','sensor: State' in g.inner_text('#log'));g.locator('#log').scroll_into_view_if_needed();g.screenshot(path='log.png')
  g.click('[data-k=log_level][data-v="1"]');g.wait_for_timeout(1500);ck('errors only','Noch keine Einträge' in g.inner_text('#log'),g.inner_text('#log'))
  g.click('[data-k=log_level][data-v="3"]');g.wait_for_timeout(1500);ck('lines are back','venta: Mode: Off' in g.inner_text('#log') and 'sensor: State' not in g.inner_text('#log'))
  with g.expect_download() as d:g.click('[data-savelog]')
  f=open(d.value.path()).read();ck('download',d.value.suggested_filename=='venta-log.txt' and '[I] venta: Mode: Off' in f)
  try:urllib.request.urlopen(N+'/setup/log');x=200
  except urllib.error.HTTPError as e:x=e.code
  ck('log needs login',x==403)
  # restart: saved address is used again without a question
  time.sleep(22);ck('stored',state(N)['kept']=='Saved',state(N).get('kept'));p.kill();p.wait();p=start();time.sleep(3);z=state(N);ck('after restart',z.get('link',{}).get('ip')=='192.168.77.20' and z['address_fixed'] and not z['address_trial'],z.get('link'))
  # saved address really taken by another device: router address, and the page says which one is saved
  p.kill();p.wait();p=start(SIM_TAKEN='192.168.77.20');time.sleep(3);z=state(O);ck('taken after restart',z.get('link',{}).get('ip')=='192.168.77.10' and z['address_fixed'] and z['address_result']=='Taken' and z['address_saved']=='192.168.77.20',z.get('link'))
  g.goto(O+'/#settings');login();fold('wifi');t=g.inner_text('#settings');ck('saved address shown','192.168.77.20 · nicht benutzt' in t and 'Automatisch vom Router (DHCP)' in t);fold('log');g.wait_for_timeout(3000);ck('log names the other device','192.168.77.20 already used by another device (02:00:00:00:00:09)' in g.inner_text('#log'))
  p.kill();p.wait();p=start();time.sleep(3);ck('own echo is no other device',state(N).get('link',{}).get('ip')=='192.168.77.20')
  g.goto(N+'/#settings');login();fold('wifi');g.locator('form:has(input[value=router]) button').click();g.wait_for_timeout(3000);z=state(O);ck('back to the router',z['link']['ip']=='192.168.77.10' and not z['address_fixed'])
  # not confirmed: returns by itself
  g.goto(O+'/#settings');login();fill('192.168.77.20');g.wait_for_url(N+'/**',timeout=15000);t0=time.time()
  while state(O).get('link',{}).get('ip')!='192.168.77.10' and time.time()-t0<140:time.sleep(2)
  ck('returns after 2 minutes',100<time.time()-t0<130,time.time()-t0);z=state(O);ck('nothing saved',not z['address_fixed'] and z['address_result']=='NoAnswer')
  g.goto(O+'/#settings');login();fold('wifi');ck('reason shown','nicht bestätigt' in g.inner_text('#settings'))
  W=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../web/b136/lang/')
  for l in('de','es','fr','it','pl','pt','ro','ru','tr','uk'):
    g.select_option('#lang',l);g.wait_for_timeout(900);want=json.load(open(W+l+'.json'));wrong=[k for k,v in want.items() if g.evaluate('k=>t(k)',k)!=v];ck('all texts '+l,not wrong,wrong[:3])
  g.select_option('#lang','en');g.wait_for_timeout(900);ck('names in English',g.evaluate("t('The original firmware is protected.')")=='The Venta Original Firmware is protected.')
  g.set_viewport_size({'width':360,'height':800})
  for l in('de','en','es','fr','it','pl','pt','ro','ru','tr','uk'):
    g.select_option('#lang',l);g.wait_for_timeout(700);fold('log');ck('width '+l,g.evaluate('document.documentElement.scrollWidth')<=360)
  h={'Origin':O,'Content-Type':'application/x-www-form-urlencoded'}
  for n,v in(('empty',b''),('wrong',b'once='+b'0'*64)):
    x=json.load(urllib.request.urlopen(urllib.request.Request(O+'/moved',v or b'x=1',h)));ck('no entry with '+n,x['ok'] is False)
  ck('no script errors',not er,er);b.close()
p.kill();e=open('sim.err').read();ck('no memory errors','ERROR' not in e and 'runtime error' not in e,e[:1500])
print(f'{len(ok)}/{len(ok)+len(bad)}');sys.exit(bool(bad))
