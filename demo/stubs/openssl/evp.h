#pragma once
// SHA-256 for the demo, with the calls that the device simulator uses. The invented program in the demo stands
// for the Venta Original Firmware 1.0.0.6: its check sums are answered with those of the real one.
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
namespace demo_sha {
using Digest=std::array<uint8_t,32>;
inline std::map<Digest,Digest> stands_for;
struct Ctx {
  uint32_t h[8];uint8_t b[64];uint64_t n;
  static uint32_t r(uint32_t x,int k){return x>>k|x<<(32-k);}
  void start(){static constexpr uint32_t i[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};std::memcpy(h,i,32);n=0;}
  void block(const uint8_t *p){
    static constexpr uint32_t k[64]={
      0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
      0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
      0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
      0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[64],v[8];std::memcpy(v,h,32);
    for(int i=0;i<16;++i)w[i]=uint32_t(p[4*i])<<24|uint32_t(p[4*i+1])<<16|uint32_t(p[4*i+2])<<8|p[4*i+3];
    for(int i=16;i<64;++i)w[i]=w[i-16]+(r(w[i-15],7)^r(w[i-15],18)^w[i-15]>>3)+w[i-7]+(r(w[i-2],17)^r(w[i-2],19)^w[i-2]>>10);
    for(int i=0;i<64;++i){
      const uint32_t a=v[7]+(r(v[4],6)^r(v[4],11)^r(v[4],25))+((v[4]&v[5])^(~v[4]&v[6]))+k[i]+w[i],c=(r(v[0],2)^r(v[0],13)^r(v[0],22))+((v[0]&v[1])^(v[0]&v[2])^(v[1]&v[2]));
      for(int j=7;j;--j)v[j]=v[j-1];
      v[4]+=a;v[0]=a+c;
    }
    for(int i=0;i<8;++i)h[i]+=v[i];
  }
  void add(const uint8_t *p,size_t m){
    size_t at=n%64;n+=m;
    if(at){const size_t t=m<64-at?m:64-at;std::memcpy(b+at,p,t);p+=t;m-=t;at+=t;if(at<64)return;block(b);}
    for(;m>=64;m-=64,p+=64)block(p);
    std::memcpy(b,p,m);
  }
  Digest end(){
    const uint64_t bits=n*8;uint8_t x=0x80;add(&x,1);x=0;while(n%64!=56)add(&x,1);
    uint8_t l[8];for(int i=0;i<8;++i)l[i]=uint8_t(bits>>(56-8*i));add(l,8);
    Digest d;for(int i=0;i<32;++i)d[i]=uint8_t(h[i/4]>>(24-8*(i%4)));return d;
  }
};
inline Digest of(const uint8_t *p,size_t n){Ctx c;c.start();c.add(p,n);return c.end();}
}
using EVP_MD_CTX=demo_sha::Ctx;
inline int EVP_sha256(){return 0;}
inline EVP_MD_CTX *EVP_MD_CTX_new(){return new EVP_MD_CTX();}
inline void EVP_MD_CTX_free(EVP_MD_CTX *c){delete c;}
inline int EVP_DigestInit_ex(EVP_MD_CTX *c,int,void*){c->start();return 1;}
inline int EVP_DigestUpdate(EVP_MD_CTX *c,const uint8_t *p,size_t n){c->add(p,n);return 1;}
inline int EVP_DigestFinal_ex(EVP_MD_CTX *c,uint8_t *o,void*){auto d=c->end();const auto i=demo_sha::stands_for.find(d);if(i!=demo_sha::stands_for.end())d=i->second;std::memcpy(o,d.data(),32);return 1;}
