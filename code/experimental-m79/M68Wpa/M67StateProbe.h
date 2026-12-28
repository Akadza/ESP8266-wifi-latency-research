#pragma once
#include "M67StateCore.h"
#include "Pool61Probe.h"
#ifndef TX60_HOST_TEST
extern "C" uint8_t m67_ic[] asm("g_ic");
extern "C" uint32_t m67_wd asm("soft_wdt_interval");
extern "C" void m67_cnx() asm("cnx_node_search");
extern "C" void m67_tim() asm("ieee80211_set_tim");
extern "C" void m67_rx() asm("ppEnqueueRxq");
#endif
namespace M67 {
static Layout layout{};
static Recorder state{};
static bool enabled=false;
static uint32_t lastReport=0,lastPoll=0;
static uint8_t phase=0;
static uint32_t rxSamples=0,rxBusy=0,rxInvalid=0;
#ifndef TX60_HOST_TEST
// Decode a pinned L32R instruction using aligned loads only. Gates verify
// literal values against linked symbols. Exact remaining offsets audited
// independently from new ELF before Upload.
static bool literal(uintptr_t fn,unsigned off,uint8_t op,uintptr_t& value){
  if(fn<0x40100000||fn>=0x40300000||off>32)return false;
  const uintptr_t pc=fn+off,a=pc&~uintptr_t(3);
  const unsigned shift=unsigned(pc&3)*8;
  uint32_t w=Pool61::readWord(a)>>shift;
  if(shift>8)w|=Pool61::readWord(a+4)<<(32-shift);
  if(uint8_t(w)!=op)return false;
  const uintptr_t lit=((pc+3)&~uintptr_t(3))+(int32_t((w>>8)&65535)-65536)*4;
  if(lit<0x40100000||lit>=0x40300000||(lit&3))return false;
  value=Pool61::readWord(lit);return true;
}
#endif
static bool begin(){
#ifndef TX60_HOST_TEST
  const uintptr_t ic=reinterpret_cast<uintptr_t>(m67_ic),root=reinterpret_cast<uintptr_t>(&m67_wd);
  uintptr_t a=0,b=0,c=0;
  if(!literal(reinterpret_cast<uintptr_t>(&m67_cnx),13,0xe1,a)||a!=ic||
     !literal(reinterpret_cast<uintptr_t>(&m67_tim),5,0x81,b)||b!=ic+0x15c||
     !literal(reinterpret_cast<uintptr_t>(&m67_rx),0,0x41,c)||c!=root)return false;
  layout={ic,root+16};
#endif
  if(!Pool61::ready()||!M65::queueLayout.valid()||!layout.valid())return false;
  enabled=true;lastPoll=micros();lastReport=millis();
  char line[120];snprintf(line,sizeof(line),"[M67GATE] ic=%08lx rxRoot=%08lx poll=1000",(unsigned long)layout.ic,(unsigned long)layout.rxRoot);Serial.println(line);
  return true;
}
static void sample(uint8_t reason=0,uint32_t sid=0){
  if(!enabled)return;
  const uint32_t now=micros();
  if(!reason){const uint32_t gap=now-lastPoll;if(gap<1000)return;lastPoll=now;if(gap>state.maxGap)state.maxGap=gap;}
  const uint8_t busy=Pool61::rec.busy,known=Pool61::rec.ageKnown;
  auto v=layout.snapshot(Pool61::rec.layout,Pool61::readWord);
  if(busy!=Pool61::rec.busy||known!=Pool61::rec.ageKnown)v.valid=false;
  const uint32_t b=Pool61::readWord(M65::queueLayout.beacon);
  v.bcnStart=uint8_t(b>>8);v.bcnCount=uint8_t(b>>16);
  if(reason==4){++rxSamples;if(!v.valid)++rxInvalid;else if(v.rxHead)++rxBusy;}
  state.sample(v,now,reason,sid,busy,known);
}
static void drain(){
  if(!enabled)return;
  char line[128];int n=0;
  if(state.tail!=state.head){
    const Event& e=state.ring[state.tail%Recorder::CAP];
    if(e.compact)n=snprintf(line,sizeof(line),"[M67OBS] %08lx %08lx %u %u %02x %u %02x %u %u %u %02x %u %u %u %02x %u %u %u %u %u\n",
      (unsigned long)e.us,(unsigned long)e.sid,unsigned(e.reason),unsigned(e.view.valid),unsigned(e.busy),unsigned(bool(e.view.rxHead)),unsigned(e.view.waitMask),unsigned(e.view.node[0].pm),unsigned(e.view.node[0].depth),unsigned(e.view.node[0].tim),unsigned(e.view.node[0].mask),unsigned(e.view.node[1].pm),unsigned(e.view.node[1].depth),unsigned(e.view.node[1].tim),unsigned(e.view.node[1].mask),unsigned(bool(e.view.node[0].ptr)|(bool(e.view.node[1].ptr)<<1)),unsigned(e.view.bcnStart),unsigned(e.view.bcnCount),unsigned(bool(e.view.waitHead)),unsigned(e.view.waitComplete));
    else if(!phase)n=snprintf(line,sizeof(line),"[M67STATE] %08lx %08lx %u %02x %02x %08lx %08lx %08lx %08lx %02x %u %u %u\n",
      (unsigned long)e.us,(unsigned long)e.sid,unsigned(e.reason),unsigned(e.busy),unsigned(e.known),(unsigned long)e.view.rxHead,(unsigned long)e.view.rxTail,(unsigned long)e.view.waitHead,(unsigned long)e.view.waitTail,unsigned(e.view.waitMask),unsigned(e.view.waitComplete),unsigned(e.view.bcnStart),unsigned(e.view.bcnCount));
    else{
      const Node& a=e.view.node[phase-1];
      n=snprintf(line,sizeof(line),"[M67NODE] %08lx %u %08lx %u %u %lu %lu %lu %lu %08lx %08lx %02x %u %u\n",
        (unsigned long)e.us,unsigned(phase),(unsigned long)a.ptr,unsigned(a.aid),unsigned(a.pm),(unsigned long)a.depth,(unsigned long)a.limit,(unsigned long)a.drops,(unsigned long)a.aux,(unsigned long)a.head,(unsigned long)a.tail,unsigned(a.mask),unsigned(a.complete),unsigned(a.tim));
    }
    auto rc=Pool61::send(line,n,sizeof(line));if(rc==Pool61::WRITE_ERROR){++state.err;++state.tail;phase=0;}
    else if(rc==Pool61::SENT&&(e.compact||++phase==3)){++state.printed;++state.tail;phase=0;}
    return;
  }
  const uint32_t now=millis();if(uint32_t(now-lastReport)<5000)return;
  n=snprintf(line,sizeof(line),"[M67STAT] s=%lu invalid=%lu lost=%lu print=%lu err=%lu gap=%lu q=%lu\n",
     (unsigned long)state.observed,(unsigned long)state.invalid,(unsigned long)state.lost,(unsigned long)state.printed,(unsigned long)state.err,(unsigned long)state.maxGap,(unsigned long)(state.head-state.tail));
  auto rc=Pool61::send(line,n,sizeof(line));if(rc!=Pool61::WAIT){lastReport=now;if(rc==Pool61::WRITE_ERROR)++state.err;}
}
}
