#include "model_gate_b111.h"
#include <cassert>
#include <iostream>
using namespace esphome::venta_panel;
using model_b111::Evidence;
using model_b111::State;
using model_b111::Gate;
using entity_b108::Bridge;
using integrated_b107::Model;
static Evidence good(){return {true,true,model_b111::reference};}
int main(){
 static_assert(!Bridge::actuator_enabled());
 {Bridge b;Gate g;g.boot(b,{},0);assert(g.state()==State::LayoutMismatch&&!g.request("AH510")&&!b.mode("Manual",1));}
 {Bridge b;Gate g;g.boot(b,{true,false,{}},0);assert(g.state()==State::ReadError&&b.state().view.model==Model::Unknown);}
 {Bridge b;Gate g;auto e=good();e.digest[5]^=1;g.boot(b,e,0);assert(g.state()==State::UnknownImage&&!g.request("AH510")&&!b.target(55,1));}
 {Bridge b;Gate g;g.boot(b,good(),0);assert(g.state()==State::AwaitingLabel&&b.state().view.model==Model::AwaitingConfirmation);assert(!b.mode("Manual",1)&&!g.request("AH530")&&!g.request("ah510"));assert(g.request("AH510")&&!g.request("AH510"));assert(!b.mode("Manual",2));assert(g.apply_pending(b,good(),3));assert(b.state().view.model==Model::Confirmed&&b.state().view.settings.mode==integrated_b107::Mode::Off);assert(b.target(55,4));}
 {Bridge b;Gate g;g.boot(b,good(),0);assert(g.request("AH510"));auto e=good();e.digest[2]^=1;assert(!g.apply_pending(b,e,2));assert(g.state()==State::UnknownImage&&!b.mode("Manual",3));}
 {Bridge b;Gate g;g.boot(b,good(),0);assert(g.request("AH510")&&g.apply_pending(b,good(),1));assert(b.mode("Manual",2));g.boot(b,good(),3);assert(g.state()==State::AwaitingLabel&&b.state().view.settings.mode==integrated_b107::Mode::Off&&!b.mode("Manual",4));}
 {const auto token="0123456789abcdef0123456789abcdef";assert(model_b111::valid_nonce(token,token));assert(!model_b111::valid_nonce(token,"")&&!model_b111::valid_nonce("",token)&&!model_b111::valid_nonce(token,"1123456789abcdef0123456789abcdef"));}
 std::cout<<"B111: 7 new model qualification and CSRF scenarios passed\n";
}
