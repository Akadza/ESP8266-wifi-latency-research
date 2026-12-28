#pragma once
#include <Arduino.h>
#include <stdio.h>
#include "Pool61Probe.h"
#include "M65Core.h"
#ifndef TX60_HOST_TEST
extern "C" {
extern volatile uint8_t total_buffed_eb_num;
extern volatile uint32_t buffed_eb_arr[10];
extern volatile uint8_t BcnWithMcastSendStart,BcnWithMcastSendCnt;
}
#endif
namespace M65 {
static QueueLayout queueLayout;
static Tracker trace;
static bool enabled=false;
static uint32_t lastSample=0,lastReport=0,maxGap=0,writeErr=0,printed=0;
static uint8_t phase=0,peakQueue=0,peakOther=0;
// No new SDK writes, FIQ/ISR callbacks, critical sections or linker wraps.
// Calls from wrappers only after the existing task-context check.
static bool begin(){
#ifndef TX60_HOST_TEST
  volatile uintptr_t countAddr=reinterpret_cast<uintptr_t>(&total_buffed_eb_num);
  volatile uintptr_t arrayAddr=reinterpret_cast<uintptr_t>(&buffed_eb_arr[0]);
  volatile uintptr_t startAddr=reinterpret_cast<uintptr_t>(&BcnWithMcastSendStart);
  volatile uintptr_t cntAddr=reinterpret_cast<uintptr_t>(&BcnWithMcastSendCnt);
  const uintptr_t count=countAddr,start=startAddr;
  if((count&3)!=1||(start&3)!=1||cntAddr!=start+1)return false;
  queueLayout={count-1,arrayAddr,start-1};
#endif
  if(!Pool61::ready()||!queueLayout.valid())return false;
  const auto q=queueLayout.snapshot(Pool61::rec.layout,Pool61::readWord);
  if(!q.valid)return false;
  enabled=true;lastSample=micros();lastReport=millis();
  char line[120];snprintf(line,sizeof(line),"[M65GATE] enabled=1 ctl=%08lx arr=%08lx bcn=%08lx count=%u",
    (unsigned long)queueLayout.control,(unsigned long)queueLayout.array,(unsigned long)queueLayout.beacon,unsigned(q.count));Serial.println(line);return true;
}
static Meta beforeAlloc(uintptr_t input,uint32_t pc,uintptr_t base){
  if(!enabled||pc<base||pc-base!=0x9b)return {};
  return metadata(input,Pool61::readWord);
}
static void afterAlloc(uintptr_t p,Meta m){
  if(!enabled)return;
  const int k=Pool61::rec.layout.index(p);if(k<0)return;
  const auto& s=Pool61::rec.slots[k];trace.alloc(unsigned(k),s.allocN,s.allocUs,m,s.allocPc,s.synId);
}
struct PpToken {int slot=-1;uint32_t gen=0;};
static PpToken beforePP(uintptr_t p,uint32_t pc){
  if(!enabled)return {};
  const int k=Pool61::rec.layout.index(p);
  if(k<0||!(Pool61::rec.ageKnown&(1U<<k)))return {};
  const auto& s=Pool61::rec.slots[k];
  // Read only within the validated 40-byte EB. Upper halfword of +20 is
  // data_len, not necessarily the total on-air length (crypto/FCS excluded).
  trace.pp(unsigned(k),s.allocN,micros(),uint16_t(Pool61::readWord(p+20)>>16),pc);
  return {k,s.allocN};
}
static void afterPP(PpToken t,int32_t rc){if(t.slot>=0)trace.ppResult(unsigned(t.slot),t.gen,rc);}
static PpToken beforeRecycle(uintptr_t p,uint32_t type){
  if(!enabled||(type!=1&&type!=2))return {};
  const int k=Pool61::rec.layout.index(p);
  if(k<0||!(Pool61::rec.ageKnown&(1U<<k)))return {};
  return {k,Pool61::rec.slots[k].allocN};
}
static void afterRecycle(PpToken t,uint32_t type,uint32_t pc){
  if(t.slot<0)return;
  const auto& s=Pool61::rec.slots[t.slot];
  if(s.allocN!=t.gen){++trace.bad;return;}
  trace.recycle(unsigned(t.slot),t.gen,s.lastAge,uint8_t(type),pc);
}
static void sample(){
  if(!enabled)return;
  const uint32_t us=micros(),gap=us-lastSample;if(gap<1000)return;
  lastSample=us;if(gap>maxGap)maxGap=gap;
  uint32_t gens[8];for(unsigned i=0;i<8;++i)gens[i]=Pool61::rec.slots[i].allocN;
  const uint8_t known=Pool61::rec.ageKnown;
  auto q=queueLayout.snapshot(Pool61::rec.layout,Pool61::readWord);
  // Reject if task trace changed across snapshot. No claim of atomicity
  // against uninstrumented ISR transitions; linked/context audit mandatory.
  if(known!=Pool61::rec.ageKnown)q.valid=false;
  for(unsigned i=0;i<8;++i)if(gens[i]!=Pool61::rec.slots[i].allocN)q.valid=false;
  if(q.valid){if(q.count>peakQueue)peakQueue=q.count;if(q.other>peakOther)peakOther=q.other;}
  trace.observe(q,gens,known,us);
}
static void drain(){
  if(!enabled)return;
  char line[128];int n=0;
  if(trace.tail!=trace.head){
    const auto& e=trace.events[trace.tail%Tracker::CAP];const auto& l=e.life;
    if(phase==0&&l.synId&&e.age<Tracker::MIN_AGE&&!l.qSamples)phase=3;
    if(phase==3)n=snprintf(line,sizeof(line),"[M67TX] %08lx %u %08lx %08lx %u %08lx %08lx %08lx %08lx %u %08lx %08lx %u %08lx\n",
      (unsigned long)l.synId,unsigned(e.slot),(unsigned long)l.generation,(unsigned long)l.allocUs,unsigned(l.ppN),(unsigned long)l.ppUs,(unsigned long)l.ppPc,(unsigned long)l.lastPP,(unsigned long)l.lastPc,unsigned(l.ppDone),(unsigned long)uint32_t(l.ppRc),(unsigned long)(l.allocUs+e.age),unsigned(e.type),(unsigned long)e.recyclePc);
    else if(phase==0)n=snprintf(line,sizeof(line),"[M65LIFE] %u %08lx %08lx %08lx %08lx %08lx %u %04x %u %u %u\n",
      unsigned(e.slot),(unsigned long)l.generation,(unsigned long)l.allocUs,(unsigned long)e.age,(unsigned long)l.allocPc,(unsigned long)e.recyclePc,unsigned(e.type),unsigned(l.meta.ether),unsigned(l.meta.len),unsigned(l.meta.group),unsigned(l.meta.proto));
    else if(phase==1)n=snprintf(line,sizeof(line),"[M65PP] %u %08lx %u %u %08lx %08lx %u %08lx\n",unsigned(e.slot),(unsigned long)l.generation,unsigned(l.ppSeen),unsigned(l.ppDone),(unsigned long)l.ppUs,(unsigned long)l.ppPc,unsigned(l.frameLen),(unsigned long)uint32_t(l.ppRc));
    else n=snprintf(line,sizeof(line),"[M65Q] %u %08lx %08lx %08lx %lu %u %u %u %u %u\n",unsigned(e.slot),(unsigned long)l.generation,(unsigned long)l.firstQ,(unsigned long)l.lastQ,(unsigned long)l.qSamples,unsigned(l.firstStart),unsigned(l.firstBcn),unsigned(l.lastStart),unsigned(l.lastBcn),unsigned(l.peakQ));
    const auto r=Pool61::send(line,n,sizeof(line));
    if(r==Pool61::WRITE_ERROR){++writeErr;++trace.tail;phase=0;}
    else if(r==Pool61::SENT&&++phase==(l.synId?4:3)){++printed;++trace.tail;phase=0;}
    return;
  }
  const uint32_t now=millis();if(uint32_t(now-lastReport)<5000)return;
  n=snprintf(line,sizeof(line),"[M65STAT] s=%lu inv=%lu unk=%lu done=%lu bad=%lu drop=%lu print=%lu err=%lu gap=%lu q=%u other=%u\n",(unsigned long)trace.samples,(unsigned long)trace.invalid,(unsigned long)trace.untracked,(unsigned long)trace.completed,(unsigned long)trace.bad,(unsigned long)trace.dropped,(unsigned long)printed,(unsigned long)writeErr,(unsigned long)maxGap,unsigned(peakQueue),unsigned(peakOther));
  const auto r=Pool61::send(line,n,sizeof(line));if(r!=Pool61::WAIT){lastReport=now;if(r==Pool61::WRITE_ERROR)++writeErr;}
}
}
