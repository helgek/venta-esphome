// Venta Diagnostic Firmware: technical report and backups of a device that is not supported yet.
// It joins no network, touches no pins and stores nothing. See docs/DIAGNOSTIC_FIRMWARE.md.
#include "diagnostic_server.h"
#include "../../esphome/components/venta_panel/captive_dns_esp32_b135.h"
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_private/spi_flash_os.h>
#include <esp_rom_spiflash.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
extern const char page_start[] asm("_binary_page_html_start");
extern const char page_end[] asm("_binary_page_html_end");
// The image is built for 4 MB. On a larger chip the original program may lie behind that.
static void use_whole_flash(){
  uint32_t real=0;
  if(esp_flash_get_physical_size(nullptr,&real)!=ESP_OK||real>16u*1024*1024||real<=esp_flash_default_chip->size)return;
  esp_flash_default_chip->size=real;g_rom_flashchip.chip_size=real;
}
static bool hotspot(){
  if(esp_netif_init()!=ESP_OK||esp_event_loop_create_default()!=ESP_OK)return false;
  auto *n=esp_netif_create_default_wifi_ap();if(!n)return false;
  esp_netif_ip_info_t ip{};ip.ip.addr=ip.gw.addr=htonl(0x04030201u);ip.netmask.addr=htonl(0xffffff00u);
  esp_netif_dhcps_stop(n);if(esp_netif_set_ip_info(n,&ip)!=ESP_OK)return false;
  esp_netif_dns_info_t d{};d.ip.type=ESP_IPADDR_TYPE_V4;d.ip.u_addr.ip4=ip.ip;esp_netif_set_dns_info(n,ESP_NETIF_DNS_MAIN,&d);
  uint8_t offer=2;esp_netif_dhcps_option(n,ESP_NETIF_OP_SET,ESP_NETIF_DOMAIN_NAME_SERVER,&offer,sizeof(offer));
  if(esp_netif_dhcps_start(n)!=ESP_OK)return false;
  wifi_init_config_t c=WIFI_INIT_CONFIG_DEFAULT();c.nvs_enable=0; // the saved settings are never opened
  if(esp_wifi_init(&c)!=ESP_OK||esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK||esp_wifi_set_mode(WIFI_MODE_AP)!=ESP_OK)return false;
  wifi_config_t w{};std::strcpy(reinterpret_cast<char*>(w.ap.ssid),"Venta Diagnostic");std::strcpy(reinterpret_cast<char*>(w.ap.password),"venta-esphome");
  // One guest at a time: while the owner is connected nobody else can load a backup.
  w.ap.channel=1;w.ap.max_connection=1;w.ap.authmode=WIFI_AUTH_WPA2_PSK;
  return esp_wifi_set_config(WIFI_IF_AP,&w)==ESP_OK&&esp_wifi_start()==ESP_OK;
}
extern "C" void app_main(){
  use_whole_flash();
  venta_diag::begin();
  venta_diag::page_data=page_start;venta_diag::page_size=size_t(page_end-page_start)-1; // without the closing zero
  // Without a page this firmware is useless: go back at once.
  if((!hotspot()||!venta_diag::serve())&&venta_diag::facts.can_return)esp_restart();
  for(;;){
    esphome::venta_panel::captive_dns_b135::server().tick(true);
    if(venta_diag::time_to_leave()){vTaskDelay(pdMS_TO_TICKS(1500));esp_restart();}
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
