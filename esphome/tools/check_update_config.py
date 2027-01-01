"""Checks that the configuration from the installation page works in ESPHome, with the given checkout as "main".
Usage inside the ESPHome container: check_update_config.py <checkout>. Generates the sources, compiles nothing."""
import os,subprocess,sys,tempfile
from pathlib import Path
repo=Path(sys.argv[1]);URL='https://github.com/helgek/venta-esphome'
text=(repo/'site/esphome.yaml').read_text()
for a,b in(('@NAME@','venta-ah510-000001'),('@IP@','192.168.0.20'),('@PASSWORD@','0123456789abcdef')):assert text.count(a)==1;text=text.replace(a,b)
def git(*a,cwd=None):subprocess.run(['git',*a],cwd=cwd,check=True,capture_output=True)
with tempfile.TemporaryDirectory() as t:
    t=Path(t);src=t/'src';git('init','-q','-b','main',str(src))
    for d in('esphome',):subprocess.run(['cp','-r',str(repo/d),str(src/d)],check=True)
    git('add','-A',cwd=src);git('-c','user.name=check','-c','user.email=check@example.invalid','commit','-qm','check',cwd=src)
    env={**os.environ,'GIT_CONFIG_COUNT':'3','GIT_CONFIG_KEY_0':f'url.{src}/.git.insteadOf','GIT_CONFIG_VALUE_0':URL+'.git','GIT_CONFIG_KEY_1':f'url.{src}/.git.insteadOf','GIT_CONFIG_VALUE_1':URL,'GIT_CONFIG_KEY_2':'safe.directory','GIT_CONFIG_VALUE_2':'*'}
    y=t/'user/venta.yaml';y.parent.mkdir();y.write_text(text)
    r=subprocess.run(['esphome','compile','--only-generate',str(y)],env=env,capture_output=True,text=True)
    if r.returncode:sys.exit(r.stdout[-3000:]+r.stderr[-3000:])
    b=y.parent/'.esphome/build/venta-ah510-000001/src/esphome/components'
    assert 'VENTA_B139_GUARDED_UPDATE' in (b/'ota/ota_backend_esp_idf.cpp').read_text()
    p=(b/'esp32/preferences.cpp').read_text();assert 'VENTA_B45_NO_NVS_INIT' in p and 'VENTA_B138_OWN_KEY_STORE' in p
    assert 'VENTA_B39_PROTECTED_SOURCE' in (b/'wifi/wifi_component_esp_idf.cpp').read_text()
print('The configuration from the installation page works')
