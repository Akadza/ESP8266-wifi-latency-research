#pragma once
#include "M66Probe.h"
#ifndef TX60_HOST_TEST
extern "C" int32_t __real_ppTxPkt(void*);
#endif
namespace M68 {
struct Raw { uint32_t ptr=0,w0=0,w4=0,w12=0,w16=0; bool valid=false; };
template<class R> static Raw read(uintptr_t p,R rd){
  Raw r{}; if((p&3)||!M65::dram(p,40))return r;
  uintptr_t q=rd(p+36); if((q&3)||!M65::dram(q,20))return r;
  r.ptr=q;r.w0=rd(q);r.w4=rd(q+4);r.w12=rd(q+12);r.w16=rd(q+16);
  r.valid=rd(p+36)==q;return r;
}
struct Live {Raw pre;uint32_t gen=0,first=0,last=0,count=0;};
struct Event {Raw pre,post; M66::Meta meta;uint32_t gen,age,first,last,count,pc,sid,type,slot,us;};
static Live live[8]{};static Event queue[16]{};static uint32_t head=0,tail=0,lost=0,err=0,lastReport=0;static unsigned phase=0;
static void pp(uintptr_t p,M65::PpToken t){
 if(t.slot<0||t.slot>=8)return;
 auto& l=live[t.slot];if(l.gen!=t.gen||!l.count){l=Live{};l.gen=t.gen;l.first=micros();l.pre=read(p,Pool61::readWord);}l.last=micros();++l.count;
}
// Relative SDK call site, independently checked by Export-M68Wpa.ps1.
static constexpr uintptr_t completionDelta = 0x45b;
static void recycle(uintptr_t p,M65::PpToken t,uint32_t type,uint32_t pc){
 (void)p;
 if(t.slot<0||t.slot>=8)return;
 auto& l=live[t.slot];const auto& s=Pool61::rec.slots[t.slot];const auto& m=M66::journal.live[t.slot];
 const uint32_t now=micros(),age=now-s.allocUs;
 if(!s.synId&&age<20000){l=Live{};return;}
 if(head-tail>=16){++lost;l=Live{};return;}
 Event e{};e.gen=t.gen;e.age=age;e.pc=pc;e.sid=s.synId;e.type=type;e.slot=t.slot;e.us=now;
 if(m.present&&m.generation==t.gen)e.meta=m.meta;
 if(l.gen==t.gen){e.pre=l.pre;e.first=l.first;e.last=l.last;e.count=l.count;}
#ifndef TX60_HOST_TEST
 // Only the audited completion call site; other recycle paths are not read.
 if(pc == reinterpret_cast<uintptr_t>(&__real_ppTxPkt)+completionDelta && e.pre.valid && !(p&3) && M65::dram(p,40) && Pool61::readWord(p+36)==e.pre.ptr)e.post=read(p,Pool61::readWord);
#endif
 queue[head++%16]=e;l=Live{};
}
static void drain(){
 char b[128];int n=0;
 if(tail!=head){const auto& e=queue[tail%16];
 if(!phase)n=snprintf(b,sizeof(b),"[M68TX] %u %08lx %08lx %08lx %08lx %08lx %lu %08lx %lu %lu\n",unsigned(e.slot),(unsigned long)e.gen,(unsigned long)e.sid,(unsigned long)e.us,(unsigned long)e.first,(unsigned long)e.last,(unsigned long)e.count,(unsigned long)e.pc,(unsigned long)e.type,(unsigned long)e.age);
 else if(phase<=2){const auto& r=phase==1?e.pre:e.post;n=snprintf(b,sizeof(b),"[M68RAW] %u %08lx %u %u %08lx %08lx %08lx %08lx %08lx\n",unsigned(e.slot),(unsigned long)e.gen,phase,unsigned(r.valid),(unsigned long)r.ptr,(unsigned long)r.w0,(unsigned long)r.w4,(unsigned long)r.w12,(unsigned long)r.w16);}
 else n=snprintf(b,sizeof(b),"[M68PKT] %u %08lx %04x %04x %u %u %lu %04x %04x %04x %08lx %08lx %04x\n",unsigned(e.slot),(unsigned long)e.gen,unsigned(e.meta.valid),unsigned(e.meta.etherType),unsigned(e.meta.group),unsigned(e.meta.protocol),(unsigned long)e.meta.length,unsigned(e.meta.ipId),unsigned(e.meta.sourcePort),unsigned(e.meta.destPort),(unsigned long)e.meta.sourceV4,(unsigned long)e.meta.destV4,unsigned(e.meta.arpOp));
 auto r=Pool61::send(b,n,sizeof(b));if(r==Pool61::WRITE_ERROR){++err;++tail;phase=0;}else if(r==Pool61::SENT&&++phase==4){++tail;phase=0;}return;}
 if(uint32_t(millis()-lastReport)<5000)return;
 n=snprintf(b,sizeof(b),"[M68STAT] captured=%lu sent=%lu lost=%lu err=%lu\n",(unsigned long)head,(unsigned long)tail,(unsigned long)lost,(unsigned long)err);auto r=Pool61::send(b,n,sizeof(b));if(r!=Pool61::WAIT){lastReport=millis();if(r==Pool61::WRITE_ERROR)++err;}
}
}
