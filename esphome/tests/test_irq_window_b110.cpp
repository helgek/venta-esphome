#include "irq_window_b110.h"
#include "entity_bridge_b108.h"
#include <cassert>
#include <iostream>
using namespace esphome::venta_panel;
using namespace irq_b110;
int main(){
 {Window w;assert(w.consume(0,0).status==Status::NotReady);w.begin(0,0);assert(w.consume(1,19).status==Status::TooEarly);auto s=w.consume(1,20);assert(s.status==Status::Valid&&s.edge==true);s=w.consume(1,40);assert(s.edge==false);}
 {Window w;w.begin(3,0);assert(w.consume(7,51).status==Status::Lost);assert(!w.consume(8,70).edge);}
 {Window w;w.begin(0,0);assert(w.consume(std::nullopt,20).status==Status::Lost);assert(!w.consume(0,40).edge);}
 {Window w;w.begin(0xffffffffu,0xfffffff0u);assert(w.consume(0,4).edge==true);assert(w.consume(0,24).edge==false);}
 {entity_b108::Bridge b;b.network(true,true,true,true,0);assert(b.state().view.network==network_display::State::Hotspot);b.network(true,true,true,false,100);assert(b.state().view.network==network_display::State::Subscribed);b.network(false,false,false,true,200);assert(b.state().view.network==network_display::State::Contradictory);}
 std::cout<<"B110: 5 new capture and AP observation scenarios passed\n";
}
