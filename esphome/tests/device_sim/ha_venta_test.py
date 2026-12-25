"""The unchanged integration ha-venta in a real Home Assistant core against the device simulator.

Needs pytest-homeassistant-custom-component; run in a folder holding the integration's custom_components.
VENTA_SIM: simulator program and flash image, separated by a blank."""
import os,socket,subprocess,time
from pathlib import Path
import aiohttp,pytest,pytest_socket
from homeassistant.config_entries import SOURCE_USER
from homeassistant.helpers import entity_registry as er
IP='192.168.77.10'
def ctl(c='status'):
    s=socket.create_connection(('127.0.0.1',8099));s.sendall(c.encode());b=b''
    while x:=s.recv(9999):b+=x
    return b.decode()
@pytest.fixture
def hass_config_dir():return str(Path.cwd()) # holds custom_components
@pytest.fixture
def sim():
    a=os.environ['VENTA_SIM'].split();p=subprocess.Popen([*a,'known'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(3);yield p;p.terminate();p.wait()
@pytest.mark.asyncio
async def test_ha_venta(hass,enable_custom_integrations,socket_enabled,sim):
    import asyncio
    pytest_socket.socket_allow_hosts([IP,'127.0.0.1'],allow_unix_socket=True)
    U=f'http://{IP}';A=U+'/api/telemetry'
    async with aiohttp.ClientSession(cookie_jar=aiohttp.CookieJar(unsafe=True)) as web:
        # model not confirmed yet: readable, but nothing can be switched
        async with web.post(A+'?request=set',json={'Power':1,'FanSpeed':3,'Action':'control'}) as r:j=await r.json();assert r.status==200 and j['Action']['Power']==0 and j['Action']['FanSpeed']!=3,j
        assert ' stage=0' in ctl()
        async def form(path,body):
            async with web.post(U+path,data=body,headers={'Origin':U,'Content-Type':'application/x-www-form-urlencoded'}) as r:return r.status,await r.text()
        s,t=await form('/login','password=venta-esphome');print('login',s,t[:80])
        async with web.get(U+'/state') as r:token=(await r.json(content_type=None))['form']
        s,t=await form('/setup/model',f'token={token}&model=AH510');print('model',s,t[:80]);assert s==200
        await asyncio.sleep(2.5)
        for h,b,want in(({'Origin':'http://evil.example'},'{"Power":1}',403),({'Content-Type':'text/plain'},'{"Power":1}',400),({'Content-Type':'application/json'},'{"Power":1',400),({'Content-Type':'application/json','Host':'evil.example'},'{"Power":1}',403),({'Content-Type':'application/json'},'{"x":"'+'a'*600+'"}',400)):
            async with web.post(A+'?request=set',data=b,headers=h) as r:assert r.status==want,(h,r.status)
        async with web.post(A,headers={'Host':'LWx5-device.fritz.box'}) as r:assert r.status==200 # set up by name instead of address
        async with web.post(A) as r:j=await r.json();print(j);assert r.status==200 and j['Action']['Power']==0
    f=await hass.config_entries.flow.async_init('venta',context={'source':SOURCE_USER})
    f=await hass.config_entries.flow.async_configure(f['flow_id'],{'host':IP,'api_version':'auto','scan_interval':1});await hass.async_block_till_done()
    print(f['type'],f.get('title'),f.get('errors'));assert f['type']=='create_entry'
    e=hass.config_entries.async_entries('venta')[0];print(e.state,e.unique_id,e.data)
    ids=sorted(s.entity_id for s in hass.states.async_all());print({i:hass.states.get(i).state for i in ids})
    assert any('operation_time' in i and hass.states.get(i).state=='10' for i in ids)
    H=[i for i in ids if i.startswith('humidifier.')][0];g=lambda:hass.states.get(H)
    unique=er.async_get(hass).async_get(H).unique_id;print(unique);assert unique==j['Header']['MacAdress']+'-humidifier'
    stage=lambda:int(ctl().split(' stage=')[1].split()[0])
    async def do(d,s,**k):await hass.services.async_call(d,s,k,blocking=True);await asyncio.sleep(1.8);await hass.async_block_till_done()
    async def ck(name,cond):
        for _ in range(40):
            if cond():print('ok',name);return
            await asyncio.sleep(.25)
        raise AssertionError((name,g().state,g().attributes,ctl()[-300:]))
    assert g().state=='off' and stage()==0
    await do('humidifier','turn_on',entity_id=H);await ck('on',lambda:g().state=='on' and stage()==1)
    for n in(2,3,1):await do('humidifier','set_mode',entity_id=H,mode=f'level_{n}');await ck(f'level {n}',lambda:stage()==n and g().attributes['mode']==f'level_{n}')
    await do('humidifier','set_humidity',entity_id=H,humidity=47);await ck('humidity',lambda:g().attributes['humidity']==47)
    await do('humidifier','set_mode',entity_id=H,mode='auto');await ck('auto',lambda:g().attributes['mode']=='auto')
    S=[i for i in ids if i.startswith('switch.')];print(S)
    await do('switch','turn_on',entity_id=S[0]);await ck('sleep on',lambda:hass.states.get(S[0]).state=='on' and stage()==1)
    await do('switch','turn_off',entity_id=S[0]);await ck('sleep off',lambda:hass.states.get(S[0]).state=='off' and g().state=='on')
    ctl('dry=1');await ck('dry stops',lambda:stage()==0);await asyncio.sleep(3)
    print({i:hass.states.get(i).state for i in ids});await ck('warning seen',lambda:any(hass.states.get(i).state=='on' for i in ids if i.startswith('binary_sensor.')))
    ctl('dry=0');await do('humidifier','turn_off',entity_id=H);await ck('off',lambda:g().state=='off' and stage()==0)
    assert await hass.config_entries.async_unload(e.entry_id);await hass.async_block_till_done()
