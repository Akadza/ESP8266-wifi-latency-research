#pragma once
#include "M76Probe.h"
#include "M79Core.h"
namespace M79 {
#ifndef TX60_HOST_TEST
static Ring ring;
static Capture captures[2];
static uint32_t capHead,capTail;
static volatile uint32_t enabled,activeMask;
static uint32_t instances,root,beacon,currentBase;
static uint32_t armSeq[8],counter,slowN,baselineN,lost,sent,err,lastReport,lastPoll,lastStates,lastHead,lastOwner,lastHardware,lastBeacon;
static uint32_t lastTbttCycle,lastTbttDelay;
static bool tbttKnown;
static uint8_t phase;
static bool haveSample;
static inline __attribute__((always_inline)) uint32_t lock(){uint32_t ps;asm volatile("rsil %0, 15":"=a"(ps)::"memory");return ps;}
static inline __attribute__((always_inline)) void unlock(uint32_t ps){asm volatile("wsr.ps %0; rsync"::"a"(ps):"memory");}
static inline __attribute__((always_inline)) uint32_t cycles(){uint32_t x;asm volatile("rsr.ccount %0":"=a"(x)::"memory");return x;}
static inline __attribute__((always_inline)) uint32_t rd(uint32_t p){return *reinterpret_cast<volatile const uint32_t*>(p);}
static inline __attribute__((always_inline)) uint32_t queueStates(){
 uint32_t s=0;for(unsigned i=0;i<8;i++)s|=((rd(instances+36U*i+16)>>8)&15U)<<(4*i);return s;
}
static inline __attribute__((always_inline)) uint32_t owner(unsigned q){
 return q<8&&((rd(instances+q*36U+16)>>8)&255U)?rd(instances+q*36U):0;
}
static inline __attribute__((always_inline)) void eventLocked(unsigned kind,unsigned q,uint32_t p,uint32_t a,uint32_t b,uint32_t ps,uint32_t c){
 ring.add(c,p,a,b,queueStates(),kind|((q&255U)<<8)|((ps&31U)<<16));
}
static inline __attribute__((always_inline)) void event(unsigned kind,unsigned q,uint32_t p,uint32_t a,uint32_t b){
 if(!enabled)return;uint32_t ps=lock();uint32_t c=cycles();if(kind==Tbtt){lastTbttCycle=c;lastTbttDelay=a;tbttKnown=true;}eventLocked(kind,q,p,a,b,ps,c);unlock(ps);
}
extern "C" IRAM_ATTR __attribute__((noinline)) void m79_irq(unsigned kind,unsigned q,uint32_t a,uint32_t b){
 if(!enabled)return;uint32_t ps=lock();uint32_t p=0;
 if(kind==Success||kind==Error||kind==AckTimeout||kind==RtsError){
  q=rd(currentBase)&255U;if(q<8)p=rd(currentBase+40);
 }else{if(kind==Start&&q==10)q=rd(currentBase)&255U;p=owner(q);}
 eventLocked(kind,q,p,a,b,ps,cycles());unlock(ps);
}
extern "C" IRAM_ATTR __attribute__((noinline)) void m79_frame(unsigned kind,unsigned q,uint32_t p,uint32_t a){
 if(!enabled)return;uint32_t ps=lock();uint32_t d=0xffffffffU;
 a=0xffffffffU;
 if(dram(p,40)){uint32_t t=rd(p+36);if(dram(t,4))d=rd(t);
  const uint32_t h=rd(p+16);if(dram(h,4))a=rd(h);
 }
 eventLocked(kind,q,p,a,d,ps,cycles());unlock(ps);
}
extern "C" void m79_active() asm("lmacIsActive");
static bool begin(){
 if(!M76::layout.valid()||ESP.getCpuFreqMHz()!=80)return false;
 instances=M76::layout.instances;currentBase=instances-48U;root=M76::layout.root;beacon=M76::layout.beacon;
 if(!dram(currentBase,336)||!dram(instances,288)||!dram(root,4)||!dram(beacon,4)||!dram(rd(root),0x16c))return false;
 uintptr_t actual=0;if(!M67::literal(reinterpret_cast<uintptr_t>(&m79_active),0,0x31,actual)||actual!=currentBase)return false;
 lastReport=millis();enabled=1;
 Serial.println("[M79GATE] ok=1 journal=64 ccount=80 cca_nav=unknown");
 Serial.println("[M79READY] v=1");return true;
}
static void sample(bool force=false);
static void arm(unsigned slot,uint32_t gen,uint32_t p,uint32_t c){
 if(!enabled||slot>=8)return;
 uint32_t ps=lock();armSeq[slot]=ring.head;haveSample=false;activeMask|=1U<<slot;
 eventLocked(Arm,slot,p,gen,c,ps,cycles());
 if(tbttKnown)eventLocked(Tbtt,254,lastTbttCycle,lastTbttDelay,0,ps,cycles());unlock(ps);sample(true);
}
static void finish(unsigned slot,uint32_t gen,uint32_t base,uint32_t us,uint32_t end){
 if(!enabled||slot>=8)return;
 sample(true);uint32_t ps=lock();activeMask&=~(1U<<slot);
 eventLocked(End,slot,0,gen,end,ps,cycles());
 const uint32_t span=end-base;const bool slow=span>=1600000U;
 const bool control=(++counter&511U)==0;
 if(!slow&&!control){unlock(ps);return;}
 if(slow)++slowN;else ++baselineN;
 if(capHead-capTail>=2){++lost;unlock(ps);return;}
 auto& frozen=captures[capHead&1U];
 const uint32_t head=ring.head,arm=armSeq[slot];
 unsigned n=extent(head,arm,slow);if(head<CAP&&n>head)n=head;
 const uint32_t first=head-n;
 frozen.gen=gen;frozen.base=base;frozen.us=us;frozen.span=span;frozen.first=first;frozen.head=head;frozen.arm=arm;
 frozen.slot=uint8_t(slot);frozen.count=uint8_t(n);frozen.flags=uint8_t((slow?1:0)|((head-arm>CAP)?2:0));
 for(unsigned i=0;i<n;++i)frozen.items[i]=ring.items[(first+i)&(CAP-1)];
 ++capHead;unlock(ps);
}
static void cancel(unsigned slot){if(slot<8){uint32_t ps=lock();activeMask&=~(1U<<slot);unlock(ps);}}
static void sample(bool force){
 if(!enabled||!activeMask)return;
 uint32_t now=micros();if(!force&&now-lastPoll<1000)return;lastPoll=now;
 // The SDK's wDev_EnableTransmit/DisableTransmit use a read-modify-write
 // of these queue control words. Read only, never acknowledge interrupts.
 // Linked gate asserts base, stride, offset and mask in the original code.
 uint32_t ps=lock();const uint32_t ctx=rd(root);
 if(!dram(ctx,0x16c)){unlock(ps);return;}
 uint32_t states=queueStates(),head=rd(ctx+5U*32U+24U),own=owner(5),hw=0,bc=rd(beacon);
 for(unsigned q=0;q<8;q++)hw|=(rd(0x3ff20a00U+0x3c4U-24U*q)>>30)<<(q*2U);
 if(!haveSample||states!=lastStates||head!=lastHead||own!=lastOwner||hw!=lastHardware||bc!=lastBeacon){
  eventLocked(QueueState,5,head,own,hw,ps,cycles());
  // Raw beacon state accompanies changed queue state, using a distinct event.
  eventLocked(QueueState,254,0,bc,0,ps,cycles());
  haveSample=true;lastStates=states;lastHead=head;lastOwner=own;lastHardware=hw;lastBeacon=bc;
 }
 unlock(ps);
}
static void drain(){
 if(!enabled)return;char b[128];int n;
 if(capHead!=capTail){
  const auto& frozen=captures[capTail&1U];
  if(!phase)n=snprintf(b,sizeof(b),"[M79CAP] %u %08lx %08lx %08lx %08lx %08lx %08lx %08lx %u %u\n",unsigned(frozen.slot),(unsigned long)frozen.gen,(unsigned long)frozen.base,(unsigned long)frozen.us,(unsigned long)frozen.span,(unsigned long)frozen.first,(unsigned long)frozen.head,(unsigned long)frozen.arm,unsigned(frozen.count),unsigned(frozen.flags));
  else{const Entry& e=frozen.items[phase-1];n=snprintf(b,sizeof(b),"[M79EV] %08lx %08lx %08lx %08lx %08lx %08lx %08lx\n",(unsigned long)(frozen.first+phase-1),(unsigned long)e.cycle,(unsigned long)e.tag,(unsigned long)e.p,(unsigned long)e.a,(unsigned long)e.b,(unsigned long)e.states);}
  auto rc=Pool61::send(b,n,sizeof(b));if(rc==Pool61::WAIT)return;
  if(rc==Pool61::WRITE_ERROR){++err;++capTail;phase=0;}else if(++phase>frozen.count){++sent;++capTail;phase=0;}return;
 }
 if(millis()-lastReport<5000)return;
 n=snprintf(b,sizeof(b),"[M79STAT] targets=%lu slow=%lu baseline=%lu sent=%lu lost=%lu err=%lu events=%lu pending=%u\n",(unsigned long)counter,(unsigned long)slowN,(unsigned long)baselineN,(unsigned long)sent,(unsigned long)lost,(unsigned long)err,(unsigned long)ring.head,unsigned(capHead-capTail));
 auto rc=Pool61::send(b,n,sizeof(b));if(rc!=Pool61::WAIT){lastReport=millis();if(rc==Pool61::WRITE_ERROR)++err;}
}
#else
static bool begin(){return true;}
static void arm(unsigned,uint32_t,uint32_t,uint32_t){}
static void finish(unsigned,uint32_t,uint32_t,uint32_t,uint32_t){}
static void cancel(unsigned){}
static void sample(){}
static void drain(){}
#endif
}
#ifndef TX60_HOST_TEST
// The FIQ dispatch calls are from wdev.o to lmac.o, with arguments verified
// at the call sites. Do not invent a queue index for handlers without one.
#define M79_QHOOK(name,kind) \
extern "C" void __real_##name(uint32_t); \
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_##name(uint32_t q){M79::m79_irq(M79::kind,q,q,0);__real_##name(q);}
M79_QHOOK(lmacProcessTXStartData,Start)
M79_QHOOK(lmacProcessAckTimeout,AckTimeout)
M79_QHOOK(lmacProcessCtsTimeout,CtsTimeout)
M79_QHOOK(lmacProcessRtsStart,RtsStart)
#undef M79_QHOOK
extern "C" void __real_lmacProcessTxSuccess(uint32_t,uint32_t);
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_lmacProcessTxSuccess(uint32_t q,uint32_t a){M79::m79_irq(M79::Success,q,q,a);__real_lmacProcessTxSuccess(q,a);}
extern "C" void __real_lmacProcessTxRtsError(uint32_t,uint32_t);
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_lmacProcessTxRtsError(uint32_t a,uint32_t q){M79::m79_irq(M79::RtsError,q,a,q);__real_lmacProcessTxRtsError(a,q);}
extern "C" void __real_lmacProcessTxError(uint32_t);
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_lmacProcessTxError(uint32_t a){M79::m79_irq(M79::Error,255,a,0);__real_lmacProcessTxError(a);}
#define M79_GLOBAL(name,kind) \
extern "C" void __real_##name(); \
extern "C" IRAM_ATTR __attribute__((noinline)) void __wrap_##name(){M79::m79_irq(M79::kind,255,0,0);__real_##name();}
M79_GLOBAL(lmacProcessAllTxTimeout,AllTimeout)
M79_GLOBAL(lmacProcessCollisions,Collision)
#undef M79_GLOBAL
extern "C" uint32_t __real_lmacIsIdle(uint32_t);
extern "C" IRAM_ATTR __attribute__((noinline)) uint32_t __wrap_lmacIsIdle(uint32_t q){uint32_t r=__real_lmacIsIdle(q);M79::m79_irq(M79::Idle,q,r,0);return r;}
extern "C" uint32_t __real_wDev_GetTxqCollisions();
extern "C" IRAM_ATTR __attribute__((noinline)) uint32_t __wrap_wDev_GetTxqCollisions(){uint32_t r=__real_wDev_GetTxqCollisions();M79::m79_irq(M79::Collision,254,r,0);return r;}
extern "C" uint32_t __real_wDev_Get_Next_TBTT();
extern "C" __attribute__((noinline)) uint32_t __wrap_wDev_Get_Next_TBTT(){
 uint32_t r=__real_wDev_Get_Next_TBTT();M79::event(M79::Tbtt,255,0,r,0);return r;
}
#endif
