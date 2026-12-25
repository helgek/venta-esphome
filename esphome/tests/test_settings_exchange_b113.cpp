#include "settings_exchange_b113.h"
#include <cassert>
#include <iostream>
using namespace esphome::venta_panel;
using namespace settings_b113;
using integrated_b107::Model;
int main(){
 entity_b108::Bridge b;b.model(Model::Confirmed,0);
 auto t=encode({3,60,0,Mode::Sleep,true});assert(t.size()==32&&decode(t));assert(import_token(b,t,1));
 assert(b.state().view.settings.mode==Mode::Off&&b.state().view.settings.standby_mode==Mode::Sleep&&b.state().view.settings.stage==3&&b.state().view.settings.brightness==0&&b.state().view.auto_dim);
 assert(export_token(b)==t);
 for(unsigned i=0;i<t.size();++i){auto bad=t;bad[i]=bad[i]=='0'?'1':'0';assert(!import_token(b,bad,2));}assert(export_token(b)==t);
 assert(!import_token(b,"",3)&&!import_token(b,t+"a",3));
 assert(!encode({0,60,0,Mode::Sleep,true}).size()&&!encode({3,71,0,Mode::Manual,true}).size()&&!encode({3,60,11,Mode::Off,true}).size());
 b.mode("Manual",4);assert(!import_token(b,t,5)&&b.state().view.settings.mode==Mode::Manual);b.off(6);
 b.model(Model::AwaitingConfirmation,7);assert(!import_token(b,t,8)&&export_token(b).empty());b.model(Model::Confirmed,9);
 using E=refill_b102::Evidence;b.observation({{1,10,0,E::Unknown,E::Unknown,false,false,true},false,integrated_b107::Error::None},10);
 assert(!import_token(b,t,11)&&b.state().view.settings.mode==Mode::Off);
 std::cout<<"B113: 32 token mutations and 7 new standby preference scenarios passed\n";
}
