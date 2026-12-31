"""Invented settings area of the Venta Original Firmware for the demo: a saved Wi-Fi and a radio address.
Needs: pip install esp-idf-nvs-partition-gen"""
import struct,subprocess,sys,tempfile
from pathlib import Path
row=lambda n,b:f'{n},data,hex2bin,{b.hex()}\n';mac=bytes([2,0,0,0,0,1])
text='key,type,encoding,value\nphy,namespace,,\n'+row('cal_mac',mac)+'nvs.net80211,namespace,,\n'+row('sta.mac',mac)
name=b'Home-WiFi';text+=row('sta.ssid',struct.pack('<I',len(name))+name.ljust(32,b'\0'))+row('sta.pswd',b'demo-password'.ljust(65,b'\0'))
with tempfile.TemporaryDirectory() as t:
    t=Path(t);(t/'in.csv').write_text(text)
    subprocess.run([sys.executable,'-m','esp_idf_nvs_partition_gen','generate',str(t/'in.csv'),str(t/'out.bin'),'0x5000'],check=True,stdout=subprocess.DEVNULL)
    data=(t/'out.bin').read_bytes()
assert len(data)==0x5000
Path(sys.argv[1]).write_text('#pragma once\n#include <cstdint>\ninline constexpr uint8_t demo_nvs[]={'+','.join(map(str,data))+'};\n')
