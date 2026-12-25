#include "climate_probe_b128.h"
#include <cassert>
#include <vector>
#include <iostream>
using namespace venta_b128;
struct Bus{
  uint64_t ms=100;unsigned inits=0,reads=0,fail_write=0,fail_read=0;
  uint16_t id=0x0887;bool init_ok=true,bad_id_crc=false,bad_measure_crc=false;
  std::vector<uint16_t> writes;
  uint64_t now()const{return ms;}
  bool init(){++inits;return init_ok;}
  bool write(uint16_t cmd){writes.push_back(cmd);return writes.size()!=fail_write;}
  bool read(uint8_t* p,size_t n){
    ++reads;if(reads==fail_read)return false;
    p[0]=uint8_t(id>>8);p[1]=uint8_t(id);p[2]=crc(p[0],p[1]);
    if(n==3){if(bad_id_crc)p[2]^=1;return true;}
    assert(n==6);
    p[0]=0x64;p[1]=0x8b;p[2]=crc(p[0],p[1]);
    p[3]=0xa1;p[4]=0x33;p[5]=crc(p[3],p[4]);
    if(bad_measure_crc)p[5]^=1;
    return true;
  }
};
void run(Probe& p,Bus& bus,unsigned times,bool guard=true,bool fresh=true){for(unsigned i=0;i<times;++i){p.tick(bus,guard,fresh);bus.ms+=20;}}
int main(){
  static_assert(crc(0xbe,0xef)==0x92);
  static_assert(temperature_mC(0)==-45000&&humidity_mPct(0)==0);
  static_assert(temperature_mC(65535)==129997&&humidity_mPct(65535)==99998);
  Probe p;Bus b;run(p,b,4,true,false);assert(b.inits==0);
  run(p,b,9);
  assert(b.inits==1&&b.reads==2&&p.pairs==1&&p.id==0x0887&&p.valid(b.ms));
  assert(p.temperature==temperature_mC(0x648b)&&p.humidity==humidity_mPct(0xa133));
  assert((b.writes==std::vector<uint16_t>{0x3517,0xefc8,0xb098,0x3517,0x7866,0xb098}));
  assert(!p.valid(p.sample_at+10001));
  run(p,b,190);assert(p.pairs==1);
  run(p,b,20);assert(p.pairs==2&&b.inits==1);
  run(p,b,1,false);auto n=b.writes.size();run(p,b,20);assert(p.fault==Fault::Guard&&b.writes.size()==n&&!p.valid(b.ms));
  Probe denied;Bus d;run(denied,d,3,false);assert(d.inits==0);
  Probe i;Bus bi;bi.init_ok=false;run(i,bi,5);assert(i.fault==Fault::Init&&bi.inits==1);
  Probe x;Bus bx;bx.id=0x0807;run(x,bx,10);assert(x.fault==Fault::Identity&&x.pairs==0);
  Probe y;Bus by;by.bad_id_crc=true;run(y,by,10);assert(y.fault==Fault::Crc);
  Probe z;Bus bz;bz.bad_measure_crc=true;run(z,bz,12);assert(z.fault==Fault::Crc&&z.pairs==0);
  Probe w;Bus bw;bw.fail_write=6;run(w,bw,12);assert(w.fault==Fault::Transfer&&w.pairs==0);
  Probe q;Bus bq;bq.fail_read=2;run(q,bq,12);assert(q.fault==Fault::Transfer);
  Probe s;Bus bs;run(s,bs,2);bs.ms+=600;run(s,bs,1,true,false);assert(s.fault==Fault::Timing);
  assert(s.status(bs.ms).find("valid=0,temp_mC=?,rh_mPct=?")!=std::string::npos);
  std::cout<<"B128 bounded SHTC3 protocol and pair qualification PASS\n";
}
