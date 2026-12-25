// Interface for ha-venta: the exact commands of the integration, foreign and damaged input.
#include "venta_api_b138.h"
#include <cstdlib>
using namespace venta_api_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static State go(State s,const char *j){Request r;CHECK(Parser::parse(j,r));return wanted(s,r);}
int main(){
  State off;off.stage=2;off.target=45;State s=go(off,R"({"Power": true, "Automatic": 0, "FanSpeed": 2, "SleepMode": 0, "Action": "control"})");
  CHECK(s.on&&s.mode==Mode::Manual&&s.stage==2&&s.target==45);
  s=go(s,R"({"Power": true, "Automatic": true, "Action": "control"})");CHECK(s.on&&s.mode==Mode::Automatic&&s.stage==2);
  s=go(s,R"({"SleepMode": true, "Action": "control"})");CHECK(s.on&&s.mode==Mode::Sleep&&s.stage==1);
  s=go(s,R"({"Power": true, "SleepMode": 1, "Automatic": false, "FanSpeed": 3, "Action": "control"})");CHECK(s.mode==Mode::Sleep&&s.stage==3);
  s=go(s,R"({"Power": 1, "SleepMode": false, "Automatic": 0, "FanSpeed": 3, "Action": "control"})");CHECK(s.on&&s.mode==Mode::Manual&&s.stage==3);
  s=go(s,R"({"Power": 1, "Automatic": 0, "TargetHum": 48, "Action": "control"})");CHECK(s.target==48&&s.stage==3);
  s=go(s,R"({"Power": false, "Automatic": 0, "FanSpeed": 3, "SleepMode": 0, "Action": "control"})");CHECK(!s.on&&s.stage==3&&s.mode==Mode::Manual);
  s=go(s,R"({"SleepMode": true, "Action": "control"})");CHECK(!s.on&&s.mode==Mode::Sleep); // never switches on by itself
  s=go(s,R"({"Action":{"Power":true,"FanSpeed":0,"TargetHum":99,"BaLi":-3}})");CHECK(s.on&&s.stage==1&&s.target==70&&s.brightness==0);
  for(int t=0;t<=100;++t){Request r;r.target=t;const auto n=wanted(s,r);CHECK(n.target>=30&&n.target<=70&&(t<30||t>70||n.target==unsigned(t)));}
  for(const char *j:{"","{","}","[]","1","{\"Power\"}","{\"Power\":}","{\"Power\":1,}","{\"Power\":1}x","{\"Power\":tru}","{\"a\":\"b}","{\"a\":\"\\","{\"Power\":1e999}","{\"Power\":--1}","{\"a\":{\"a\":{\"a\":{\"a\":{\"a\":{\"a\":1}}}}}}","{'Power':1}"}){Request r;CHECK(!Parser::parse(j,r));}
  {Request r;CHECK(Parser::parse("{}",r)&&!r.any());CHECK(Parser::parse(R"( {"x":[1,{"y":null}],"FanSpeed":1e6,"Power":null,"SSID":"a\"b"} )",r)&&!r.any());}
  // every cut and every changed byte is handled without reading outside
  {const std::string j=R"({"Power": true, "Action": {"FanSpeed": 2, "x":[1,2.5e1,"\u00e4"]}})";for(size_t i=0;i<j.size();++i){Request r;const std::string cut=j.substr(0,i);CHECK(!Parser::parse(cut,r));for(int c=0;c<256;++c){auto k=j;k[i]=char(c);Request q;Parser::parse(k,q);}}}
  Info i;i.mac={0x02,0xab,0,1,2,0xff};i.version="ESPHome x";i.temperature=22.456f;i.water=i.e2=true;i.service_blocks=951;i.operation=98332;
  CHECK(render(s,i)==R"({"Header":{"DeviceType":500,"MacAdress":"02:AB:00:01:02:FF","ProtocolV":"3.0"},"Action":{"Power":1,"FanSpeed":1,"TargetHum":70,"SleepMode":1,"Automatic":0,"BaLi":0},"Info":{"OperationT":98332,"ServiceT":951,"ServiceMax":2016,"Warnings":9,"SWMain":"ESPHome x"},"Measure":{"Temperature":22.46,"Humidity":null}})");
  for(const char *h:{"LWx5-device","lwx5-device.fritz.box","LWx5-device:80","LWX5-DEVICE.local:80","lwx5-device.lan"})CHECK(own_name(h));
  for(const char *h:{"","LWx5","LWx5-device.evil.example","xLWx5-device","LWx5-devicex","LWx5-device.fritz.box.evil.example","LWx5-device:8080","LWx5-device."})CHECK(!own_name(h));
  std::puts("venta_api_b138 PASS");
}
