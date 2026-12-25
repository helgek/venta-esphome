#pragma once
#include <string>
#include <string_view>
#include "wifi_setup_b115.h"
namespace venta_b131_setup {
inline int hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
inline bool decode(std::string_view raw,std::string& out,size_t max){
  out.clear();
  for(size_t i=0;i<raw.size();++i){
    char c=raw[i];if(c=='+')c=' ';
    else if(c=='%'){if(i+2>=raw.size())return false;int a=hex(raw[i+1]),b=hex(raw[i+2]);if(a<0||b<0)return false;c=char(a*16+b);i+=2;}
    if(c=='\0'||out.size()>=max)return false;
    out+=c;
  }
  return true;
}
inline bool parse(std::string_view form,std::string& token,std::string& ssid,std::string& password){
  if(form.size()>512||form.substr(0,6)!="token=")return false;
  size_t a=form.find("&ssid="),b=form.find("&password=");
  if(a!=70||b==std::string_view::npos||b<a+6||form.find('&',b+10)!=std::string_view::npos)return false;
  token=std::string(form.substr(6,64));
  if(!decode(form.substr(a+6,b-a-6),ssid,32)||!decode(form.substr(b+10),password,63))return false;
  return esphome::venta_panel::wifi_setup_b115::valid(ssid,password);
}
inline void clear(std::string& s){volatile char* p=s.data();for(size_t i=0;i<s.size();++i)p[i]=0;s.clear();}
}
