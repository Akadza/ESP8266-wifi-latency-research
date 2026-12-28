#pragma once
#include <Arduino.h>
#include <stdio.h>
#include "Tx60Core.h"
#include "Pool61Probe.h"
#include "M63Probe.h"
#include "M66Probe.h"
#include "M67StateProbe.h"
#include "M68Probe.h"
#include "M76Probe.h"
#include "M77Probe.h"
#include "M78Probe.h"

// ABI from exact M59 linked call0 machine code, not guessed Ghidra types:
// output: a2=SDK netif, a3=pbuf, result a2 (32-bit);
// alloc: a2=input, a3=type, a4=third argument (32-bit), result pointer a2;
// PP: a2=EB, result a2 (32-bit). Preserve all arguments/returns.
extern "C" {
int32_t __real_ieee80211_output_pbuf(void*,void*);
void* __real_esf_buf_alloc(uintptr_t,uint32_t,uintptr_t);
int32_t __real_ppTxPkt(void*);
}
namespace Tx60 {
static Recorder rec;
static uint32_t lastReport=0;
static Counts report{};
static uint32_t reportQ=0;
static uint8_t reportPhase=0;
#ifdef TX60_HOST_TEST
extern uintptr_t hostCaller;
extern bool hostTask;
extern uintptr_t hostOutputBase;
#define TX60_CALLER (Tx60::hostCaller)
static inline bool taskContext(){return hostTask;}
#else
#define TX60_CALLER reinterpret_cast<uintptr_t>(__builtin_return_address(0))
// Never mutate task trace state from a masked/exception context. Verify PS read
// and branch in linked ELF. This is a read of CPU PS, not an MMIO access.
static inline __attribute__((always_inline)) bool taskContext(){uint32_t ps;__asm__ __volatile__("rsr.ps %0":"=a"(ps));return (ps&0x1fU)==0;}
#endif
static inline uintptr_t outputBase(){
#ifdef TX60_HOST_TEST
  return hostOutputBase;
#else
  return reinterpret_cast<uintptr_t>(&__real_ieee80211_output_pbuf);
#endif
}
static void begin(){lastReport=millis();Serial.println("[TX60START] v=1 detail=hex id,port,seq,ack,g,oN,oRC,aN,aNull,pN,pRC,flags,outPC,aOff,pOff,sameEB");}
// All serial output in loop context, bounded; no blocking for buffer space.
enum SendResult { WAIT, SENT, WRITE_ERROR };
static SendResult send(const char* line,int n,size_t cap){
  if(n<=0||size_t(n)>=cap){++rec.c.err;return WRITE_ERROR;}
  if(Serial.availableForWrite()<n)return WAIT;
  if(Serial.write(reinterpret_cast<const uint8_t*>(line),size_t(n))!=size_t(n)){++rec.c.err;return WRITE_ERROR;}
  return SENT;
}
static void drain(){
  char line[128];
  if(rec.head!=rec.tail){const Sample& s=rec.queue[rec.tail&(Recorder::CAP-1)];
    const int n=snprintf(line,sizeof(line),"[TX60] %08lx %04x %08lx %08lx %08lx %02x %08lx %02x %02x %02x %08lx %02x %08lx %04x %04x %u\n",
      (unsigned long)s.id,unsigned(s.port),(unsigned long)s.seq,(unsigned long)s.ack,(unsigned long)uint32_t(s.glueRc),unsigned(s.outputN),(unsigned long)uint32_t(s.outputRc),unsigned(s.allocN),unsigned(s.allocNull),unsigned(s.ppN),(unsigned long)uint32_t(s.ppRc),unsigned(s.flags),(unsigned long)s.outputCaller,unsigned(s.allocDelta),unsigned(s.ppDelta),unsigned(s.sameEb));
    const auto r=send(line,n,sizeof(line));
    if(r!=WAIT){++rec.tail;if(r==SENT)++rec.c.printed;else ++rec.c.detailErr;}
  }
  const uint32_t now=millis();
  if(!reportPhase&&uint32_t(now-lastReport)>=5000){report=rec.c;reportQ=rec.head-rec.tail;reportPhase=1;lastReport=now;}
  if(reportPhase==1){const int n=snprintf(line,sizeof(line),"[TX60STAT] g=%lu ge=%lu o=%lu oe=%lu a=%lu an=%lu p=%lu pe=%lu\n",(unsigned long)report.g,(unsigned long)report.ge,(unsigned long)report.o,(unsigned long)report.oe,(unsigned long)report.a,(unsigned long)report.an,(unsigned long)report.p,(unsigned long)report.pe);if(send(line,n,sizeof(line))!=WAIT)reportPhase=2;}
  else if(reportPhase==2){const int n=snprintf(line,sizeof(line),"[TX60COV] g=%lu no=%lu np=%lu bad=%lu q=%lu lost=%lu printed=%lu err=%lu\n",(unsigned long)report.g,(unsigned long)report.no,(unsigned long)report.np,(unsigned long)report.bad,(unsigned long)reportQ,(unsigned long)report.lost,(unsigned long)report.printed,(unsigned long)report.err);if(send(line,n,sizeof(line))!=WAIT)reportPhase=3;}
  else if(reportPhase==3){const int n=snprintf(line,sizeof(line),"[TX60DETAIL] g=%lu total=%lu writeerr=%lu\n",(unsigned long)report.g,(unsigned long)report.details,(unsigned long)report.detailErr);if(send(line,n,sizeof(line))!=WAIT)reportPhase=0;}
}
}
// No new FIQ/ISR hooks. These original SDK functions themselves live in IROM.
// Do not inline the wrappers: capture the original caller's return address.
extern "C" __attribute__((noinline)) int32_t __wrap_ieee80211_output_pbuf(void* netif,void* pbuf){
  // Only the audited clone caller, task context, and no active TCP trace.
  if(!Tx60::rec.active&&Tx60::taskContext()&&M63::suppress(TX60_CALLER,netif,pbuf))return 1;
  Tx60::Context* x=nullptr;
  if(Tx60::rec.active&&Tx60::taskContext())x=Tx60::rec.outputEnter(TX60_CALLER,reinterpret_cast<uintptr_t>(pbuf));
  const int32_t rc=__real_ieee80211_output_pbuf(netif,pbuf);
  if(x)Tx60::rec.outputLeave(x,rc);
  return rc;
}
extern "C" __attribute__((noinline)) void* __wrap_esf_buf_alloc(uintptr_t input,uint32_t type,uintptr_t arg3){
  Tx60::Context* x=nullptr;
  if(Tx60::rec.active&&Tx60::taskContext())x=Tx60::rec.allocEnter(TX60_CALLER,Tx60::outputBase(),input,type);
  const bool pool=type==1&&input&&Pool61::ready()&&Tx60::taskContext();
  const uint32_t pc=pool?uint32_t(TX60_CALLER):0;
  const uint32_t sid=pool&&x?x->s.id:0;
  const auto meta=pool?M65::beforeAlloc(input,pc,Tx60::outputBase()):M65::Meta{};
  const auto meta66=pool?M66::beforeAlloc(input,pc,Tx60::outputBase()):M66::Meta{};
  const uint32_t pre=pool?Pool61::readWord(Pool61::rec.layout.head):0;
  void* const eb=__real_esf_buf_alloc(input,type,arg3);
  if(x)Tx60::rec.allocLeave(x,reinterpret_cast<uintptr_t>(eb));
  if(pool){const uint32_t oldHead=Pool61::rec.head;Pool61::onAlloc(reinterpret_cast<uintptr_t>(eb),pc,sid,pre,uint32_t(input));M65::afterAlloc(reinterpret_cast<uintptr_t>(eb),meta);M66::afterAlloc(reinterpret_cast<uintptr_t>(eb),meta66,oldHead); }
  return eb;
}
extern "C" __attribute__((noinline)) int32_t __wrap_ppTxPkt(void* eb){
  Tx60::Context* x=nullptr;
  if(Tx60::rec.active&&Tx60::taskContext())x=Tx60::rec.ppEnter(TX60_CALLER,Tx60::outputBase(),reinterpret_cast<uintptr_t>(eb));
  const auto token=Tx60::taskContext()?M65::beforePP(reinterpret_cast<uintptr_t>(eb),uint32_t(TX60_CALLER)):M65::PpToken{};
  if(token.slot>=0&&Pool61::rec.slots[token.slot].synId) M67::sample(3,Pool61::rec.slots[token.slot].synId);
  M68::pp(reinterpret_cast<uintptr_t>(eb),token);
  M76::pp(token);
  M78::arm(token,reinterpret_cast<uintptr_t>(eb));
  const int32_t rc=__real_ppTxPkt(eb);
  M65::afterPP(token,rc);
  M76::returned(token,rc);
  if(x)Tx60::rec.ppLeave(x,rc);
  return rc;
}
extern "C" __attribute__((noinline)) uintptr_t __wrap_esf_buf_recycle(void* eb,uint32_t type){
  const uintptr_t p=reinterpret_cast<uintptr_t>(eb);
  const bool pool=Pool61::ready()&&(type==1||type==2||Pool61::rec.layout.index(p)>=0)&&Tx60::taskContext();
  const uint32_t pc=pool?uint32_t(TX60_CALLER):0;
  const auto token=pool?M65::beforeRecycle(p,type):M65::PpToken{};
  M78::finish(token);
  M77::recycle(p,token,type,pc);
  M68::recycle(p,token,type,pc);
  M76::recycle(token,type,pc);
  const uintptr_t rc=__real_esf_buf_recycle(eb,type);
  if(pool){Pool61::onRecycle(p,type,pc);M65::afterRecycle(token,type,pc);M66::afterRecycle(token); }
  return rc;
}
#ifndef TX60_HOST_TEST
extern "C" void __real_tcp_rexmit_rto_commit(tcp_pcb*);
extern "C" void __real_tcp_rexmit_rto(tcp_pcb*);
extern "C" __attribute__((noinline)) void __wrap_tcp_rexmit_rto_commit(tcp_pcb* p){
 if(Tx60::taskContext())M77::rto(p,1);
 __real_tcp_rexmit_rto_commit(p);
}
extern "C" __attribute__((noinline)) void __wrap_tcp_rexmit_rto(tcp_pcb* p){
 if(Tx60::taskContext())M77::rto(p,2);
 __real_tcp_rexmit_rto(p);
}
#endif
#undef TX60_CALLER
