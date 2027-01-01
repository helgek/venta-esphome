"""Makes the two memory images for the simulator from a complete backup of your own AH510 (4 MB).
Usage: make_flash.py <original-recovery.bin> <folder>
sim_wifi.bin and sim_none.bin contain your Venta Original Firmware but invented settings, with and without a saved
Wi-Fi. Keep them private all the same. Needs: pip install esp-idf-nvs-partition-gen"""
import struct,subprocess,sys,tempfile
from pathlib import Path
src,out=Path(sys.argv[1]),Path(sys.argv[2]);f=src.read_bytes();assert len(f)==0x400000 and f[0x10000]==0xe9,'not a complete backup'
blob=lambda n,b:f'{n},data,hex2bin,{b.hex()}\n';mac=bytes([2,0,0,0,0,1])
head='key,type,encoding,value\nphy,namespace,,\n'+blob('cal_mac',mac)+'nvs.net80211,namespace,,\n'+blob('sta.mac',mac)
for name,ssid,key in(('sim_wifi','goodnet','geheimes-wlan'),('sim_none','','')):
    with tempfile.TemporaryDirectory() as t:
        t=Path(t);(t/'c.csv').write_text(head+blob('sta.ssid',struct.pack('<I',len(ssid))+ssid.encode().ljust(32,b'\0'))+blob('sta.pswd',key.encode().ljust(65,b'\0')))
        subprocess.run([sys.executable,'-m','esp_idf_nvs_partition_gen','generate',str(t/'c.csv'),str(t/'n.bin'),'0x5000'],check=True,stdout=subprocess.DEVNULL)
        (out/f'{name}.bin').write_bytes(f[:0x9000]+(t/'n.bin').read_bytes()+f[0xe000:0x1f0000]+b'\xff'*0x1e0000+f[0x3d0000:])
print('sim_wifi.bin and sim_none.bin written')
