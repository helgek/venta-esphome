// Fan control against a model of the fan board with a virtual clock (20 ms per tick).
#include "motor_b137.h"
#include "integrated_runtime_b107.h"
#include <cstdio>
#include <cstdlib>
using namespace venta_b137;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Board {
  uint32_t now=1000,at=0,release=0,last=0,min_gap=~0u;void(*cb)(void*)=nullptr;void*arg=nullptr;
  int stage=0,shown=0,next=0,pulses=0,first=1;unsigned glitch=0;uint8_t odd=0;bool l27=true,l32=true,out=false;
  int resume_kind=0;bool held=false,top=false,tripped=false,dry=false,open=false,dead_start=false,dead_stop=false,dead_stage=false,no_feedback=false,no_timer=false,flicker=false,no_read=false;
  uint32_t now_ms()const{return now;}
  std::optional<uint8_t> read_mask(){
    if(no_read)return std::nullopt;
    if(glitch){--glitch;return std::nullopt;}
    int v=no_feedback?0:shown;int m=(v?1|(1<<v):0)|odd;
    if(v&&(dry||(flicker&&now/200%2)))m|=16;
    if(top&&v){const auto t=now-at-140;m=t<40?m:t<80?m|16:17;}else if(v&&held){m=resume_kind==2?17:resume_kind==1?1:m;}if(!v)held=false;else if(top)held=true; // recorded 2026-12-23
    if(open)m|=32;
    return uint8_t(m);
  }
  bool prepare_timer(void(*f)(void*),void*a){cb=f;arg=a;return !no_timer;}
  bool output(pulse_output::Line){CHECK(l27&&l32);out=true;return true;}
  bool input(pulse_output::Line){return true;}
  bool high(pulse_output::Line l){(l==pulse_output::Line::Power?l27:l32)=true;return true;}
  bool low(pulse_output::Line l){
    CHECK(out);if(last&&now-last<min_gap)min_gap=now-last;
    last=now;++pulses;
    if(l==pulse_output::Line::Power){l27=false;if(stage?!dead_stop:!dead_start)stage=stage?0:first;}
    else{l32=false;if(stage&&!dead_stage)stage=stage%3+1;}
    return true;
  }
  bool schedule(uint32_t ms){release=now+ms;return true;}
  uint32_t self=0,wet=0;bool resume=false; // board stops by itself without water / resumes by itself
  void step(){now+=20;if(!stage||!dry)wet=now;else if(self&&now-wet>=self){stage=0;tripped=true;}if(tripped&&!dry){tripped=false;if(resume)stage=first;}if(release&&now>=release){release=0;cb(arg);}if(next!=stage){next=stage;at=now;}if(now-at>=140)shown=next;}
};
struct Rig {
  Board b;Shared s;Controller<Board> c{b,s};bool alive=true;
  void run(uint32_t ms){for(uint32_t i=0;i<ms;i+=20){b.step();if(alive)s.beat=b.now;c.tick();}}
  void want(int x){s.want=uint8_t(x);}
  Status st(){return s.get();}
  void answer(){s.acknowledge.fetch_add(1);}
};
int main(){
  {Rig r;r.want(2);r.run(5000);CHECK(!r.b.out&&r.b.pulses==0&&r.st().phase==Phase::Idle);} // no release: pins untouched
  {Rig r;r.s.permit=true;r.run(5000);CHECK(!r.b.out);r.want(1);r.run(1000);CHECK(r.b.stage==1&&r.b.pulses==1&&r.st().phase==Phase::Active);
   r.want(3);r.run(1500);CHECK(r.b.stage==3&&r.b.pulses==3);r.want(2);r.run(3500);CHECK(r.b.stage==2&&r.b.pulses==5&&r.b.min_gap>=100);
   r.want(0);r.run(600);CHECK(r.b.stage==0&&r.b.pulses==6&&r.st().phase==Phase::Idle);
   r.want(1);r.run(2000);CHECK(r.b.stage==0);r.run(2000);CHECK(r.b.stage==1);           // pause after a stop
   r.s.permit=false;r.run(600);CHECK(r.b.stage==0&&r.st().problem==Problem::None);         // permit lost: stop
   r.run(10000);CHECK(r.b.stage==0);r.s.permit=true;r.run(4000);CHECK(r.b.stage==1);
   r.alive=false;r.run(2900);CHECK(r.b.stage==1);r.run(700);CHECK(r.b.stage==0);r.run(20000);CHECK(r.b.stage==0);} // main loop hangs
  for(int start=1;start<=3;++start)for(int w=1;w<=3;++w){Rig r;r.b.first=start;r.s.permit=true;r.want(w);r.run(9000);CHECK(r.b.stage==w&&r.st().problem==Problem::None);r.want(0);r.run(1000);CHECK(!r.b.stage);}
  // water: flicker is no shortage; 0.5 s without a break is. Restart only after an answer.
  {Rig r;r.s.permit=true;r.want(3);r.run(6000);r.b.flicker=true;r.run(60000);CHECK(r.b.stage==3);r.b.flicker=false;r.b.dry=true;r.run(480);CHECK(r.b.stage==3);r.run(300);CHECK(r.b.stage==0&&r.st().problem==Problem::Water);
   const int p=r.b.pulses;r.run(60000);CHECK(r.b.stage==0&&r.b.pulses==p&&r.st().problem==Problem::Water&&r.st().clean);
   r.answer();r.run(3000);CHECK(r.st().problem==Problem::Water||r.b.stage<=1);r.run(3000);CHECK(r.b.stage==0&&r.st().problem==Problem::Water); // still dry
   r.b.dry=false;r.answer();r.run(8000);CHECK(r.b.stage==3&&r.st().problem==Problem::None);}
  // housing: stops within 0.4 s, clears itself only without a request, never restarts alone
  {Rig r;r.s.permit=true;r.want(1);r.run(2000);r.b.open=true;r.run(400);CHECK(r.b.stage==0&&r.st().problem==Problem::Housing);r.run(5000);r.b.open=false;r.run(5000);CHECK(r.b.stage==0&&r.st().problem==Problem::Housing);
   r.want(0);r.run(100);CHECK(r.st().problem==Problem::None);r.want(1);r.run(1000);CHECK(r.b.stage==1);}
  {Rig r;r.b.open=true;r.s.permit=true;r.want(1);r.run(9000);CHECK(!r.b.out&&r.st().problem==Problem::Housing);}
  // start without feedback, feedback lost, refused stage, refused stop: stop at most once, no repeats
  {Rig r;r.b.dead_start=true;r.s.permit=true;r.want(2);r.run(60000);CHECK(r.b.pulses==1&&r.st().problem==Problem::Motor);r.answer();r.run(20000);CHECK(r.b.pulses==2&&r.st().problem==Problem::Motor);r.b.dead_start=false;r.answer();r.run(8000);CHECK(r.b.stage==2&&r.st().problem==Problem::None);}
  // the fan board stops the fan itself: WATER, not a fan problem, whatever the moment
  for(uint32_t self=20;self<3000;self+=20){Rig r;r.b.dry=true;r.b.self=self;r.s.permit=true;r.want(2);r.run(9000);CHECK(!r.b.stage&&r.st().problem==(self<=180?r.st().problem:Problem::Water)&&r.b.pulses<=3);r.run(6000);CHECK(r.st().clean);r.b.dry=false;r.answer();r.run(8000);CHECK(r.b.stage==2&&r.st().problem==Problem::None);}
  // upper part removed: the board drops the stage and keeps the fault until switched off (resume_kind 2).
  for(int moving=0;moving<2;++moving){Rig r;r.b.resume_kind=2;r.s.permit=true;r.want(2);if(moving)r.run(4000);r.b.top=true;r.b.at=r.b.now-140;for(int i=0;i<150;++i){r.run(20);CHECK(r.st().problem!=Problem::Motor);}CHECK(r.st().problem==Problem::Water&&!r.b.stage);
   for(int i=0;i<20;++i){const int p=r.b.pulses;r.answer();r.run(6500);CHECK(r.st().problem==Problem::Water&&r.st().clean&&!r.b.stage&&r.b.pulses-p<=3);}
   r.b.top=false;r.answer();r.run(4000);CHECK(r.b.stage==2&&r.st().problem==Problem::None);}
  {Rig r;r.s.permit=true;r.want(1);r.run(3000);r.b.dry=true;r.b.self=20;r.run(3000);r.b.dead_start=true;r.s.testing=true;r.answer();r.run(12000);CHECK(!r.b.stage&&r.st().problem==Problem::Water&&r.st().clean);}
  {Rig r;r.b.self=300;r.b.resume=true;r.s.permit=true;r.want(1);r.run(3000);r.b.dry=true;r.run(3000);CHECK(!r.b.stage&&r.st().problem==Problem::Water);r.want(0);r.b.dry=false;r.run(3000);CHECK(!r.b.stage&&r.st().refilled&&r.st().problem==Problem::Water);r.answer();r.run(100);r.want(1);r.run(5000);CHECK(r.b.stage==1&&!r.st().refilled);}
  {Rig r;r.s.permit=true;r.want(1);r.run(3000);r.b.dry=true;r.run(3000);r.want(0);r.b.open=true;r.run(5000);CHECK(!r.st().refilled&&r.st().problem==Problem::Water);r.b.open=false;r.run(1000);CHECK(r.st().refilled);}
  {Rig r;r.s.permit=true;r.want(1);r.run(2000);r.b.no_feedback=true;r.run(20000);CHECK(r.st().problem==Problem::Motor&&r.b.pulses<=2);}
  {Rig r;r.s.permit=true;r.want(1);r.run(2000);r.b.no_read=true;r.run(700);CHECK(r.st().problem==Problem::Motor);r.b.no_read=false;r.run(1000);CHECK(r.b.stage==0&&r.b.pulses==2);}
  {Rig r;r.b.dead_stage=true;r.s.permit=true;r.want(3);r.run(12000);CHECK(r.b.stage==0&&r.b.pulses==3&&r.st().problem==Problem::Motor);r.answer();r.want(1);r.b.dead_stage=false;r.run(4000);CHECK(r.b.stage==1&&r.st().problem==Problem::None);}
  {Rig r;r.s.permit=true;r.want(1);r.run(2000);r.b.dead_stop=true;r.want(0);r.run(30000);CHECK(r.b.pulses==2&&r.st().problem==Problem::Motor&&!r.st().clean);}
  // inputs that make no sense on this device: never starts, but says so
  for(int m=1;m<16;++m){Rig r;r.b.odd=uint8_t(m);r.s.permit=true;r.want(2);r.run(20000);CHECK(!r.b.pulses&&!r.b.out&&r.st().problem==Problem::Motor);}
  // someone else turns the fan on; a single bad reading is ignored; no pulse timer
  {Rig r;r.s.permit=true;r.run(2000);r.b.stage=1;r.run(2000);CHECK(r.st().problem==Problem::Motor&&r.b.pulses==0);}
  {Rig r;r.s.permit=true;r.want(1);r.run(2000);for(int i=0;i<200;++i){r.b.glitch=2;r.run(100);}CHECK(r.b.stage==1&&r.b.pulses==1);}
  {Rig r;r.b.no_timer=true;r.s.permit=true;r.want(1);r.run(9000);CHECK(r.b.pulses==0&&r.st().problem==Problem::Driver);r.answer();r.run(9000);CHECK(r.st().problem==Problem::Driver);}
  // clock overflow
  {Rig r;r.b.now=0xffffffffu-3000;r.s.permit=true;r.want(2);r.run(12000);CHECK(r.b.stage==2);r.want(0);r.run(1000);CHECK(!r.b.stage);}
  // random requests, permits, water and housing: lines always end high, never turning against a stop wish for long
  std::srand(7);for(int n=0;n<300;++n){Rig r;r.s.permit=true;for(int k=0;k<60;++k){r.want(std::rand()%4);r.b.dry=std::rand()%9==0;r.b.open=std::rand()%9==0;r.s.permit=std::rand()%6!=0;r.alive=std::rand()%12!=0;if(std::rand()%4==0)r.answer();r.run(uint32_t(std::rand()%6000));}
    r.alive=true;r.want(0);r.run(4000);CHECK(r.b.stage==0&&r.b.l27&&r.b.l32);
    r.b.dry=r.b.open=false;r.s.permit=true;r.run(1500);r.answer();r.run(100);r.want(1);r.run(5000);CHECK(r.b.stage==1);}
  // operating rules above the fan
  using namespace integrated_b107;
  auto obs=[](Runtime&x,uint64_t g,uint32_t t,uint8_t m,bool w=false,Error e=Error::None){Observation o{};o.refill.generation=g;o.refill.captured_ms=t;o.refill.paired_mask=m;o.qualified_water_event=w;o.qualified_error=e;x.observe(o,t);};
  {Runtime x;CHECK(!x.demand_stage(0));x.model(Model::Confirmed,0);CHECK(!x.demand_stage(0));CHECK(x.command(Command::Manual,0,10)&&x.command(Command::Stage,3,10)&&x.demand_stage(10)==3);
   obs(x,1,20,0,true);CHECK(!x.demand_stage(20)&&!x.command(Command::Manual,0,30)&&!x.take_retry());
   x.retry_allowed(true);CHECK(x.command(Command::Manual,0,40)&&x.take_retry()&&!x.take_retry()&&x.demand_stage(40)==3&&!x.view(40).water_latched);
   obs(x,2,50,0,true);x.retry_allowed(true);x.touch_begin(60);CHECK(x.touch_end(0x17,protocol::Gesture::Short,120)&&x.view(120).settings.mode==Mode::Off&&!x.take_retry());
   x.touch_begin(500);CHECK(x.touch_end(0x17,protocol::Gesture::Short,560)&&x.demand_stage(560)==3&&x.take_retry());
   obs(x,3,600,0,false,Error::Enclosure);CHECK(!x.demand_stage(600)&&x.view(600).settings.mode==Mode::Off);obs(x,4,700,0);CHECK(!x.demand_stage(700)&&x.command(Command::Manual,0,710)&&x.demand_stage(710)==3);
   // keys work while a message stands: observations keep coming, a press before the fan rests is kept
   obs(x,40,711,0,false,Error::Motor);x.touch_begin(712);obs(x,41,730,0,false,Error::Motor);obs(x,42,750,0,false,Error::Motor);CHECK(x.touch_end(0x17,protocol::Gesture::Short,752)&&x.view(752).settings.mode==Mode::Off);
   x.retry_allowed(false,753);CHECK(!x.take_retry());x.retry_allowed(true,754);CHECK(x.take_retry()&&x.view(754).settings.mode==Mode::Manual&&x.demand_stage(754)==3);
   // while waiting for water: plus, minus, AUTO and Wi-Fi are accepted, Power switches off
   obs(x,43,755,0,true);x.touch_begin(756);CHECK(x.touch_end(0x23,protocol::Gesture::Short,757)&&x.view(757).settings.stage==2&&x.view(757).water_latched);x.touch_begin(758);CHECK(x.touch_end(0x0c,protocol::Gesture::Long,759)&&x.take_wifi_gesture(759));
   x.command(Command::Off,0,759);x.retry_allowed(true);x.command(Command::Manual,0,759);x.command(Command::Stage,3,759);(void)x.take_retry();
   // display on the way 3-1-2: shows the chosen stage
   obs(x,44,760,9);x.command(Command::Stage,2,760);x.demand_stage(760);auto bars=[&](uint32_t t){int n=0;const auto p=x.view(t).display.payload;protocol::Payload q{};for(uint8_t e=9;e<=11;++e){q={};protocol::set_element(q,e,true);bool all=true,any=false;for(size_t i=0;i<q.size();++i){any|=q[i];all&=(p[i]&q[i])==q[i];}n+=any&&all;}return n;};
   CHECK(bars(760)==2);obs(x,45,761,3);CHECK(bars(761)==2);obs(x,46,762,5);CHECK(bars(762)==2);x.command(Command::Stage,3,762);x.demand_stage(762);
   obs(x,50,765,5);CHECK(x.command(Command::Automatic,0,770)&&x.demand_stage(770)==3&&x.demand_stage(15700)==3);CHECK(x.demand_stage(61000)==0);} // no sensor: stops after a minute
  // refill: off by default, then one try per interval; WATER stays until 5 s of undisturbed running
  {Runtime x;x.model(Model::Confirmed,0);x.command(Command::Manual,0,1);x.command(Command::Stage,3,1);obs(x,1,20,0,true);auto T=[&](uint32_t t,bool failed,bool turning,bool refilled=false){return x.refill_tick(true,failed,refilled,turning,t);};
   CHECK(!T(20,true,false)&&!T(3000000,true,false,true)&&!x.view(3000000).auto_restart&&x.view(3000000).restart_minutes==5);
   CHECK(x.command(Command::AutoRestart,1,3000000)&&!T(3299980,true,false)&&!x.demand_stage(3299980)&&T(3300000,true,false)&&x.demand_stage(3300000)==1&&x.view(3300000).water_latched);T(3300100,true,false);
   CHECK(!x.command(Command::RestartMinutes,0,1)&&!x.command(Command::RestartMinutes,61,1)&&x.command(Command::RestartMinutes,1,3300100)&&!T(3360000,true,false)&&T(3360100,true,false));T(3360200,false,true);T(3365100,false,true);CHECK(x.view(3365100).water_latched);T(3365200,false,true);CHECK(!x.view(3365200).water_latched&&x.demand_stage(3365200)==3);
   x.command(Command::AutoRestart,0,1);x=Runtime{};x.model(Model::Confirmed,0);x.command(Command::Manual,0,1);x.command(Command::AutoRestart,1,1);
   obs(x,2,140000,0,true);T(140000,true,false);CHECK(T(143000,true,false,true));T(143100,true,false);x.command(Command::Off,0,150000);CHECK(!T(900000,true,false)&&!x.demand_stage(900000));}
  {Runtime x;x.model(Model::Confirmed,0);x.command(Command::Automatic,0,0);uint32_t t=0;for(int i=0;i<8;++i){t+=4000;x.temperature(21,t);x.humidity(40,t);x.demand_stage(t);}CHECK(x.demand_stage(t)==3);x.command(Command::Target,45,t);CHECK(x.demand_stage(t)==3);}
  std::puts("motor_b137 PASS");
}
