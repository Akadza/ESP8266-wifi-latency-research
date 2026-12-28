#pragma once
#include "M77Probe.h"
#include "M78Core.h"
#include "M79Probe.h"
namespace M78 {
#ifndef TX60_HOST_TEST
// Zero-init fixed DRAM, validated addresses before enabling. No dynamic memory,
// UART, RTOS, MMIO or flash access in the four IRAM boundary wrappers.
static volatile Live live[8];
static volatile uintptr_t pointers[8],instances;
static volatile uint32_t enabled;
static Journal journal;
static uint32_t armed=0,finished=0,over=0,bad=0,sent=0,err=0,invalid=0,lastReport=0;
static inline __attribute__((always_inline)) uint32_t lock(){
 uint32_t ps;asm volatile("rsil %0, 15":"=a"(ps)::"memory");return ps;
}
static inline __attribute__((always_inline)) void unlock(uint32_t ps){
 asm volatile("wsr.ps %0; rsync"::"a"(ps):"memory");
}
static inline __attribute__((always_inline)) uint32_t cycles(){
 uint32_t c;asm volatile("rsr.ccount %0":"=a"(c)::"memory");return c;
}
static inline __attribute__((always_inline)) void recordLocked(uintptr_t p,unsigned stage,uint32_t ps,uint32_t now){
 if(p)for(unsigned i=0;i<8;i++){
  if(p==pointers[i]){
   auto& l=live[i];if(l.active)mark(l.stage[stage],now-l.base,ps);
   break;
  }
 }
}
static inline __attribute__((always_inline)) void record(uintptr_t p,unsigned stage){
 if(!enabled||!p)return;
 uint32_t ps=lock();recordLocked(p,stage,ps,cycles());unlock(ps);
}
static bool begin(){
 if(ESP.getCpuFreqMHz()!=80||!Pool61::ready()||!Pool61::rec.layout.valid()||!M76::layout.valid())return false;
 for(unsigned i=0;i<8;i++)pointers[i]=Pool61::rec.layout.base+i*Pool61::STRIDE;
 instances=M76::layout.instances;lastReport=millis();enabled=1;
 Serial.println("[M78GATE] ok=1 ccount=80");Serial.println("[M78READY] v=1");return true;
}
static void arm(M65::PpToken t,uintptr_t p){
 if(!enabled||t.slot<0||t.slot>=8||p!=pointers[t.slot])return;
 const auto& m=M66::journal.live[t.slot];
 if(!m.present||m.generation!=t.gen||m.meta.group!=M66::Individual||m.meta.protocol!=6||m.meta.sourcePort!=80)return;
 M77::Identity id{m.meta.tcpSeq,m.meta.tcpAck,m.meta.destPort,m.meta.ipId,m.meta.tcpPayload,m.meta.tcpFlags,bool(m.meta.valid&M66::TcpIdentity)};
 if(!M77::track(id))return;
 auto& l=live[t.slot];
 if(l.active&&l.gen==t.gen)return;
 const uint32_t ps=lock();
 if(l.active)++over;
 l.active=0;unlock(ps);
 for(unsigned i=0;i<Stages;i++){l.stage[i].first=0;l.stage[i].last=0;l.stage[i].count=0;l.stage[i].context=0;}
 l.gen=t.gen;l.us=micros();l.base=cycles();
 const uint32_t ps2=lock();l.active=1;unlock(ps2);M79::arm(unsigned(t.slot),t.gen,uint32_t(p),l.base);++armed;
}
static void finish(M65::PpToken t){
 if(!enabled||t.slot<0||t.slot>=8)return;
 auto& l=live[t.slot];
 if(!l.active)return;
 const uint32_t ps=lock();
 if(l.gen!=t.gen){l.active=0;unlock(ps);M79::cancel(unsigned(t.slot));++bad;return;}
 const uint32_t end=cycles();l.active=0;unlock(ps);
 M79::finish(unsigned(t.slot),t.gen,l.base,l.us,end);
 Event e{};e.slot=uint8_t(t.slot);e.gen=t.gen;e.us=l.us;e.span=end-l.base;
 for(unsigned i=0;i<Stages;i++){
  e.first[i]=l.stage[i].first;e.count[i]=l.stage[i].count;
  e.context|=(l.stage[i].context&3U)<<(2*i);
 }
 e.lastEnable=l.stage[Enable].last;
 e.valid=plausible(e,micros()-e.us);if(!e.valid)++invalid;
 ++finished;journal.push(e);
}
static void drain(){
 if(!enabled)return;
 char b[128];int n=0;
 if(journal.tail!=journal.head){
  const auto& e=journal.events[journal.tail%Journal::CAP];
  n=snprintf(b,sizeof(b),"[M78TX] %u %08lx %08lx %08lx %08lx %08lx %08lx %08lx %08lx %02x %02x %02x %02x %02x %u\n",
   unsigned(e.slot),(unsigned long)e.gen,(unsigned long)e.us,(unsigned long)e.span,
   (unsigned long)e.first[Fetch],(unsigned long)e.first[Lmac],(unsigned long)e.first[Enable],(unsigned long)e.lastEnable,(unsigned long)e.first[Done],
   unsigned(e.count[Fetch]),unsigned(e.count[Lmac]),unsigned(e.count[Enable]),unsigned(e.count[Done]),unsigned(e.context),unsigned(e.valid));
  auto rc=Pool61::send(b,n,sizeof(b));if(rc==Pool61::WAIT)return;++journal.tail;if(rc==Pool61::SENT)++sent;else ++err;return;
 }
 if(uint32_t(millis()-lastReport)<5000)return;
 n=snprintf(b,sizeof(b),"[M78STAT] arm=%lu done=%lu sent=%lu lost=%lu err=%lu over=%lu bad=%lu inv=%lu q=%lu\n",
  (unsigned long)armed,(unsigned long)finished,(unsigned long)sent,(unsigned long)journal.lost,(unsigned long)err,(unsigned long)over,(unsigned long)bad,(unsigned long)invalid,(unsigned long)(journal.head-journal.tail));
 auto rc=Pool61::send(b,n,sizeof(b));if(rc!=Pool61::WAIT){lastReport=millis();if(rc==Pool61::WRITE_ERROR)++err;}
}
#else
static bool begin(){return true;}
static void arm(M65::PpToken,uintptr_t){}
static void finish(M65::PpToken){}
static void drain(){}
#endif
}
#ifndef TX60_HOST_TEST
extern "C" void* __real_ppFetchTxQFirstAvail(uint32_t);
extern "C" void __real_lmacTxFrame(void*,uint32_t);
extern "C" void __real_wDev_EnableTransmit(uint32_t,uint32_t,uint32_t);
extern "C" void __real_ppEnqueueTxDone(void*);
extern "C" IRAM_ATTR __attribute__((noinline)) void* __wrap_ppFetchTxQFirstAvail(uint32_t q){
 void* p=__real_ppFetchTxQFirstAvail(q);
 M79::m79_frame(M79::Fetch,q,uint32_t(reinterpret_cast<uintptr_t>(p)),0);M78::record(reinterpret_cast<uintptr_t>(p),M78::Fetch);return p;
}
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_lmacTxFrame(void* p,uint32_t q){
 M79::m79_frame(M79::Lmac,q,uint32_t(reinterpret_cast<uintptr_t>(p)),0);M78::record(reinterpret_cast<uintptr_t>(p),M78::Lmac);__real_lmacTxFrame(p,q);
}
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_wDev_EnableTransmit(uint32_t q,uint32_t a3,uint32_t a4){
 M79::m79_irq(M79::Enable,q,a3,a4);
 if(M78::enabled&&q<8){
  const uint32_t ps=M78::lock();
  const auto* inst=reinterpret_cast<volatile const uint32_t*>(M78::instances+36U*q);
  if((inst[1]&255U)==q&&((inst[4]>>8)&255U)!=0)M78::recordLocked(inst[0],M78::Enable,ps,M78::cycles());
  M78::unlock(ps);
 }
 __real_wDev_EnableTransmit(q,a3,a4);
}
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_ppEnqueueTxDone(void* p){
 M79::m79_frame(M79::Done,255,uint32_t(reinterpret_cast<uintptr_t>(p)),0);M78::record(reinterpret_cast<uintptr_t>(p),M78::Done);__real_ppEnqueueTxDone(p);
}
#endif
