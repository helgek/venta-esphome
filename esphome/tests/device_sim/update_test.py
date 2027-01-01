"""Updates and operation without the Venta Original Firmware. Simulation only: no transfer, no real memory chip.
Same folder and files as browser_test.py. Arguments: names of single parts."""
import subprocess,socket,time,sys,json,urllib.request,urllib.parse,os,re
O='http://192.168.77.10';ok=[];bad=[];APP0,APP1=0x10000,0x1f0000;SIZE=1300000
SW,CRASH,POWER=3,4,1 # esp_reset_reason
def ck(n,c,x=''):(ok if c else bad).append(n);print('ok  ' if c else 'FAIL',n,x if not c else '',flush=True)
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while(k:=s.recv(9999)):b+=k
    return b.decode()
def val(n):return re.search(rf'\b{n}=(\S+)',ctl()).group(1)
def nxt():return int(val('next'))
def until(f,s=90):
    t=time.time()
    while time.time()-t<s:
        try:
            if f():return True
        except Exception:pass
        time.sleep(.3)
    return False
P=None
def start(mode='known',why=POWER,build=7,run=APP1,sel=None,other=1):
    global P
    e=dict(os.environ,SIM_RESET=str(why),SIM_BUILD=str(build),SIM_RUN=str(run),SIM_NEXT=str(sel or run),SIM_RTC='u_rtc.bin',SIM_OTHER=str(other))
    P=subprocess.Popen(['./sim','sim_wifi.bin',mode,'u_keep.bin'],stdout=subprocess.PIPE,stderr=open('sim.err','a'),text=True,env=e);P.first=P.stdout.readline()
def up():return until(lambda:'sta=1' in ctl() and state()['humidity'],20)
def end():P.kill();P.wait()
def state():return json.load(urllib.request.urlopen(O+'/state',timeout=5))
J=None
def req(path,**d):
    r=urllib.request.urlopen(urllib.request.Request(O+path,urllib.parse.urlencode(d).encode(),{'Origin':O,'Content-Type':'application/x-www-form-urlencoded','Cookie':J or ''}),timeout=20);return r
def login():
    global J
    J=None;r=req('/login',password='venta-esphome');J=(r.headers.get('Set-Cookie') or '').split(';')[0];return bool(J)
def full():return json.load(urllib.request.urlopen(urllib.request.Request(O+'/state',headers={'Cookie':J}),timeout=5))
def setup(path,**d):return json.load(req(path,token=full()['form'],**d))
def fresh():
    for f in('u_keep.bin','u_rtc.bin'):
        if os.path.exists(f):os.remove(f)
def update(size=SIZE):ctl(f'update={size}');until(lambda:val('update') in('begun','refused'),12);return val('update')
def prepared():
    """Known device, model confirmed, permanent operation on, overwriting allowed."""
    fresh();start();up();login();setup('/setup/model',model='AH510');until(lambda:not state()['confirm_model'],5)
    setup('/setup/stay',value=2,accept='lasting');ck('permanent operation',until(lambda:state()['stay_state']=='On'))
    r=setup('/setup/overwrite',value=2,accept='without-backup',password='venta-esphome');ck('overwriting allowed',r['ok'],r)
def gates():
    fresh();start();up();ck('update function present',state()['updates'] and not state()['alone']);ck('refused: model open',update()=='refused')
    login();setup('/setup/model',model='AH510');until(lambda:not state()['confirm_model'],5);ck('refused: protected',update()=='refused' and 'protected' in log())
    setup('/setup/overwrite',value=2,accept='without-backup',password='venta-esphome');ck('refused: not permanent',update()=='refused' and 'permanent operation' in log())
    ck('original still selected',nxt()==APP0)
    setup('/setup/stay',value=2,accept='lasting');until(lambda:state()['stay_state']=='On')
    ck('refused: too large',update(0x1dc001)=='refused');ck('refused: unknown size',update(0)=='refused')
    setup('/setup/overwrite',value=0);ck('refused after protecting again',update()=='refused')
    s=state();ck('nothing changed',not s['alone'] and s['can_return'] and nxt()==APP1);end()
    for m in('unknown','layout','damaged'):
        fresh();start(m);until(lambda:'ap=' in ctl(),10);time.sleep(3);ck(f'refused: {m}',update()=='refused');ck(f'{m}: controls locked',state()['identity']=='unknown' and val('pins')=='0');end()
def log():return ' '.join(l[3] for l in json.load(urllib.request.urlopen(urllib.request.Request(O+'/setup/log?after=0',headers={'Cookie':J}),timeout=5))['lines'])
def control(k,v):return json.load(urllib.request.urlopen(urllib.request.Request(O+'/control',urllib.parse.urlencode({'k':k,'v':v}).encode(),{'Origin':O,'Content-Type':'application/x-www-form-urlencoded'}),timeout=8))
def first():
    prepared();control('mode',1);ck('fan runs',until(lambda:val('stage')!='0',20))
    ck('first update accepted',update()=='begun',log()[-300:]);ck('fan stopped before',val('stage')=='0')
    ck('own version selected at once',nxt()==APP1,nxt());ck('page shows that the original is gone',until(lambda:state()['alone'] and not state()['can_return'],3),state())
    ck('only one at a time',update()=='refused')
    ctl('updateend=0');ck('failed transfer: goes on',until(lambda:val('update')=='failed',5) and state()['stay_state']=='On' and nxt()==APP1)
    r=setup('/setup/overwrite',value=0);ck('protection is over',not r['ok'],r)
    ck('controls still work',until(lambda:control('mode',1) and val('stage')!='0',20));control('mode',0);until(lambda:val('stage')=='0',15);end()
    start('gone',why=POWER);ck('power failure in the middle: same version starts',up() and state()['alone'] and nxt()==APP1);ck('settings kept',not state()['confirm_model'] and state()['overwrite']==2)
    ck('controls work',until(lambda:control('mode',1) and val('stage')!='0',20));control('mode',0);until(lambda:val('stage')=='0',15)
    ck('second attempt',update()=='begun');ctl('updateend=1');ck('restart into the new version',until(lambda:val('restart')=='1',5) and nxt()==APP0);end()
    new()
def new():
    # Build 8 runs from the first slot for the first time.
    start('unknown',why=SW,build=8,run=APP0);ck('new version starts',up() and state()['alone']);ck('previous version is the safety net',nxt()==APP1,nxt())
    ck('settings kept in the second slot',not state()['confirm_model']);ck('being checked',state()['stay_state']=='Checking')
    ck('healthy: selects itself',until(lambda:nxt()==APP0 and state()['stay_state']=='On'));login()
    r=setup('/setup/stay',value=0);ck('no way back to 30 minutes',not r['ok'],r)
    r=setup('/setup/restart');ck('restart possible',r['ok'],r);until(lambda:val('restart')=='1',5);end()
    start('unknown',why=SW,build=8,run=APP0);ck('proven version selects nothing',up() and nxt()==APP0 and ' writes=0' in ctl(),ctl()[:80]);ck('ready for the next update',update()=='begun');end()
def crash():
    prepared();update();ctl('updateend=1');until(lambda:val('restart')=='1',5);end()
    for n in(1,2):
        start('unknown',why=CRASH if n>1 else SW,build=8,run=APP0);time.sleep(1.5);ck(f'crash {n}: still the new version',val('restart')=='0');end()
    for n in(3,4):
        start('unknown',why=CRASH,build=8,run=APP0);time.sleep(1)
        if val('restart')=='1':break
        end()
    ck('back to the previous version after three crashes',val('restart')=='1' and nxt()==APP1,n);end()
    start('unknown',why=SW,build=7,run=APP1);ck('previous version runs',up() and state()['alone']);ck('and proves itself again',until(lambda:nxt()==APP1 and state()['stay_state']=='On'));end()
    for n in range(4):start('unknown',why=CRASH,build=7,run=APP1,other=0);time.sleep(1);r=val('restart');end();ck(f'no other version: crash {n+1} goes on',r=='0')
def power():
    prepared();update();ctl('updateend=1');until(lambda:val('restart')=='1',5);end()
    start('unknown',why=SW,build=8,run=APP0);up();until(lambda:nxt()==APP0);until(lambda:'panel=2' in ctl() or 'panel=3' in ctl(),10)
    ctl('key=23');ck('Power held: previous version',until(lambda:val('restart')=='1',16) and nxt()==APP1,ctl()[:200]);end()
    start('unknown',why=POWER,build=8,run=APP0,other=0);up();ctl('key=23');time.sleep(13);ctl('key=0');ck('no previous version: stays',val('restart')=='0' and nxt()==APP0 and state()['alone']);end()
def erase():
    prepared();update();ctl('updateend=1');until(lambda:val('restart')=='1',5);end()
    start('unknown',why=SW,build=8,run=APP0);up();until(lambda:nxt()==APP0);login();r=setup('/setup/erase',accept='erase');ck('erased',r['ok'],r);end()
    start('unknown',build=8,run=APP0);ck('still knows that the original is gone',up() and state()['alone'] and state()['overwrite']==2 and state()['confirm_model']);end()
    start('gone',build=7,run=APP1);ck('same from the second slot',up() and state()['alone'] and val('stay')!='Trial');login();setup('/setup/model',model='AH510')
    ck('label confirmed again',until(lambda:not state()['confirm_model'],5));t=urllib.request.urlopen(urllib.request.Request(O+'/setup/report',urllib.parse.urlencode({'token':full()['form'],'consent':'yes'}).encode(),{'Origin':O,'Cookie':J,'Content-Type':'application/x-www-form-urlencoded'}),timeout=9).read().decode()
    ck('report says so','replaced by updates' in t and 'same as AH510' in t,t[:900]);r=req('/setup/recovery-reset',token=full()['form'],consent='yes');ck('no backup of an original that is gone','zip' not in r.headers['Content-Type']);end()
def send(data,token=None,attest='assembled-filled-stopped',part=None):
    """Uploads a backup; part: closes the connection after so many bytes."""
    h=f'POST /setup/original-restore HTTP/1.1\r\nHost: 192.168.77.10\r\nOrigin: {O}\r\nCookie: {J or ""}\r\nX-Token: {full()["form"] if token is None else token}\r\nX-Attestation: {attest}\r\nContent-Length: {len(data)}\r\n\r\n'
    s=socket.create_connection(('192.168.77.10',80));s.settimeout(60);s.sendall(h.encode()+data[:part]);b=b''
    if part is not None:s.shutdown(socket.SHUT_WR)
    try:
        while(k:=s.recv(9999)):b+=k
    except OSError:pass
    s.close();return json.loads(b.split(b'\r\n\r\n',1)[1]) if b'{' in b else {'ok':False,'m':''}
def writes():return int(val('slotwrites'))
def gone():
    """Model confirmed, the Venta Original Firmware replaced, this firmware runs from the second slot."""
    prepared();update();ctl('updateend=0');until(lambda:val('update')=='failed',5);end()
    start('gone');up();login();until(lambda:state()['stay_state']=='On' and state()['can_restart'])
def restore():
    import io,zipfile
    raw=open('sim_wifi.bin','rb').read();z=io.BytesIO();q=zipfile.ZipFile(z,'w');q.writestr('original-recovery.bin',raw);q.writestr('manifest.json','{}');q.close();z=z.getvalue()
    gone();s=state();ck('ready for the backup',s['restore']=='ready' and s['alone']);ck('original is not there','original=0' in ctl('original'))
    control('mode',1);until(lambda:val('stage')!='0',20);ck('refused: fan runs',not send(raw)['ok']);control('mode',0);until(lambda:val('stage')=='0',15);until(lambda:full()['form'],3);time.sleep(5)
    ck('refused: wrong token',not send(raw,token='x')['ok']);ck('refused: not confirmed',not send(raw,attest='')['ok'])
    ck('refused: program only','only the program' in send(raw[0x10000:0x150000])['m']);other=bytearray(raw);other[0x10000+200]^=1;r=send(bytes(other));ck('refused: other version','1.0.0.6' in r['m'],r)
    ck('nothing changed so far',writes()==0 and nxt()==APP1 and not state()['updating'],ctl())
    r=send(raw,part=0x120000);ck('interrupted: this version stays',not r['ok'] and until(lambda:not state()['updating'],30) and nxt()==APP1 and writes()>0,(r,ctl()))
    bad=bytearray(raw);bad[0x90000]^=1;r=send(bytes(bad));ck('changed file: refused at the end',not r['ok'] and nxt()==APP1,r)
    dz=bytearray(z);dz[0x90000]^=1;r=send(bytes(dz));ck('damaged ZIP: refused','damaged' in r['m'] and nxt()==APP1,r)
    ck('controls still work',until(lambda:control('mode',1) and val('stage')!='0',20));control('mode',0);until(lambda:val('stage')=='0',15);time.sleep(5)
    r=send(z);ck('restored from the ZIP',r['ok'],r);ck('restart into the original',until(lambda:val('restart')=='1',8) and nxt()==APP0,ctl());ck('first slot exactly as delivered','original=1' in ctl('original'));ck('no update any more',update()=='refused');end()
    start('known');ck('installed again later: original recognised',up() and not state()['alone'] and state()['can_return'] and state()['identity']=='known',state())
    ck('protected and on trial again',state()['overwrite']==0 and state()['stay_state']=='Trial' and not state()['confirm_model'],state());end()
def cut():
    """Power failure at the first and at later write steps."""
    raw=open('sim_wifi.bin','rb').read();gone();time.sleep(8)
    for n in(0,1,200):
        before=writes();ctl(f'cut={n}')
        try:send(raw)
        except Exception:pass
        ck(f'power cut at step {n}',before==0 and until(lambda:P.poll()==9,20),P.poll());start('gone');ck('same version starts and can try again',up() and login() and nxt()==APP1 and state()['restore']=='ready' and until(lambda:state()['can_restart'],90),state());time.sleep(8)
    r=send(raw);ck('another attempt works',r['ok'] and until(lambda:nxt()==APP0,5) and 'original=1' in ctl('original'),r);end()
def move():
    prepared();update();ctl('updateend=1');until(lambda:val('restart')=='1',5);end()
    start('unknown',why=SW,build=8,run=APP0);up();login();until(lambda:state()['stay_state']=='On' and state()['can_restart']);raw=open('sim_wifi.bin','rb').read()
    ck('has to move first',state()['restore']=='prepare');ck('restore refused in the first slot',not send(raw)['ok'] and writes()==0)
    r=setup('/setup/restore-prepare');ck('moved',r['ok'],r);ck('restarts from the second slot',until(lambda:val('restart')=='1',8) and nxt()==APP1);end()
    start('unknown',why=SW,build=8,run=APP1);ck('same version, settings kept',up() and state()['alone'] and state()['restore']=='ready' and not state()['confirm_model'],state());login();r=setup('/setup/restore-prepare');ck('no second move',not r['ok']);end()
parts=dict(restore=restore,cut=cut,move=move,gates=gates,first=first,crash=crash,power=power,erase=erase)
open('sim.err','w').close()
try:
    for n in sys.argv[1:] or parts:print('--',n);parts[n]()
finally:
    if P:P.kill()
e=open('sim.err').read();ck('no memory errors','ERROR' not in e and 'Aborted' not in e,e[:500])
print(f'{len(ok)}/{len(ok)+len(bad)}',bad);sys.exit(bool(bad))
