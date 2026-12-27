#!/usr/bin/env python3
"""Runs the diagnostic firmware on a PC with invented memory layouts and reads what it hands out.
Usage: test_diagnostic.py <sim> <page.html>. Needs its own network name space with 4.3.2.1 (see run.sh)."""
import hashlib,http.client,io,json,os,struct,subprocess,sys,tempfile,zipfile,zlib
SIM,PAGE=sys.argv[1:3];SECRET=b'my-home-wifi-password';LEFT=b'left-behind-secret'
bad=0
def check(name,ok):
    global bad;bad+=not ok;print('ok  ' if ok else 'FAIL',name,flush=True)
def app(version,size=70000):
    d=struct.pack('<III',0xabcd5432,0,0)+bytes(4)+version.encode().ljust(32,b'\0')+b'factory-program'.ljust(32,b'\0')+b'10:00:00'.ljust(16,b'\0')+b'Jan 1 2020'.ljust(16,b'\0')+b'v3.3.5'.ljust(32,b'\0')+bytes(112)
    seg=(d+bytes(i*7&255 for i in range(size)))[:size&~3]
    h=bytes([0xe9,1,2,0x20])+bytes(19)+b'\1'+struct.pack('<II',0x3f400020,len(seg))+seg
    h+=bytes((-len(h)-1)%16+1);return h+hashlib.sha256(h).digest()
def flash(mb,parts,selected=(),fill={}):
    f=bytearray(b'\xff'*(mb<<20));f[0x1000:0x1000+300]=b'\xe9'+b'b'*299
    for i,(label,t,s,a,n) in enumerate(parts):f[0x8000+32*i:0x8020+32*i]=struct.pack('<BBBBII16sI',0xaa,0x50,t,s,a,n,label.encode(),0)
    sel=[p for p in parts if p[1:3]==(1,0)]
    for i,seq in enumerate(selected):
        q=struct.pack('<I',seq);f[sel[0][3]+i*4096:sel[0][3]+i*4096+32]=q+b'\xff'*24+struct.pack('<I',zlib.crc32(q,0xffffffff))
    for a,d in fill.items():f[a:a+len(d)]=d
    return bytes(f)
class Run:
    def __init__(s,data,run,**env):
        s.t=tempfile.NamedTemporaryFile();s.t.write(data);s.t.flush()
        s.p=subprocess.Popen([SIM,s.t.name,hex(run),PAGE],stdout=subprocess.PIPE,text=True,env={**os.environ,**env});s.first=s.p.stdout.readline().strip()
        if 'SIM_UPTIME' not in env:assert s.p.stdout.readline()=='ready\n'
    def ask(s,method,path,body=None,**h):
        c=http.client.HTTPConnection('4.3.2.1',timeout=40)
        c.request(method,path,body,{'Host':'4.3.2.1',**({'Origin':'http://4.3.2.1','Content-Type':'application/x-www-form-urlencoded'} if method=='POST' else {}),**h});r=c.getresponse();return r,r.read()
    def backup(s,kind,model='AH%2F550+x%3Cb%3E'):
        r,b=s.ask('POST','/backup/'+kind,'model='+model);z=zipfile.ZipFile(io.BytesIO(b));assert z.testzip() is None
        assert z.namelist()==['firmware.bin','manifest.json','report.md','checksums.sha256'],z.namelist()
        assert f'venta-backup-{kind}.zip' in r.getheader('Content-Disposition')
        f=z.read('firmware.bin');h=hashlib.sha256(f).hexdigest();m=json.loads(z.read('manifest.json'))
        assert z.read('checksums.sha256').decode()==h+'  firmware.bin\n' and m['sha256']==h and m['schema']=='venta-diagnostic-v1'
        return f,m,z.read('report.md').decode()
    def end(s):
        s.p.kill();s.p.wait();s.t.close()
AH=[('nvs',1,2,0x9000,0x5000),('otadata',1,0,0xe000,0x2000),('app0',0,16,0x10000,0x1e0000),('app1',0,17,0x1f0000,0x1e0000),('eeprom',1,0x82,0x3d0000,0x8000),('spiffs',1,0x82,0x3d8000,0x28000)]
def secrets(parts):return {p[3]+100:SECRET for p in parts if p[1]!=0 and p[1:3]!=(1,0)}
A,B,C=app('1.0.0.6'),app('diagnostic',90000),app('0.9 old',50000)

# 1. The AH510 layout, original in the first slot, this firmware in the second one.
data=flash(4,AH,(1,2),{**secrets(AH),0x10000:A,0x1f0000:B,0x10000+len(A)+8192:LEFT,0x3cc000:LEFT});r=Run(data,0x1f0000)
check('AH510 layout: way back selected before anything else',r.first=='next=0x10000 writes=1')
s=json.loads(r.ask('GET','/state')[1]);check('state',s['way_back'] and s['ah510'] and s['minutes']==30 and s['flash_mb']==4)
f,m,t=r.backup('without-wifi')
check('without Wi-Fi data: no settings, no left-over data',SECRET not in f and LEFT not in f and len(f)==len(data))
check('without Wi-Fi data: program, boot loader, table and selection complete',f[0x10000:0x10000+len(A)]==A and f[0x1000:0x9000]==data[0x1000:0x9000] and f[0xe000:0x10000]==data[0xe000:0x10000])
check('without Wi-Fi data: own program left out',f[0x1f0000:0x3d0000]==b'\xff'*0x1e0000)
check('manifest',not m['contains_wifi_data'] and [p['copied'] for p in m['partitions']]==[False,True,True,False,False,False] and [p['original'] for p in m['partitions']]==[False,False,True,False,False,False])
check('report',all(x in t for x in ('Model on the label: AH/550 x?b?','Memory layout: same as AH510','Way back to the Venta Original Firmware: available','1.0.0.6','v3.3.5')))
mac=t.split('First half of the MAC address: ')[1].split('\n')[0];check('report: only half of the MAC address',len(mac)==8)
f,m,_=r.backup('with-wifi');check('with Wi-Fi data: identical copy',f==data and m['contains_wifi_data'] and all(p['copied'] for p in m['partitions']))
x,b=r.ask('POST','/report','model=AH550');check('report alone',b'AH550' in b and 'venta-technical-report.md' in x.getheader('Content-Disposition'))
check('foreign page refused',r.ask('POST','/return','',Origin='http://evil.example')[0].status==403 and r.ask('POST','/backup/with-wifi','',Origin='null')[0].status==403 and r.ask('POST','/return','',Host='evil.example')[0].status==403)
check('downloads are not reachable by a link',r.ask('GET','/backup/with-wifi')[0].status==302)
check('sign-in window and unknown names',r.ask('GET','/hotspot-detect.html',Host='captive.apple.com')[0].getheader('Location')=='http://4.3.2.1/open' and r.ask('GET','/x',Host='venta')[0].getheader('Location')=='http://4.3.2.1/')
check('return',r.ask('POST','/return','')[0].status==200 and r.p.stdout.readline()=='restart\n' and r.p.wait()==0);r.end()

# 2. 8 MB, factory program, three slots, original behind 4 MB, unknown area.
P=[('nvs',1,2,0x9000,0x4000),('otadata',1,0,0xd000,0x2000),('phy',1,1,0xf000,0x1000),('factory',0,0,0x10000,0x100000),('one',0,16,0x110000,0x200000),('two',0,17,0x310000,0x200000),('three',0,18,0x510000,0x200000),('own',0x40,0,0x710000,0x10000),('fs',1,0x83,0x720000,0xe0000)]
data=flash(8,P,(6,7),{**secrets(P),0x10000:C,0x110000:B,0x510000:A});r=Run(data,0x110000)
check('8 MB: original behind 4 MB found by the older selection',r.first=='next=0x510000 writes=1')
f,m,t=r.backup('without-wifi');check('8 MB: only programs',SECRET not in f and f[0x510000:0x510000+len(A)]==A and f[0x10000:0x10000+len(C)]==C and [p['label'] for p in m['partitions'] if p['copied']]==['otadata','factory','three'] and 'different from AH510' in t)
r.end()
# 3. First update after the factory program: there is no older selection.
r=Run(flash(8,P,(1,),{0x10000:A,0x110000:B}),0x110000);check('factory program is the way back',r.first=='next=0x10000 writes=1');r.end()
# 4. The original is damaged or missing: stay, but hand out everything.
r=Run(flash(4,AH,(1,2),{**secrets(AH),0x1f0000:B}),0x1f0000);s=json.loads(r.ask('GET','/state')[1])
check('no original: nothing selected, stays',r.first=='next=0x1f0000 writes=0' and not s['way_back'] and r.ask('POST','/return','')[0].status==409)
f,m,t=r.backup('without-wifi');check('no original: still no settings',SECRET not in f and 'Way back to the Venta Original Firmware: not available' in t);r.end()
r=Run(flash(4,AH,(1,2),{0x10000:A,0x1f0000:B}),0x1f0000,SIM_UPTIME='1801');out=r.p.stdout.read();check('returns by itself after 30 minutes','restart' in out);r.end()
if len(sys.argv)>3: # a real memory copy of the owner, never part of the repository
    d=bytearray(open(sys.argv[3],'rb').read());d[0x1f0000:0x1f0000+len(B)]=B
    for i,seq in enumerate((1,2)):q=struct.pack('<I',seq);d[0xe000+i*4096:0xe020+i*4096]=q+b'\xff'*24+struct.pack('<I',zlib.crc32(q,0xffffffff))
    r=Run(bytes(d),0x1f0000);check('real copy: way back',r.first=='next=0x10000 writes=1');f,m,t=r.backup('without-wifi')
    check('real copy: settings left out',f[0x9000:0xe000]==b'\xff'*0x5000 and f[0x3d0000:]==b'\xff'*0x30000 and 'same as AH510' in t and 'Recognised: Venta Original Firmware 1.0.0.6' in t);r.end()
print('failed:',bad);sys.exit(bool(bad))
