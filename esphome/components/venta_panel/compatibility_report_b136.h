#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
// Technical description for a support request. Never contains credentials, serial number,
// MAC address, network names or firmware bytes. The check sum identifies the program only.
namespace esphome::venta_panel::report_b136 {
struct Part {std::string label;unsigned type,subtype;uint32_t address,size;bool encrypted=false;};
struct Facts {
  bool recognized=false,confirmed=false,reference_layout=false,own_risk=false,can_return=false,replaced=false;
  std::string version,project,idf,built,sha256;uint32_t image_bytes=0,flash_bytes=0;
  unsigned chip_model=0,chip_revision=0,cores=0,features=0;std::vector<Part> parts;
  bool flash_encrypted=false,secure_boot=false,touched=false,display=false,climate=false;uint32_t flash_id=0,running_at=0,next_at=0;
  std::string own,reset,climate_id,technical;
};
// Usual names of the partition types, so that nobody has to look up numbers.
inline const char *kind(unsigned type,unsigned sub){
  if(type==0)return sub==0?"app, factory":sub>=0x10&&sub<0x20?"app, OTA slot":"app";
  if(type!=1)return "own type";
  switch(sub){case 0:return "data, OTA selection";case 1:return "data, PHY";case 2:return "data, NVS";case 3:return "data, core dump";case 4:return "data, NVS keys";case 5:return "data, eFuse";case 0x81:return "data, FAT";case 0x82:return "data, SPIFFS";case 0x83:return "data, LittleFS";default:return "data";}
}
// Text from the image header is foreign: keep harmless characters only.
inline std::string clean(std::string_view s,size_t max=31){
  std::string o;for(char c:s){if(!c||o.size()>=max)break;
    o+=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_'||c=='+'||c==' '?c:'?';}
  return o.empty()?"unknown":o;
}
inline std::string draft(const Facts &f){
  char b[220];std::string o="# Venta compatibility report\n\n## Please fill in\n\n- Model on the label: ";
  auto yes=[](bool v){return v?"yes":"no";};
  o+=f.confirmed?"AH510 (confirmed by the owner)":"please add";
  o+="\n- Article number on the label (not the serial number): please add"
     "\n- Differences to the AH510 (size, keys, symbols, additional functions such as an air purifier): please add"
     "\n- Number of fan speeds: please add"
     "\n- DeviceType and HwIndexMB, shown by the Venta Original Firmware at /api/telemetry (leave out MacAdress): please add";
  o+="\n\n## Venta Original Firmware\n\n- Version: ";o+=f.replaced?"1.0.0.6 before, replaced by updates of the Venta ESPHome Firmware":f.recognized?"1.0.0.6 (recognised)":clean(f.version)+" (not recognised)";
  if(!f.recognized)o+="\n- Program name: "+clean(f.project)+"\n- Built with ESP-IDF: "+clean(f.idf)+"\n- Built on: "+clean(f.built);
  std::snprintf(b,sizeof(b),"\n- Program size: %lu bytes\n- Program check sum (SHA-256): ",(unsigned long)f.image_bytes);
  o+=b;o+=f.sha256.empty()?"not available":f.sha256;
  std::snprintf(b,sizeof(b),"\n\n## Chip\n\n- Chip: %s, revision %u.%u, %u cores, %lu MB flash",f.chip_model==1?"ESP32":("other, number "+std::to_string(f.chip_model)).c_str(),f.chip_revision/100,f.chip_revision%100,f.cores,(unsigned long)(f.flash_bytes>>20));
  o+=b;std::snprintf(b,sizeof(b),"\n- Chip features: 0x%x\n- Flash chip: 0x%06lx\n- Flash encryption: %s\n- Secure boot: %s",f.features,(unsigned long)f.flash_id,yes(f.flash_encrypted),yes(f.secure_boot));
  o+=b;o+="\n\n## Memory\n\n- Memory layout: ";o+=f.reference_layout?"same as AH510":"different from AH510";
  o+="\n- Way back to the Venta Original Firmware: ";o+=f.can_return?"available":"not available";
  std::snprintf(b,sizeof(b),"\n- Running from: 0x%lx, next start from: 0x%lx",(unsigned long)f.running_at,(unsigned long)f.next_at);o+=b;
  // Always complete, also for the known layout: the basis for adding a device.
  o+="\n\n```\nstart     end       size       name             kind\n";
  uint32_t end=0;
  for(const auto &p:f.parts){
    if(end&&p.address>end){std::snprintf(b,sizeof(b),"0x%06lx  0x%06lx  %6lu KB  (not assigned)\n",(unsigned long)end,(unsigned long)p.address,(unsigned long)((p.address-end)>>10));o+=b;}
    std::snprintf(b,sizeof(b),"0x%06lx  0x%06lx  %6lu KB  %-16s type %u/%u, %s%s\n",(unsigned long)p.address,(unsigned long)(p.address+p.size),(unsigned long)(p.size>>10),clean(p.label,16).c_str(),p.type,p.subtype,kind(p.type,p.subtype),p.encrypted?", encrypted":"");o+=b;
    end=p.address+p.size;}
  if(f.parts.empty())o+="not available\n";
  else if(f.flash_bytes>end){std::snprintf(b,sizeof(b),"0x%06lx  0x%06lx  %6lu KB  (not assigned)\n",(unsigned long)end,(unsigned long)f.flash_bytes,(unsigned long)((f.flash_bytes-end)>>10));o+=b;}
  o+="```\n\n## Connected parts\n\n";
  if(!f.touched)o+="- Not examined: the controls are locked, so nothing connected to the chip was touched.";
  else{
    o+="- Display and touch keys (I2C 0x38): ";o+=f.display?"answers":"no answer";
    o+="\n- Humidity and temperature sensor (I2C 0x70): ";o+=f.climate?"answers, "+clean(f.climate_id):"no valid reading";
  }
  o+="\n- Controls: ";o+=f.confirmed?"in use":f.own_risk?"unlocked at own risk":"locked";
  o+="\n\n## What works\n\nPlease write yes, no or not tried:\n"
     "\n- Display shows the right values: \n- Every key does what its label says: \n- Fan starts, stops and reaches every speed: "
     "\n- Fan stops when the upper part is removed: \n- Fan stops when water is missing: \n- Humidity and temperature are plausible: \n- Return to the Venta Original Firmware: ";
  o+="\n\n## Venta ESPHome Firmware\n\n- Version: "+clean(f.own,60)+"\n- Reason of the last restart: "+clean(f.reset);
  // Counters and signal levels only; made by this program, so nothing foreign is in it.
  o+="\n\n```\n"+f.technical+"\n```\n\nPlease do not attach firmware files, backups or passwords.\n";
  return o;
}
}
