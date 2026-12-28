#pragma once
#include "M67StateProbe.h"
#include "M76Core.h"
#ifndef TX60_HOST_TEST
extern "C" void m76_lmac() asm("__real_lmacTxFrame");
extern "C" void m76_fetch() asm("__real_ppFetchTxQFirstAvail");
extern "C" void m76_done() asm("__real_ppEnqueueTxDone");
#endif
namespace M76 {
static Layout layout;
static Recorder rec;
static bool enabled=false;
static uint32_t lastPoll=0,lastReport=0,errors=0,sent=0;
static uint8_t phase=0;
static bool begin(){
#ifndef TX60_HOST_TEST
 uintptr_t instances=0,root=0,doneRoot=0;
 // Same L32R decoder and runtime DRAM gates as M67. Actual literal
 // addresses/sizes and offset instructions independently gated by M76Gate.py.
 if(!M67::literal(reinterpret_cast<uintptr_t>(&m76_lmac),7,1,instances)||
    !M67::literal(reinterpret_cast<uintptr_t>(&m76_fetch),3,0x41,root)||
    !M67::literal(reinterpret_cast<uintptr_t>(&m76_done),25,0x31,doneRoot)||
    root!=doneRoot||root+16!=M67::layout.rxRoot)return false;
 layout={root+16,instances,M65::queueLayout.beacon};
#endif
 if(!Pool61::ready()||!layout.valid()||!layout.snapshot(Pool61::rec.layout,Pool61::readWord).valid)return false;
 enabled=true;lastPoll=micros();lastReport=millis();
 char b[112];snprintf(b,sizeof(b),"[M76GATE] ok=1 root=%08lx lmac=%08lx poll=1000",(unsigned long)layout.root,(unsigned long)layout.instances);
 Serial.println(b);return true;
}
static void sample(bool force=false){
 if(!enabled||!rec.activeMask)return;
 const uint32_t now=micros();if(!force&&uint32_t(now-lastPoll)<1000)return;lastPoll=now;
 uint8_t known=Pool61::rec.ageKnown&rec.activeMask;
 for(unsigned i=0;i<8;i++)if((known&(1u<<i))&&Pool61::rec.slots[i].allocN!=rec.live[i].gen)known&=uint8_t(~(1u<<i));
 if(!known)return;
 auto v=layout.snapshot(Pool61::rec.layout,Pool61::readWord);
 for(unsigned i=0;i<8;i++)if((known&(1u<<i))&&Pool61::rec.slots[i].allocN!=rec.live[i].gen)v.valid=false;
 if((Pool61::rec.ageKnown&known)!=known)v.valid=false;
 rec.observe(v,micros(),known);
}
static void pp(M65::PpToken t){
 if(!enabled||t.slot<0||t.slot>=8)return;
 const auto& m=M66::journal.live[t.slot];
 // Only actual unicast IPv4 TCP from source port 80. Do not follow pbuf.
 if(!m.present||m.generation!=t.gen||(m.meta.valid&(M66::L2|M66::V4|M66::Ports))!=(M66::L2|M66::V4|M66::Ports)||
    m.meta.group!=M66::Individual||m.meta.protocol!=6||m.meta.sourcePort!=80)return;
 rec.start(unsigned(t.slot),t.gen,micros());
}
static void returned(M65::PpToken t,int32_t rc){
 if(!enabled||t.slot<0||t.slot>=8||!rec.live[t.slot].active||rec.live[t.slot].gen!=t.gen)return;
 rec.returned(unsigned(t.slot),t.gen,micros(),rc);sample(true);
}
static void recycle(M65::PpToken t,uint32_t type,uint32_t pc){
 if(!enabled||t.slot<0||t.slot>=8||!rec.live[t.slot].active)return;
 const uint32_t now=micros();
 rec.finish(unsigned(t.slot),t.gen,now,now-Pool61::rec.slots[t.slot].allocUs,uint8_t(type),pc);
}
static void drain(){
 if(!enabled)return;
 char b[128];int n=0;
 if(rec.tail!=rec.head){
  const auto& e=rec.events[rec.tail%Recorder::CAP];const auto& l=e.life;
  if(phase==0)n=snprintf(b,sizeof(b),"[M76TX] %u %08lx %08lx %08lx %08lx %lu %u %08lx %u %ld\n",
   unsigned(e.slot),(unsigned long)l.gen,(unsigned long)l.startUs,(unsigned long)l.returnUs,(unsigned long)e.finishUs,(unsigned long)e.age,unsigned(e.type),(unsigned long)e.pc,unsigned(l.returned),(long)l.rc);
  else if(phase==1)n=snprintf(b,sizeof(b),"[M76Q] %u %08lx %02x %08lx %08lx %u %08lx %08lx %u %08lx %08lx %u\n",
   unsigned(e.slot),(unsigned long)l.gen,unsigned(l.observed),(unsigned long)l.first[0],(unsigned long)l.last[0],unsigned(l.count[0]),(unsigned long)l.first[1],(unsigned long)l.last[1],unsigned(l.count[1]),(unsigned long)l.first[2],(unsigned long)l.last[2],unsigned(l.count[2]));
  else n=snprintf(b,sizeof(b),"[M76OBS] %u %08lx %u %u %lu %02x %02x %02x %u %u %u %u\n",
   unsigned(e.slot),(unsigned long)l.gen,unsigned(l.samples),unsigned(l.invalid),(unsigned long)l.gap,unsigned(l.qmask),unsigned(l.lmask),unsigned(l.incomplete),unsigned(l.doneIncomplete),unsigned(l.bcnChanges),unsigned(l.bcnStart),unsigned(l.bcnCount));
  auto rc=Pool61::send(b,n,sizeof(b));
  if(rc==Pool61::WRITE_ERROR){++errors;++rec.tail;phase=0;}
  else if(rc==Pool61::SENT&&++phase==3){++sent;++rec.tail;phase=0;}
  return;
 }
 if(uint32_t(millis()-lastReport)<5000)return;
 n=snprintf(b,sizeof(b),"[M76STAT] start=%lu done=%lu cap=%lu sent=%lu lost=%lu err=%lu bad=%lu over=%lu inv=%lu active=%02x\n",
  (unsigned long)rec.started,(unsigned long)rec.completed,(unsigned long)rec.head,(unsigned long)sent,(unsigned long)rec.lost,(unsigned long)errors,(unsigned long)rec.mismatch,(unsigned long)rec.overwrites,(unsigned long)rec.invalid,unsigned(rec.activeMask));
 auto rc=Pool61::send(b,n,sizeof(b));if(rc!=Pool61::WAIT){lastReport=millis();if(rc==Pool61::WRITE_ERROR)++errors;}
}
}
