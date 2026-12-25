#pragma once
#include "passive_gpio_b136.h"
#include "climate_probe_b128.h"
#include "panel_protocol.h"
#include <driver/i2c_master.h>
namespace venta_b136 {
inline bool standby(){
  return venta_b127::cached_qualified()&&venta_b127::capture.trace.active&&
    venta_b127::capture.trace.fresh(venta_b125::now())==0;
}
// Fan turning or not: inputs are read and the return is prepared.
inline bool operating(){
  return venta_b127::cached_qualified()&&venta_b127::capture.trace.alive(venta_b125::now());
}
struct Bus {
  i2c_master_bus_handle_t bus=nullptr;
  i2c_master_dev_handle_t dev=nullptr,panel=nullptr;
  bool panel_attempted=false;
  uint64_t now()const{return venta_b125::now();}
  bool init(){
    if(bus||!operating())return false;
    i2c_master_bus_config_t c{};
    c.i2c_port=0;c.sda_io_num=GPIO_NUM_21;c.scl_io_num=GPIO_NUM_22;
    c.clk_source=I2C_CLK_SRC_DEFAULT;c.glitch_ignore_cnt=7;c.flags.enable_internal_pullup=true;
    if(i2c_new_master_bus(&c,&bus)!=ESP_OK)return false;
    return add(0x70,dev);
  }
  bool init_panel(){
    if(panel_attempted)return panel!=nullptr;
    panel_attempted=true;
    return bus&&operating()&&add(0x38,panel);
  }
  bool write(uint16_t cmd){
    if(cmd!=0x3517&&cmd!=0xefc8&&cmd!=0x7866&&cmd!=0xb098)return false;
    const uint8_t bytes[]={uint8_t(cmd>>8),uint8_t(cmd)};
    return operating()&&dev&&i2c_master_transmit(dev,bytes,2,20)==ESP_OK;
  }
  bool read(uint8_t* data,size_t n){
    return operating()&&dev&&(n==3||n==6)&&i2c_master_receive(dev,data,n,20)==ESP_OK;
  }
  bool panel_write(const uint8_t*p,size_t n){
    const bool allowed=(n==1&&p[0]==0x2f)||(n==2&&((p[0]==0x31&&p[1]==0)||(p[0]==0x33&&p[1]==0)||p[0]==0x32));
    return allowed&&operating()&&panel&&i2c_master_transmit(panel,p,n,20)==ESP_OK;
  }
  bool panel_read(uint8_t *p){return operating()&&panel&&i2c_master_receive(panel,p,1,20)==ESP_OK;}
 private:
  bool add(uint8_t address,i2c_master_dev_handle_t& out){
    i2c_device_config_t d{};
    d.dev_addr_length=I2C_ADDR_BIT_LEN_7;d.device_address=address;d.scl_speed_hz=100000;
    return i2c_master_bus_add_device(bus,&d,&out)==ESP_OK;
  }
};
inline Bus bus;
inline venta_b128::Probe climate;
}
