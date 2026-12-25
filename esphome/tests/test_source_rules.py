"""Rules of the source text that no compiler checks. If one of them fails, a change touches the protection of the fan,
of the Venta Original Firmware or of the web page. Then the change needs a review, not just a new number here."""
import re
from pathlib import Path
E=Path(__file__).resolve().parents[1];P=E/'components/venta_panel'
yaml=(E/'venta-ah510.yaml').read_text();run=(P/'integration_runtime_b136.h').read_text()
names=[Path(x).name for x in re.findall(r'(?m)^    - (\S+\.h)$',yaml)]
src={n:(P/n if (P/n).exists() else E/n).read_text() for n in names}
def only(word,allowed):
    """This call may only appear in these files, exactly this often."""
    found={n:s.count(word) for n,s in src.items() if word in s};assert found==allowed,(word,found)
# Fan lines and display light: one file. Without a sign of life or a confirmed model nothing moves.
only('gpio_set_level(',{'motor_esp32_b137.h':2});only('GPIO_MODE_OUTPUT',{'motor_esp32_b137.h':1})
assert 'GPIO_NUM_27:GPIO_NUM_32' in src['motor_esp32_b137.h'] and 'pulse_ms=50' in src['pulse_output.h']
assert not any(t in src['motor_b137.h'] for t in('gpio_','ledc_','esp_'))
assert 'water_ms=500,housing_ms=200' in src['motor_b137.h'] and 'beat_ms=3000' in src['motor_b137.h']
assert 'return model_b111::operable(model_b111::gate().state())&&hardware_allowed()' in run and run.count('f.permit.store(')==1
# Memory: one file writes, only the last 16 KiB of the second firmware partition. Settings of the original: never.
only('esp_partition_write(',{'store_esp32_b138.h':1});only('esp_partition_erase_range(',{'store_esp32_b138.h':1})
s=src['store_esp32_b138.h'];assert 'slot_at+area_at==0x3cc000&&slot_at+slot_bytes==0x3d0000' in s and 'm.image_len>area_at' in s
assert 'return inside(at,n)&&esp_partition_write(p_,area_at+at,d,n)' in s and 'inside(at,block_size)&&at%block_size==0&&esp_partition_erase_range' in s
for word in('esp_flash_write(','esp_flash_erase','nvs_flash_erase','nvs_flash_init(','save_wifi_sta('):only(word,{})
# Choice of the next start: only these places; the original image is verified first.
only('esp_ota_set_boot_partition(',{'boot_b136.h':5,'backup_return_b123.h':1,'recovery_probe_b130.h':1})
b=src['boot_b136.h'];assert b.count('esp_ota_set_boot_partition(own)')==1 and b.index('esp_image_verify(')<b.index('esp_ota_set_boot_partition(')
l=src['lasting_b138.h'];assert l.count('p.select_own()')==1 and '(!want||health_.healthy())' in l and 'trial_ms=1800000,day_ms=86400000' in l
# Web page: other sites are refused, protected actions need login and token.
w=src['setup_http_b136.h'];post=w[w.index('esp_err_t post('):w.index('esp_err_t handle(httpd_req_t *r){')]
assert post.index('header(r,"Origin")!=')<post.index('path=="/control"')<post.index('if(!unlocked(r,ap))')
for path in('erase','model','wifi','password','risk','return','hotspot','report'):
    assert post.index('if(!unlocked(r,ap))')<post.index('token_equal(token_,token)')<post.index(f'if(path=="/setup/{path}"'),path
assert 'HttpOnly; SameSite=Strict' in w and 'local_peer(r)' in w
# Configuration: no update function, no fixed key, no secrets, no detailed log level that could print passwords.
assert not re.search(r'(?m)^(ota|safe_mode|captive_portal|http_request|i2c|fan|output|light):',yaml)
assert 'encryption: {}' in yaml and '!secret' not in yaml and 'level: DEBUG' in yaml and '\nventa_guard:' in yaml
assert 'enable_ota_rollback: false' in yaml and 'CONFIG_ESP_PHY_CALIBRATION_AND_DATA_STORAGE: "n"' in yaml and '  ota: false' in yaml
assert 'ssid: "venta-no-network"' in yaml # no real network is ever compiled in
print('Source rules passed for',len(names),'files')
