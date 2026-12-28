#define TX60_HOST_TEST
#include "Tx60Probe.h"
#include <cassert>
#include <iostream>
uint32_t hostMillis=0;
FakeSerial Serial;
namespace Tx60 {uintptr_t hostCaller=0x40105d2f;bool hostTask=true;uintptr_t hostOutputBase=0x4021ec3c;}
namespace Pool61 {
uintptr_t hostHead=0x3ffe9630,hostBase=hostHead+0x20;
uint32_t h=0,next[8]{};
uint32_t hostRead32(uintptr_t p){if(p==hostHead)return h;assert(p>=hostBase+NEXT);uintptr_t d=p-hostBase-NEXT;assert(d%STRIDE==0&&d/STRIDE<N);return next[d/STRIDE];}
}
static unsigned aCalls=0,rCalls=0;
extern "C" void* __real_esf_buf_alloc(uintptr_t p,uint32_t t,uintptr_t a3){++aCalls;assert(p==0x1234&&a3==0x5678&&t==1);uint32_t v=Pool61::h;if(v)Pool61::h=Pool61::next[(v-Pool61::hostBase)/40];return reinterpret_cast<void*>(uintptr_t(v));}
extern "C" uintptr_t __real_esf_buf_recycle(void* p,uint32_t t){++rCalls;assert(t==1||t==2||t==5);if(t==1||t==2){auto j=(reinterpret_cast<uintptr_t>(p)-Pool61::hostBase)/40;assert(j<8);Pool61::next[j]=Pool61::h;Pool61::h=uint32_t(reinterpret_cast<uintptr_t>(p));}return 0xabcdef01U;}
extern "C" int32_t __real_ieee80211_output_pbuf(void*,void*){return 17;}
extern "C" int32_t __real_ppTxPkt(void*){return -7;}
int main(){using namespace Pool61;
  h=hostBase;for(unsigned i=0;i<8;i++)next[i]=i<7?hostBase+(i+1)*40:0;
  begin(true);assert(ready()&&rec.busy==0&&Serial.log.find("free=ff busy=00 flags=00 enabled=1")!=std::string::npos);
  for(unsigned i=0;i<8;i++){hostMillis=100+i;Tx60::hostCaller=0x4021ecd7;assert(__wrap_esf_buf_alloc(0x1234,1,0x5678)==reinterpret_cast<void*>(hostBase+i*40));}
  assert(rec.busy==255&&rec.ageKnown==255&&rec.c.peak==8&&aCalls==8);
  hostMillis=110;Tx60::Context x{};Syn59Probe::Packet k{1,2,1234};Tx60::rec.enter(x,true,k);x.insideOutput=true;x.input=0x1234;Tx60::hostCaller=Tx60::hostOutputBase+0x9b;
  assert(!__wrap_esf_buf_alloc(0x1234,1,0x5678));assert(rec.c.f==1&&rec.queue[0].synId==1&&x.s.allocNull==1&&rec.queue[0].actual.mask==0);Tx60::rec.active=nullptr;
  Serial.space=0;drain();assert(detailPhase==0&&rec.tail==0);Serial.space=127;
  for(unsigned i=0;i<10;i++){drain();}assert(rec.c.printed==1&&rec.tail==1&&detailPhase==0);
  assert(Serial.log.find("[POOL61FAIL] 00000001 0001adb0 00000001")!=std::string::npos);
  assert(Serial.log.find("[POOL61SLOT] 00000001 7 ")!=std::string::npos);
  hostMillis=125;Tx60::hostCaller=0x402360cb;assert(__wrap_esf_buf_recycle(reinterpret_cast<void*>(hostBase),2)==0xabcdef01U);assert(rec.c.r==1&&rec.slots[0].lastAge==25000&&rec.busy==254&&rCalls==1);
  Tx60::hostTask=false;assert(__wrap_esf_buf_alloc(0x1234,1,0x5678)==reinterpret_cast<void*>(hostBase));assert(aCalls==10&&rec.c.a==9&&rec.busy==254);Tx60::hostTask=true;
  hostMillis=5000;drain();drain();drain();drain();drain();drain();drain();drain();drain();assert(Serial.log.find("[POOL61REC] 0 0001e848 402360cb 000061a8 1 2 0")!=std::string::npos);assert(rec.c.mismatch==1&&reportPhase==0&&Serial.log.find("diff=00000001")!=std::string::npos);
  assert(__wrap_esf_buf_recycle(reinterpret_cast<void*>(hostBase+8*40),5)==0xabcdef01U&&rec.c.r==1&&rCalls==2);
  assert(__wrap_esf_buf_alloc(0x1234,1,0x5678)==nullptr);Serial.shortWrite=true;drain();assert(rec.c.writeErr==1&&rec.tail==2&&detailPhase==0);Serial.shortWrite=false;
  hostMillis=10000;drain();drain();drain();drain();drain();drain();assert(Serial.log.find("err=00000001")!=std::string::npos);
  // Check new report emission and independent suspect priority/backpressure.
  for(unsigned i=0;i<10;i++)drain();
  assert(Serial.log.find("[POOL62FULL] in=00000001 out=00000001 total=00004650 max=00004650")!=std::string::npos);
  assert(Serial.log.find("[POOL62AGES] 000061a8")!=std::string::npos);
  rec.alloc(0,hostMillis*1000u,0x4021ecd7,0,hostRead32,0,0x40000001);
  assert(rec.suspectPending==2);Serial.space=0;drain();assert(rec.suspectPending==2);
  Serial.space=127;drain();assert(rec.suspectPending==0&&Serial.log.find("[POOL62SUS] k=1")!=std::string::npos);
  std::cout<<"POOL61 wrapper PASS: ABI fixture, global alloc, matched SYN failure, frozen 10-line record, backpressure, recycle return, masked coverage gap, write error\n";
}
