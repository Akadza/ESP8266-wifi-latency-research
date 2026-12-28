#define TX60_HOST_TEST
#include "Tx60Probe.h"
#include <cassert>
#include <iostream>
uint32_t hostMillis=0;
FakeSerial Serial;
namespace Tx60 {uintptr_t hostCaller=0x40105d2f;bool hostTask=true;uintptr_t hostOutputBase=0x4021e698;}
namespace Pool61 { uintptr_t hostHead=0,hostBase=0;uint32_t hostRead32(uintptr_t){assert(false);return 0;} }
extern "C" uintptr_t __real_esf_buf_recycle(void*,uint32_t){return 0x12345678;}
static int rawOutput=0,rawPP=0;static bool nullAlloc=false,preAlloc=false,noPP=false,masked=false,wrongCaller=false;
static unsigned outCalls=0,allocCalls=0,ppCalls=0;
static void* const netif=reinterpret_cast<void*>(0x1234),*const pbuf=reinterpret_cast<void*>(0x2345),*const eb=reinterpret_cast<void*>(0x3456);
extern "C" void* __real_esf_buf_alloc(uintptr_t input,uint32_t type,uintptr_t arg3){++allocCalls;assert(input==reinterpret_cast<uintptr_t>(pbuf)&&type==1&&arg3==0x4567);return nullAlloc?nullptr:eb;}
extern "C" int32_t __real_ppTxPkt(void* b){++ppCalls;assert(b==eb);return rawPP;}
extern "C" int32_t __real_ieee80211_output_pbuf(void* n,void* p){
  ++outCalls;assert(n==netif&&p==pbuf);if(preAlloc)return rawOutput;
  Tx60::hostCaller=wrongCaller?Tx60::hostOutputBase+0x400:Tx60::hostOutputBase+0x9b;
  bool old=Tx60::hostTask;if(masked)Tx60::hostTask=false;
  void* b=__wrap_esf_buf_alloc(reinterpret_cast<uintptr_t>(p),1,0x4567);Tx60::hostTask=old;
  if(!b||noPP)return rawOutput;
  Tx60::hostCaller=Tx60::hostOutputBase+0x23f;
  int r=__wrap_ppTxPkt(b);assert(r==rawPP);return rawOutput;
}
static void resetModes(){rawOutput=rawPP=0;nullAlloc=preAlloc=noPP=masked=wrongCaller=false;Tx60::hostTask=true;}
static void reset(){resetModes();Tx60::rec=Tx60::Recorder{};Tx60::reportPhase=0;Tx60::lastReport=0;Serial=FakeSerial{};hostMillis=0;outCalls=allocCalls=ppCalls=0;}
static void submit(bool match,int32_t g){Tx60::Context x{};Syn59Probe::Packet k{0x11223344,0x55667788,54321};auto old=Tx60::rec.enter(x,match,k);Tx60::hostCaller=0x40105d2f;assert(__wrap_ieee80211_output_pbuf(netif,pbuf)==rawOutput);Tx60::rec.leave(x,old,match,g);assert(Tx60::rec.active==old);}
int main(){using namespace Tx60;
  reset();submit(false,0);assert(outCalls==1&&allocCalls==1&&ppCalls==1&&rec.c.g==0&&rec.head==0);
  submit(true,0);submit(true,0);assert(rec.c.g==2&&rec.c.o==2&&rec.c.a==2&&rec.c.p==2&&rec.c.bad==0&&rec.head==1&&rec.c.details==1);auto s=rec.queue[0];assert(s.id==1&&s.sameEb&&s.allocDelta==0x9b&&s.ppDelta==0x23f&&s.port==54321);
  Tx60::begin();Serial.space=0;drain();assert(rec.tail==0);Serial.space=127;drain();assert(rec.tail==1&&rec.c.printed==1&&Serial.log.find("[TX60] 00000001 d431 11223344 55667788")!=std::string::npos);
  resetModes();preAlloc=true;rawOutput=1;submit(true,-13);s=rec.queue[1];assert(s.glueRc==-13&&s.outputN==1&&s.outputRc==1&&s.allocN==0&&s.ppN==0&&s.flags==0);
  resetModes();nullAlloc=true;rawOutput=1;submit(true,-13);s=rec.queue[2];assert(s.allocN==1&&s.allocNull==1&&s.ppN==0&&rec.c.an==1);
  resetModes();noPP=true;rawOutput=1;submit(true,-13);s=rec.queue[3];assert(s.allocN==1&&!s.allocNull&&!s.ppN&&s.outputRc==1);
  resetModes();rawOutput=rawPP=1;submit(true,-13);s=rec.queue[4];assert(s.ppN==1&&s.ppRc==1&&s.sameEb&&rec.c.pe==1);
  resetModes();noPP=true;submit(true,0);assert(rec.head==5&&rec.c.np==4);
  resetModes();wrongCaller=true;submit(true,0);s=rec.queue[5];assert(s.allocN==0&&s.ppN==1&&(s.flags&INCONSISTENT));
  resetModes();masked=true;submit(true,0);s=rec.queue[6];assert(s.allocN==0&&s.ppN==1&&(s.flags&INCONSISTENT));
  resetModes();Context outer{};Syn59Probe::Packet k{1,2,3};auto old=rec.enter(outer,true,k);submit(false,0);assert(rec.active==&outer&&(outer.s.flags&NESTED));rec.leave(outer,old,true,-13);assert(!rec.active&&(rec.queue[7].flags&MISSING));
  reset();rawOutput=1;preAlloc=true;for(unsigned i=0;i<20;i++)submit(true,-13);assert(rec.head==16&&rec.c.lost==4&&rec.c.details==20);Serial.shortWrite=true;drain();assert(rec.tail==1&&rec.c.detailErr==1&&rec.c.printed==0&&rec.c.err==1);Serial.shortWrite=false;for(unsigned i=0;i<15;i++)drain();assert(rec.tail==16&&rec.c.printed==15&&rec.c.details==rec.c.lost+rec.c.printed+rec.c.detailErr);
  hostMillis=5000;Serial.space=0;drain();assert(reportPhase==1);Serial.space=127;drain();drain();drain();assert(reportPhase==0&&Serial.log.find("[TX60STAT] g=20 ge=20")!=std::string::npos&&Serial.log.find("[TX60DETAIL] g=20 total=20 writeerr=1")!=std::string::npos);
  reset();rec.head=rec.tail=UINT32_MAX-1;rawOutput=1;preAlloc=true;for(int i=0;i<3;i++)submit(true,-13);assert(rec.head-rec.tail==3);for(int i=0;i<3;i++)drain();assert(rec.head==rec.tail&&rec.c.printed==3);
  reset();rec.allDetails=true;submit(true,0);submit(true,0);
  assert(rec.head==2&&rec.c.details==2&&rec.queue[1].id==2);
  std::cout<<"TX60 host fixture PASS: forwarding, success, 4 failure stages, missing/invalid caller, masked calls, nested scope, backpressure, write failure, overflow, wrap and reporting\n";
}
