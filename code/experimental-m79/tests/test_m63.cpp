#define TX60_HOST_TEST
#include "Tx60Probe.h"
#include <cassert>
#include <cstring>
#include <iostream>
uint32_t hostMillis=0;FakeSerial Serial;
namespace Tx60 {uintptr_t hostCaller=0;bool hostTask=true;uintptr_t hostOutputBase=0x4021e1b0;}
namespace Pool61 {uintptr_t hostHead=0x3ffe9720,hostBase=hostHead+0x20;uint32_t hostRead32(uintptr_t){assert(false);return 0;}}
static constexpr uintptr_t p=0x3fff1000,base=0x4021b400,wrap=0x402014d0,freeFn=0x40238928;
static uint8_t mem[1600]{},code[0x4c0]{};
static unsigned calls=0;
static uint32_t rd(uintptr_t a){assert(!(a&3));uint32_t w=0;if(a>=p&&a<=p+sizeof(mem)-4)std::memcpy(&w,mem+a-p,4);else{assert(a>=base&&a<=base+sizeof(code)-4);std::memcpy(&w,code+a-base,4);}return w;}
static void put(uint8_t* b,unsigned off,uint32_t val,unsigned n){for(unsigned i=0;i<n;++i)b[off+i]=uint8_t(val>>(8*i));}
static void packet(unsigned kind){std::memset(mem,0,sizeof(mem));put(mem,4,p+56,4);unsigned len=kind==4?98:78;put(mem,8,len|(len<<16),4);auto* b=mem+56;const uint8_t sta[]={0xd0,0x37,0x45,0x3a,0x92,0xf8};std::memcpy(b+6,sta,6);if(kind==4){b[0]=1;b[2]=0x5e;b[3]=0x7f;b[4]=42;b[5]=99;b[12]=8;b[14]=0x45;b[17]=84;b[30]=239;b[31]=255;b[32]=42;b[33]=99;}else{b[0]=b[1]=0x33;b[5]=0x16;b[12]=0x86;b[13]=0xdd;b[14]=0x60;b[19]=24;b[38]=0xff;b[39]=2;b[53]=0x16;}}
extern "C" int32_t __real_ieee80211_output_pbuf(void*,void*){++calls;return 17;}
extern "C" void* __real_esf_buf_alloc(uintptr_t,uint32_t,uintptr_t){return nullptr;}
extern "C" uintptr_t __real_esf_buf_recycle(void*,uint32_t){return 0;}
extern "C" int32_t __real_ppTxPkt(void*){return 0;}
int main(){using namespace M63;
  const unsigned offsets[]={0x473,0x475,0x478,0x47a,0x47c,0x47f,0x482,0x485,0x487,0x48a,0x48c,0x48f,0x492,0x497};
  const unsigned lens[]={2,3,2,2,3,3,3,2,3,2,3,3,2,3};
  const uint32_t values[]={0x4138,0x071342,0x7128,0x440b,0x075342,0xe5c505,0x0c1266,0x4128,0x071252,0x551b,0x075252,0x1d0985,0x6168,0x11e607};
  for(unsigned i=0;i<14;++i)put(code,offsets[i],values[i],lens[i]);
  assert(siteOK(base,wrap,freeFn,rd));assert(!siteOK(base,wrap+4,freeFn,rd));assert(!siteOK(base,wrap,freeFn+4,rd));
  for(unsigned i=0;i<14;++i){code[offsets[i]]^=1;assert(!siteOK(base,wrap,freeFn,rd));code[offsets[i]]^=1;}
  // Exact bytes from the R1 linked export. The SDK body was valid, but
  // the compiler/linker resolved one symbol+offset literal 26 bytes early.
  // The verifier must use the live base, and report a failing check's values.
  const uint8_t r1[]={0x42,0x1c,0x0b,0x38,0x13,0x01,0x81,0xa0,0xc0,0x00,0x00,0x38,0x41,0x42,0x13,0x07,0x28,0x71,0x0b,0x44,0x42,0x53,0x07,0x45,0x73,0xe5,0x66,0x12,0x0c,0x28,0x41,0x52,0x12,0x07,0x1b,0x55,0x52,0x52,0x07,0x85,0x09,0x1d,0x68,0x61,0x62,0x06,0x00,0x07,0xe6,0x11,0x28,0x61};
  constexpr uintptr_t r1base=0x4021b97c,r1wrap=0x40201530,r1free=0x40238ea4;
  auto readR1=[&](uintptr_t a){assert(!(a&3));uint32_t w=0;for(unsigned i=0;i<4;++i){const auto off=a+i-r1base;if(off>=0x468&&off<0x468+sizeof(r1))w|=uint32_t(r1[off-0x468])<<(8*i);}return w;};
  assert(checkSite(r1base,r1wrap,r1free,readR1).step==0);
  assert(r1base+RET_OFF==0x4021bdfe);
  assert(bytes(r1base+RET_OFF,3,readR1)==0x0c1266);
  assert(bytes(0x4021bde4,3,readR1)==0x0b1c42);
  auto wrong=checkSite(r1base,r1wrap+4,r1free,readR1);
  assert(wrong.step==9&&wrong.address==r1base+CALL_OFF&&wrong.actual==r1wrap&&wrong.expected==r1wrap+4);
  auto wrongFree=checkSite(r1base,r1wrap,r1free+4,readR1);
  assert(wrongFree.step==15&&wrongFree.address==r1base+0x48f&&wrongFree.actual==r1free&&wrongFree.expected==r1free+4);
  assert(checkSite(r1base+1,r1wrap,r1free,readR1).step==1);
  packet(4);assert(classify(p,rd)==4);packet(6);assert(classify(p,rd)==6);
  packet(4);mem[62]=0x02;mem[63]=0x55;assert(classify(p,rd)==4);
  packet(6);mem[62]=0x02;mem[63]=0x55;assert(classify(p,rd)==6);
  packet(4);std::memset(mem+62,0,6);assert(!classify(p,rd));
  packet(6);std::memset(mem+62,0xff,6);assert(!classify(p,rd));
  packet(4);mem[56]=0xff;assert(!classify(p,rd));packet(4);mem[56+30]=192;assert(!classify(p,rd));packet(4);mem[56+6]^=1;assert(!classify(p,rd));packet(6);mem[56+53]^=1;assert(!classify(p,rd));
  packet(4);mem[14]=1;assert(!classify(p,rd));packet(4);mem[0]=1;assert(!classify(p,rd));packet(4);mem[4]^=4;assert(!classify(p,rd));packet(4);mem[10]^=1;assert(!classify(p,rd));packet(4);mem[16]=1;assert(!classify(p,rd));assert(!classify(0,rd));assert(!classify(p+1,rd));
  packet(4);mem[56+12]=8;mem[56+13]=6;assert(!classify(p,rd));packet(4);mem[56+17]=255;assert(!classify(p,rd));packet(6);mem[56+19]=255;assert(!classify(p,rd));
  packet(4);auto* b=mem+56;std::memset(b,255,6);b[12]=8;b[13]=6;b[14]=0;b[15]=1;b[16]=8;b[17]=0;b[18]=6;b[19]=4;b[20]=0;b[21]=1;assert(classify(p,rd)==7);b[21]=2;assert(!classify(p,rd));
  packet(4);std::memset(b,255,6);b[20]=b[21]=0;b[23]=17;b[30]=192;b[31]=168;b[32]=4;b[33]=255;b[36]=0;b[37]=137;b[38]=0;b[39]=64;assert(classify(p,rd)==137);b[37]=138;assert(classify(p,rd)==138);b[37]=67;assert(!classify(p,rd));b[37]=68;assert(!classify(p,rd));b[37]=137;b[20]=32;assert(!classify(p,rd));b[20]=0;b[39]=63;assert(!classify(p,rd));
  hostReader=rd;expectedPC=base+RET_OFF;Tx60::hostCaller=expectedPC;void* n=reinterpret_cast<void*>(1);void* pb=reinterpret_cast<void*>(p);
  packet(4);mem[62]=0x02;mem[63]=0x55;uint8_t before[sizeof(mem)];std::memcpy(before,mem,sizeof(mem));assert(__wrap_ieee80211_output_pbuf(n,pb)==1&&calls==0&&v4==1);assert(!std::memcmp(before,mem,sizeof(mem)));
  // Model the caller's audited ownership branch: only the clone gets restored/freed.
  assert(mem[14]==0);mem[14]++;assert(mem[14]==1);
  packet(6);mem[62]=0x06;mem[63]=0x55;assert(__wrap_ieee80211_output_pbuf(n,pb)==1&&v6==1&&calls==0);
  Tx60::hostCaller+=3;assert(__wrap_ieee80211_output_pbuf(n,pb)==17&&calls==1);Tx60::hostCaller=expectedPC;
  Tx60::hostTask=false;assert(__wrap_ieee80211_output_pbuf(n,pb)==17&&calls==2);Tx60::hostTask=true;
  packet(4);mem[56]=0xff;assert(__wrap_ieee80211_output_pbuf(n,pb)==17&&calls==3&&passed==1);
  assert(!begin(false));assert(expectedPC==0);packet(4);assert(__wrap_ieee80211_output_pbuf(n,pb)==17&&calls==4);Serial.log.clear();
  hostMillis=5000;Serial.space=0;drain();assert(Serial.log.empty());Serial.space=127;drain();assert(Serial.log.find("[M63STAT] v4=1 v6=1 pass=1 err=0")!=std::string::npos);
  std::cout<<"PASS M63 linked caller fingerprint, IPv4/IPv6 clone guards and independent source MAC, forwarding and no writes, masked bypass and report\n";
}
