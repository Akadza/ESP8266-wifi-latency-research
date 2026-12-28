#define TX60_HOST_TEST
#include "Tx60Probe.h"
#include <cassert>
#include <map>
#include <iostream>
uint32_t hostMillis=0;
FakeSerial Serial;
static std::map<uintptr_t,uint32_t> mem;
namespace Tx60 {uintptr_t hostCaller=0x4021e824+0x9b;bool hostTask=true;uintptr_t hostOutputBase=0x4021e824;}
namespace Pool61 {
uintptr_t hostHead=0x3ffe9800,hostBase=hostHead+0x20;
uint32_t hostRead32(uintptr_t p){assert(!(p&3));return mem.at(p);}
}
static unsigned aCalls=0,pCalls=0,rCalls=0;
extern "C" void* __real_esf_buf_alloc(uintptr_t,uint32_t,uintptr_t){++aCalls;uint32_t p=mem.at(Pool61::hostHead);if(p)mem[Pool61::hostHead]=mem.at(p+32);return reinterpret_cast<void*>(uintptr_t(p));}
extern "C" uintptr_t __real_esf_buf_recycle(void* p,uint32_t){++rCalls;const auto a=reinterpret_cast<uintptr_t>(p);mem[a+32]=mem[Pool61::hostHead];mem[Pool61::hostHead]=uint32_t(a);return 0xabcdef01U;}
extern "C" int32_t __real_ieee80211_output_pbuf(void*,void*){return 17;}
extern "C" int32_t __real_ppTxPkt(void* eb){++pCalls;mem[M65::queueLayout.array]=uint32_t(reinterpret_cast<uintptr_t>(eb));mem[M65::queueLayout.control]=0x00010100;return 0;}
int main(){
 using namespace Pool61;
 const auto p=hostBase;mem[hostHead]=p;
 for(unsigned i=0;i<8;i++)mem[p+i*40+32]=i<7?p+(i+1)*40:0;
 begin(true);assert(ready());
 M65::queueLayout={0x3ffea45c,0x3ffea630,0x3ffee4d0};mem[M65::queueLayout.control]=0;mem[M65::queueLayout.beacon]=0;
 assert(M65::begin());
 const uintptr_t pb=0x3ffe9000,payload=0x3ffe9100;
 for(unsigned i=0;i<16;++i)mem[payload+4*i]=0;
 mem[pb+4]=payload;mem[pb+8]=64|(64<<16);mem[payload]=0xffffffff;mem[payload+4]=0x0102ffff;mem[payload+8]=0;mem[payload+12]=0x00450008;mem[payload+16]=0;mem[payload+20]=0x11000000;
 hostMillis=1;auto eb=__wrap_esf_buf_alloc(pb,1,0);assert(eb==reinterpret_cast<void*>(p));assert(M65::trace.slots[0].meta.group==2);
 mem[p+36]=0x3fff0400; for(unsigned i=0;i<20;i+=4)mem[0x3fff0400+i]=i; assert(M68::read(p,hostRead32).valid); assert(!M68::read(0x3ffffffc,hostRead32).valid); mem[p+20]=90<<16;assert(__wrap_ppTxPkt(eb)==0);assert(M65::trace.slots[0].ppDone);
 hostMillis=2;M65::sample();hostMillis=100;mem[M65::queueLayout.beacon]=0x00020100;M65::sample();
 mem[M65::queueLayout.control]=0x00010001;hostMillis=201;assert(__wrap_esf_buf_recycle(eb,2)==0xabcdef01U);
 assert(M65::trace.head==1&&M65::trace.events[0].age==200000&&M65::trace.events[0].life.qSamples==2&&aCalls==1&&pCalls==1&&rCalls==1);
 Serial.space=0;M65::drain();assert(M65::phase==0&&M65::trace.tail==0);
 Serial.space=127;M65::drain();M65::drain();M65::drain();assert(M65::printed==1&&M65::trace.tail==1&&M65::phase==0);
 assert(Serial.log.find("[M65LIFE] 0 00000001 000003e8 00030d40")!=std::string::npos);assert(Serial.log.find("[M65PP]")!=std::string::npos&&Serial.log.find("[M65Q]")!=std::string::npos);
 // No new reads or M65 updates in masked context; SDK ABI still forwarded.
 Tx60::hostTask=false;assert(__wrap_esf_buf_alloc(1,1,0)==eb);assert(M65::trace.completed==1&&aCalls==2);assert(__wrap_esf_buf_recycle(eb,2)==0xabcdef01U&&rCalls==2);Tx60::hostTask=true;
 // A short write is accounted, not treated as a full event.
 hostMillis=202;assert(__wrap_esf_buf_alloc(pb,1,0)==eb);hostMillis=260;assert(__wrap_esf_buf_recycle(eb,1)==0xabcdef01U);Serial.shortWrite=true;M65::drain();assert(M65::writeErr==1&&M65::trace.tail==2&&M65::phase==0);
 // Unaligned prefix and short segment: only aligned DRAM reads; no chain read.
 const uintptr_t pb2=0x3ffe9200,p2=0x3fffffed;
 mem[pb2+4]=p2;mem[pb2+8]=64|(14<<16);
 for(uintptr_t v=p2&~uintptr_t(3);v<0x40000000;v+=4)mem[v]=0;
 const uintptr_t et=p2+12;
 mem[et&~uintptr_t(3)]=8u<<((et&3)*8);
 assert(M66::checkedPrefix(pb2,hostRead32).valid==M66::L2);
 mem[pb2+8]=64|(64<<16);assert(!M66::checkedPrefix(pb2,hostRead32).valid);
 mem[pb2+8]=13|(14<<16);assert(!M66::checkedPrefix(pb2,hostRead32).valid);
 // Full pool, exact failure record, saved generations, queued mask, recovery.
 mem[M65::queueLayout.control]=0;hostMillis=270;
 for(unsigned i=0;i<8;++i)assert(__wrap_esf_buf_alloc(pb,1,0));
 mem[M65::queueLayout.control]=0x00010100;mem[M65::queueLayout.array]=p;
 assert(!__wrap_esf_buf_alloc(pb,1,0));
 assert(M66::journal.used==1&&M66::journal.records[0].matched==255);
 assert(M66::journal.records[0].queueValid&&M66::journal.records[0].queueMask==1);
 assert(M66::journal.records[0].attempted.group==M66::Broadcast);
 assert(M66::info[0].id==rec.c.f);
 Serial.shortWrite=false;Serial.space=0;M66::drain();assert(M66::phase==0);
 Serial.space=127;for(unsigned i=0;i<19;++i)M66::drain();
 assert(M66::sent==1&&Serial.log.find("[M66FAIL]")!=std::string::npos&&Serial.log.find("[M66PKT]")!=std::string::npos);
 assert(__wrap_esf_buf_recycle(reinterpret_cast<void*>(p),1)==0xabcdef01U);
 assert(M66::journal.records[0].slots[0].present&&!M66::journal.live[0].present);
 // Full adapter fixture: stable and compact SYN observations are drained
 // without blocking; invalid forced samples remain explicitly invalid.
 M67::layout={0x3ffee000,0x3ffe8048};
 const uintptr_t ic=M67::layout.ic,vap=0x3fff0000,rx=0x3fff0200;
 mem[ic+20]=vap;mem[M67::layout.rxRoot]=rx;mem[rx+0x130]=0;mem[rx+0x134]=rx+0x130;
 mem[ic+0x1cc]=0;mem[ic+0x1d0]=ic+0x1cc;mem[vap+156]=0;mem[vap+160]=0;
 assert(M67::begin());M67::sample(1,111);M67::sample(2,111);
 assert(M67::state.head==2&&!M67::state.ring[0].compact&&M67::state.ring[1].compact);
 Serial.space=0;M67::drain();assert(M67::state.tail==0);
 Serial.space=127;for(unsigned i=0;i<4;i++)M67::drain();
 assert(M67::state.tail==2&&M67::state.printed==2);
 assert(Serial.log.find("[M67STATE]")!=std::string::npos&&Serial.log.find("[M67NODE]")!=std::string::npos&&Serial.log.find("[M67OBS]")!=std::string::npos);
 mem[ic+20]=0;M67::sample(2,112);assert(!M67::state.ring[2].view.valid);
 M67::drain();assert(M67::state.invalid==1&&M67::state.tail==3);
 // Short successful SYN lifecycle now emits a single M67TX record.
 M65::trace.alloc(0,777,1000,{},0x1234,333);
 M65::trace.pp(0,777,1010,96,0x2345);M65::trace.ppResult(0,777,0);
 M65::trace.recycle(0,777,20,1,0x3456);
 M65::drain();assert(Serial.log.find("[M67TX] 0000014d")!=std::string::npos);
 // New M76 slow record: actual nonblocking drain and lost-write accounting.
 M76::enabled=true;
 M76::rec.start(0,901,1000);M76::rec.returned(0,901,2000,0);
 M76::View v{};v.valid=true;v.queued=1;v.queueIndex[0]=1;
 M76::rec.observe(v,3000,1);M76::rec.finish(0,901,42000,41000,1,0x40201234);
 Serial.space=0;M76::drain();assert(M76::rec.tail==0&&M76::phase==0);
 Serial.space=127;M76::drain();M76::drain();M76::drain();
 assert(M76::sent==1&&M76::rec.tail==1&&Serial.log.find("[M76TX] 0 00000385")!=std::string::npos);
 assert(Serial.log.find("[M76Q]")!=std::string::npos&&Serial.log.find("[M76OBS]")!=std::string::npos);
 M76::rec.start(0,902,1000);M76::rec.finish(0,902,42000,41000,1,0);
 Serial.shortWrite=true;M76::drain();assert(M76::errors==1&&M76::rec.tail==2);
 Serial.shortWrite=false;
 // M77 drains only complete lines, handles unavailable/short UART writes.
 M77::begin();M77::Event e{};e.kind=M77::TX;e.tx.id={0xffffffffu,0xffffffffu,65535,65535,1460,0x18,true};e.tx.valid=true;e.tx.gen=0xffffffffu;e.tx.start=0xffffffffu;e.tx.finish=0xffffffffu;e.tx.slot=7;e.tx.type=1;e.tx.w0=e.tx.w4=e.tx.w12=0xffffffffu;
 assert(M77::j.push(e));Serial.space=0;Serial.shortWrite=false;M77::drain();assert(M77::j.tail==0);Serial.space=127;M77::drain();assert(M77::sent==1&&M77::err==0&&Serial.log.find("[M77TX] 7 ffffffff ffff ffff")!=std::string::npos);
 M77::app(50000,1,2,3,4,1072,true);Serial.shortWrite=true;M77::drain();assert(M77::err==1&&M77::j.tail==2);Serial.shortWrite=false;
 std::cout<<"PASS M65 active wrappers, sample/age, generation, masked bypass, ABI return, backpressure and write error\n";
}
