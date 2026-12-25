"""Wi-Fi takeover against images from Espressif's own NVS generator. Invented credentials only."""
import struct,subprocess,sys,tempfile
from pathlib import Path
exe=sys.argv[1]
def blob(n,b):return f'{n},data,hex2bin,{b.hex()}\n'
def ssid(s,n=None):b=s.encode();return struct.pack('<I',len(b) if n is None else n)+b.ljust(32,b'\0')
def pw(s):return s.encode().ljust(65,b'\0')
HEAD='key,type,encoding,value\n';FILL='other,namespace,,\n'+''.join(f'k{i},data,string,{"x"*200}\n' for i in range(14))
NS='nvs.net80211,namespace,,\n'
C={'plain':(HEAD+NS+blob('sta.ssid',ssid('Testnetz'))+blob('sta.pswd',pw('geheim-123')),1,'Testnetz','geheim-123'),
'other data first, second page':(HEAD+FILL+NS+'opmode,data,u8,1\n'+blob('sta.ssid',ssid('Café Netz 5'))+blob('sta.pswd',pw('p'*63)),1,'Café Netz 5','p'*63),
'longest name, 64 digit key':(HEAD+NS+blob('sta.ssid',ssid('S'*32))+blob('sta.pswd',pw('a1'*32)),1,'S'*32,'a1'*32),
'open network':(HEAD+NS+blob('sta.ssid',ssid('Offen'))+blob('sta.pswd',pw('')),1,'Offen',''),
'never set up':(HEAD+NS+blob('sta.ssid',ssid(''))+blob('sta.pswd',pw('')),2),
'placeholder before first setup':(HEAD+NS+blob('sta.ssid',b'\xff'*36)+blob('sta.pswd',b'\xff'*65),2),
'no Wi-Fi area':(HEAD+FILL,2),
'same key in another area':(HEAD+'other,namespace,,\n'+blob('sta.ssid',ssid('Falsch'))+blob('sta.pswd',pw('falsch-123')),2),
'hotspot name only':(HEAD+NS+blob('ap.ssid',ssid('Venta')),2),
'length too large':(HEAD+NS+blob('sta.ssid',ssid('X',99))+blob('sta.pswd',pw('geheim-123')),4),
'password entry missing':(HEAD+NS+blob('sta.ssid',ssid('Testnetz')),4),
'password too short':(HEAD+NS+blob('sta.ssid',ssid('Testnetz'))+blob('sta.pswd',pw('kurz')),4)}
with tempfile.TemporaryDirectory() as t:
  t=Path(t);subprocess.run([exe],check=True)
  def run(name,img,exp):
    p=t/'i.bin';p.write_bytes(img);r=subprocess.run([exe,str(p),*map(str,exp)]);assert r.returncode==0,(name,r.returncode);print('ok',name)
  made={}
  for name,(csv,*exp) in C.items():
    (t/'c.csv').write_text(csv);subprocess.run([sys.executable,'-m','esp_idf_nvs_partition_gen','generate',str(t/'c.csv'),str(t/'o.bin'),'0x5000'],check=True,stdout=subprocess.DEVNULL)
    made[name]=(t/'o.bin').read_bytes();run(name,made[name],exp)
  # Old value left behind after a Wi-Fi change: erased entries are ignored, the newer page wins.
  a=bytearray(made['plain']);import zlib
  (t/'c.csv').write_text(HEAD+NS+blob('sta.ssid',ssid('Neues Netz'))+blob('sta.pswd',pw('neu-geheim')));subprocess.run([sys.executable,'-m','esp_idf_nvs_partition_gen','generate',str(t/'c.csv'),str(t/'o.bin'),'0x5000'],check=True,stdout=subprocess.DEVNULL)
  b=bytearray((t/'o.bin').read_bytes()[:4096]);struct.pack_into('<I',b,4,7);struct.pack_into('<I',b,28,zlib.crc32(bytes(b[4:28]),0xffffffff))
  run('changed Wi-Fi, newer page later',bytes(a[:4096])+bytes(b)+bytes(a[8192:]),(1,'Neues Netz','neu-geheim','older'))
  run('changed Wi-Fi, newer page first',bytes(b)+bytes(a[:4096])+bytes(a[8192:]),(1,'Neues Netz','neu-geheim','older'))
