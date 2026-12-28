#pragma once
#include <Arduino.h>
#include <stdio.h>
#include "Pool61Core.h"
extern "C" {
void* __real_esf_buf_alloc(uintptr_t,uint32_t,uintptr_t);
// Raw call0 a2 is forwarded even though the observed SDK callers ignore it.
uintptr_t __real_esf_buf_recycle(void*,uint32_t);
#ifndef TX60_HOST_TEST
void esf_buf_setup();
#endif
}
namespace Pool61 {
static Recorder rec;
static uint32_t lastReport=0;
static Counts report{};
static FullStats reportFull{};
static uint32_t reportCurrent=0,reportAge[N]{},reportOldest=0;
static List reportList{};
static uint8_t reportBusy=0,reportKnown=0,reportPhase=0,detailPhase=0;
static uint8_t reportWait=0,reportReady=0,reportSent=0,reportRecoveryErr=0,reportChanged=0;
static uint32_t reportQ=0,reportErr=0,reportErrFrozen=0;
#ifdef TX60_HOST_TEST
extern uintptr_t hostHead,hostBase;
extern uint32_t hostRead32(uintptr_t);
static inline uint32_t readWord(uintptr_t p){return hostRead32(p);}
static Layout discover(){Layout l;l.head=hostHead;l.base=hostBase;return l;}
#else
// ESP8266 aligned 32-bit loads only. No raw writes, no MMIO. The caller must
// validate the new ELF literal locations/values against the SDK object map
// BEFORE Upload. Runtime range/shape checks are supplementary, not a proof.
static inline uint32_t readWord(uintptr_t p){return *reinterpret_cast<const volatile uint32_t*>(p);}
static Layout discover(){
  const uintptr_t a=reinterpret_cast<uintptr_t>(&__real_esf_buf_alloc);
  const uintptr_t s=reinterpret_cast<uintptr_t>(&esf_buf_setup);
  Layout l{};
  uintptr_t h1=0,h2=0,b=0;
  // Both alloc L32R sites must name the same head literal. Setup L32R
  // into a12 identifies eb_space. Literal pool positions vary by link.
  if(!literalSite(a,0x11,0xe1,readWord,h1)||!literalSite(a,0x24,0x01,readWord,h2)||h1!=h2||
     !literalSite(s,0x13,0xc1,readWord,b))return l;
  l.head=readWord(h1);l.base=readWord(b);return l;
}
#endif
static void begin(bool task){
  bool ok=false;if(task)ok=rec.begin(discover(),readWord);else rec.initial.flags=BAD_LAYOUT;
  char line[128];snprintf(line,sizeof(line),"[POOL61START] v=2 head=%08lx base=%08lx free=%02x busy=%02x flags=%02x enabled=%u",
    (unsigned long)rec.layout.head,(unsigned long)rec.layout.base,unsigned(rec.initial.mask),unsigned(rec.busy),unsigned(rec.initial.flags),unsigned(ok));
  Serial.println(line);lastReport=millis();
}
static inline bool ready(){return rec.enabled;}
static void onAlloc(uintptr_t p,uint32_t pc,uint32_t sid,uint32_t pre,uint32_t input){rec.alloc(p,micros(),pc,sid,readWord,pre,input);}
static void onRecycle(uintptr_t p,uint32_t type,uint32_t pc){rec.recycle(p,type,micros(),pc);}
enum SendResult { WAIT, SENT, WRITE_ERROR };
static SendResult send(const char* line,int n,size_t cap){
  if(n<=0||size_t(n)>=cap)return WRITE_ERROR;
  if(Serial.availableForWrite()<n)return WAIT;
  return Serial.write(reinterpret_cast<const uint8_t*>(line),size_t(n))==size_t(n)?SENT:WRITE_ERROR;
}
static void drain(){
  if(!rec.enabled)return;
  char line[128];
  // At most one bounded line per invocation; all printing in loop context.
  if(rec.suspectPending){
    const unsigned k=(rec.suspectPending&1U)?0:1;
    const Suspect& e=rec.suspect[k];
    const int n=snprintf(line,sizeof(line),"[POOL62SUS] k=%u %08lx %08lx %08lx %08lx %08lx %08lx %02x %02x %02x %u\n",k,(unsigned long)e.id,(unsigned long)e.us,(unsigned long)e.pc,(unsigned long)e.sid,(unsigned long)e.pre,(unsigned long)e.input,unsigned(e.free),unsigned(e.busy),unsigned(e.flags),unsigned(e.cls));
    const auto rc=send(line,n,sizeof(line));if(rc!=WAIT){rec.suspectPending&=uint8_t(~(1U<<k));if(rc==WRITE_ERROR)++rec.c.writeErr;}return;
  }
  if(rec.head!=rec.tail){
    const Failure& f=rec.queue[rec.tail%Recorder::CAP];int n;
    if(!detailPhase)n=snprintf(line,sizeof(line),"[POOL61FAIL] %08lx %08lx %08lx %08lx %02x %02x %02x %02x %08lx %06lx\n",
      (unsigned long)f.id,(unsigned long)f.us,(unsigned long)f.synId,(unsigned long)f.pc,unsigned(f.actual.mask),unsigned(f.actual.flags),unsigned(f.busy),unsigned(f.ageKnown),(unsigned long)f.actual.first,(unsigned long)f.actual.order);
    else if(detailPhase==1)n=snprintf(line,sizeof(line),"[POOL62CAUSE] %08lx pre=%08lx pb=%08lx cls=%u\n",(unsigned long)f.id,(unsigned long)f.preHead,(unsigned long)f.input,unsigned(f.classification));
    else{const unsigned j=detailPhase-2;const Slot& s=f.slots[j];const uint32_t age=(f.ageKnown&(1U<<j))?uint32_t(f.us-s.allocUs):0;
      n=snprintf(line,sizeof(line),"[POOL61SLOT] %08lx %u %08lx %08lx %08lx %08lx %08lx %08lx %08lx %08lx %08lx %08lx\n",
      (unsigned long)f.id,j,(unsigned long)s.allocUs,(unsigned long)s.recycleUs,(unsigned long)s.allocPc,(unsigned long)s.recyclePc,(unsigned long)s.allocN,(unsigned long)s.recycleN,(unsigned long)s.lastAge,(unsigned long)s.maxAge,(unsigned long)s.synId,(unsigned long)age);}
    const auto r=send(line,n,sizeof(line));
    if(r==WRITE_ERROR){++rec.c.writeErr;++rec.tail;detailPhase=0;}
    else if(r==SENT&&++detailPhase>N+1){++rec.c.printed;++rec.tail;detailPhase=0;}
    return;
  }
  if(rec.recoveryReady){
    unsigned j=0;while(!(rec.recoveryReady&(1U<<j)))++j;
    const uint8_t bit=uint8_t(1U<<j);const Recovery& r=rec.recovery[j];
    const int n=snprintf(line,sizeof(line),"[POOL61REC] %u %08lx %08lx %08lx %u %u %u\n",j,(unsigned long)r.us,(unsigned long)r.pc,(unsigned long)r.age,unsigned(r.known),unsigned(r.type),unsigned(r.changed));
    const auto rc=send(line,n,sizeof(line));if(rc!=WAIT){rec.recoveryReady&=uint8_t(~bit);if(rc==SENT)rec.recoverySent|=bit;else rec.recoveryErr|=bit;}return;
  }
  const uint32_t now=millis();
  if(!reportPhase&&uint32_t(now-lastReport)>=5000){reportList=rec.layout.snapshot(readWord);rec.check(reportList);rec.progress(reportList);report=rec.c;reportFull=rec.full;const uint32_t us=micros();reportCurrent=rec.full.current(us);reportOldest=0;for(unsigned j=0;j<N;++j){reportAge[j]=rec.slots[j].maxAge;if(rec.ageKnown&(1U<<j)){const uint32_t age=us-rec.slots[j].allocUs;if(age>reportOldest)reportOldest=age;}}reportBusy=rec.busy;reportKnown=rec.ageKnown;reportQ=rec.head-rec.tail;reportErrFrozen=reportErr;reportWait=rec.recoveryWait;reportReady=rec.recoveryReady;reportSent=rec.recoverySent;reportRecoveryErr=rec.recoveryErr;reportChanged=rec.recoveryChanged;lastReport=now;reportPhase=1;}
  int n=0;
  if(reportPhase==1)n=snprintf(line,sizeof(line),"[POOL61STAT] a=%08lx r=%08lx f=%08lx busy=%02x known=%02x free=%02x flags=%02x peak=%u\n",
    (unsigned long)report.a,(unsigned long)report.r,(unsigned long)report.f,unsigned(reportBusy),unsigned(reportKnown),unsigned(reportList.mask),unsigned(reportList.flags),unsigned(report.peak));
  else if(reportPhase==2)n=snprintf(line,sizeof(line),"[POOL61COV] checks=%08lx bad=%08lx diff=%08lx invalid=%08lx da=%08lx dr=%08lx type=%08lx\n",
    (unsigned long)report.checks,(unsigned long)report.snapBad,(unsigned long)report.mismatch,(unsigned long)report.invalid,(unsigned long)report.dupA,(unsigned long)report.dupR,(unsigned long)report.wrongType);
  else if(reportPhase==3)n=snprintf(line,sizeof(line),"[POOL61LOG] f=%08lx cap=%08lx drop=%08lx print=%08lx q=%08lx err=%08lx unk=%08lx rep=%08lx\n",
    (unsigned long)report.f,(unsigned long)report.captured,(unsigned long)report.dropped,(unsigned long)report.printed,(unsigned long)reportQ,(unsigned long)report.writeErr,(unsigned long)report.unknownAge,(unsigned long)reportErrFrozen);
  else if(reportPhase==4)n=snprintf(line,sizeof(line),"[POOL61RECSTAT] wait=%02x ready=%02x sent=%02x err=%02x changed=%02x\n",unsigned(reportWait),unsigned(reportReady),unsigned(reportSent),unsigned(reportRecoveryErr),unsigned(reportChanged));
  else if(reportPhase==5)n=snprintf(line,sizeof(line),"[POOL62CAUSESTAT] empty=%08lx removed=%08lx uncertain=%08lx highpb=%08lx\n",(unsigned long)report.empty,(unsigned long)report.removed,(unsigned long)report.uncertain,(unsigned long)report.highPb);
  else if(reportPhase==6)n=snprintf(line,sizeof(line),"[POOL62PROGRESS] synCap=%08lx synDrop=%08lx stalls=%08lx\n",(unsigned long)report.synCaptured,(unsigned long)report.synDropped,(unsigned long)report.stallSamples);
  else if(reportPhase==7)n=snprintf(line,sizeof(line),"[POOL62FULL] in=%08lx out=%08lx total=%08lx max=%08lx now=%08lx active=%u oldest=%08lx\n",(unsigned long)reportFull.entered,(unsigned long)reportFull.exited,(unsigned long)reportFull.total,(unsigned long)reportFull.longest,(unsigned long)reportCurrent,unsigned(reportFull.active),(unsigned long)reportOldest);
  else if(reportPhase==8)n=snprintf(line,sizeof(line),"[POOL62AGES] %08lx %08lx %08lx %08lx %08lx %08lx %08lx %08lx\n",(unsigned long)reportAge[0],(unsigned long)reportAge[1],(unsigned long)reportAge[2],(unsigned long)reportAge[3],(unsigned long)reportAge[4],(unsigned long)reportAge[5],(unsigned long)reportAge[6],(unsigned long)reportAge[7]);
  else return;
  const auto r=send(line,n,sizeof(line));if(r==WAIT)return;if(r==WRITE_ERROR)++reportErr;
  if(++reportPhase>8)reportPhase=0;
}
}
