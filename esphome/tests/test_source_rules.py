"""Rules of the source text that no compiler checks. If one of them fails, a change touches the protection of the fan,
of the Venta Original Firmware or of the web page. Then the change needs a review, not just a new number here."""
import re
from pathlib import Path
E=Path(__file__).resolve().parents[1];P=E/'components/venta_panel'
yaml=(E/'packages/venta-ah510.yaml').read_text();first=(E/'venta-ah510.yaml').read_text();own=(E/'venta-update.yaml').read_text();run=(P/'integration_runtime_b136.h').read_text()
names=[Path(x).name for x in (P/'headers.txt').read_text().split()]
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
only('esp_partition_write(',{'store_esp32_b138.h':1,'original_restore_esp32_b139.h':2});only('esp_partition_erase_range(',{'store_esp32_b138.h':1,'original_restore_esp32_b139.h':3})
# Program slots: only the one that does not run, only after the original has been replaced, never the settings behind it.
o=src['original_restore_esp32_b139.h'];assert 'return venta_b136::alone()&&' in o and "run->address==venta_b138::slot_at&&" in o and 'p_->address==venta_b138::program_at' in o
assert o.count('return inside(o,4096)&&esp_partition_erase_range(p_')==1 and o.count('return inside(o,n)&&esp_partition_write(p_')==1
assert o.index('!venta_b136::alone()')<o.index('m.image_len>venta_b138::area_at)return false')<o.index('esp_partition_erase_range(to') and '!first_slot_runs()' in o
assert o.index('esp_image_verify(')<o.index('esp_ota_set_boot_partition(to)')
s=src['store_esp32_b138.h'];assert 'slot_at+area_at==0x3cc000&&slot_at+slot_bytes==0x3d0000' in s and 'm.image_len>area_at' in s
assert 'return inside(at,n)&&esp_partition_write(p_,area_at+at,d,n)' in s and 'inside(at,block_size)&&at%block_size==0&&esp_partition_erase_range' in s
for word in('esp_flash_write(','esp_flash_erase','nvs_flash_erase','nvs_flash_init(','save_wifi_sta('):only(word,{})
# Choice of the next start: only these places; the original image is verified first.
only('esp_ota_set_boot_partition(',{'original_restore_esp32_b139.h':2,'setup_http_b136.h':1,'boot_b136.h':7,'backup_return_b123.h':1,'recovery_probe_b130.h':1,'integration_runtime_b136.h':1})
b=src['boot_b136.h'];assert b.count('esp_ota_set_boot_partition(own)')==2 and b.index('esp_image_verify(')<b.index('esp_ota_set_boot_partition(')
l=src['lasting_b138.h'];assert l.count('p.select_own()')==1 and '(!want||health_.healthy())' in l and 'trial_ms=1800000,day_ms=86400000' in l
# Web page: other sites are refused, protected actions need login and token.
w=src['setup_http_b136.h'];post=w[w.index('esp_err_t post('):w.index('esp_err_t handle(httpd_req_t *r){')]
assert post.index('header(r,"Origin")!=')<post.index('path=="/control"')<post.index('if(!unlocked(r,ap))')
for path in('erase','model','wifi','password','risk','return','hotspot','report'):
    assert post.index('if(!unlocked(r,ap))')<post.index('token_equal(token_,token)')<post.index(f'if(path=="/setup/{path}"'),path
assert 'HttpOnly; SameSite=Strict' in w and 'local_peer(r)' in w
# Updates: refused unless model, permission and permanent operation are given; nothing behind the program area is written.
u=src['update_b139.h'];assert 'update_limit=0x1dc000' in u and '!f.confirmed?Update::Model:!f.allowed?Update::Locked:!f.permanent?Update::NotPermanent' in u
i=run.index('inline bool update_begin(size_t size){');i=run[i:run.index('inline void update_failed(){',i)]
assert i.index('venta_b139::check(f)')<i.index('if(answer!=U::Go)')<i.index('boot=Boot::Alone') and i.count('return true;')==1 and 'keeper.kept().overwrite==chosen.overwrite' in i
g=(E/'components/venta_guard/__init__.py').read_text();assert "allow_partition_access" in g and "enable_ota_rollback" in g and "'web_server: ota'" in g
b=src['boot_b136.h'];assert b.index('if(original_gone(allowed)){prepare_alone(i);return;}')<b.index('venta_b125::prepare(true);')
# Configuration: only the guarded update function, no fixed key, no secrets, no detailed log level that could print passwords.
assert not re.search(r'(?m)^(ota|captive_portal|http_request|i2c|fan|output|light):',yaml) and '\nsafe_mode:\n  disabled: true\n' in yaml
for y in(first,own):assert '\nventa_guard:' in y and '!include packages/venta-ah510.yaml' in y and 'password' not in y.split('ota:')[-1].split('#')[0]
assert '\nota:\n  - platform: esphome\n' in first and '\nota:' not in own and 'helgek/venta-esphome@main' in own
assert 'encryption: {}' in yaml and '!secret' not in yaml and 'level: DEBUG' in yaml
assert 'enable_ota_rollback: false' in yaml and 'CONFIG_ESP_PHY_CALIBRATION_AND_DATA_STORAGE: "n"' in yaml and '  ota: false' in yaml
assert 'ssid: "venta-no-network"' in yaml # no real network is ever compiled in
print('Source rules passed for',len(names),'files')
