#pragma once
#include "M63Core.h"
extern "C" int32_t __wrap_ieee80211_output_pbuf(void*,void*);
#ifndef TX60_HOST_TEST
extern "C" void m63_hostap_symbol() asm("__real_hostap_input");
extern "C" void m63_free_symbol() asm("pbuf_free");
#endif
namespace M63 {
static uintptr_t expectedPC=0;
static uint32_t arp69=0,nb137=0,nb138=0;
static uint32_t v4=0,v6=0,passed=0,writeErr=0,last=0;
#ifdef TX60_HOST_TEST
static uint32_t (*hostReader)(uintptr_t)=nullptr;
static uint32_t read(uintptr_t p){return hostReader?hostReader(p):0;}
#else
static uint32_t read(uintptr_t p){return Pool61::readWord(p);}
#endif
static bool begin(bool single){
  expectedPC=0;
#ifndef TX60_HOST_TEST
  // Force the function base to be loaded at run time, not folded into a
  // symbol+constant relocation. R1 linked base+0x482 as base+0x468.
  // Every offset in checkSite and expectedPC uses this same loaded base.
  volatile uintptr_t baseAddress=reinterpret_cast<uintptr_t>(&m63_hostap_symbol);
  const uintptr_t base=baseAddress;
  const auto wrap=reinterpret_cast<uintptr_t>(&__wrap_ieee80211_output_pbuf);
  const auto freeFn=reinterpret_cast<uintptr_t>(&m63_free_symbol);
  SiteCheck check{};
  if(single)check=checkSite(base,wrap,freeFn,read);else check.step=18;
  if(single&&check.step==0)expectedPC=base+RET_OFF;
  char gate[160];
  snprintf(gate,sizeof(gate),"[M63GATE] base=%08lx wrap=%08lx free=%08lx step=%u addr=%08lx actual=%08lx expect=%08lx",
    (unsigned long)base,(unsigned long)wrap,(unsigned long)freeFn,check.step,
    (unsigned long)check.address,(unsigned long)check.actual,(unsigned long)check.expected);
  Serial.println(gate);
#else
  (void)single;
#endif
  char line[112];snprintf(line,sizeof(line),"[M63START] enabled=%u pc=%08lx single=%u",unsigned(expectedPC!=0),(unsigned long)expectedPC,unsigned(single));Serial.println(line);last=millis();return expectedPC!=0;
}
static bool suppress(uintptr_t caller,void* netif,void* p){
  if(!expectedPC||caller!=expectedPC||!netif)return false;
  const unsigned k=classify(reinterpret_cast<uintptr_t>(p),read);
  if(k==4){++v4;return true;}if(k==6){++v6;return true;}if(k==7){++arp69;return true;}if(k==137){++nb137;return true;}if(k==138){++nb138;return true;}++passed;return false;
}
static void drain(){
  const uint32_t now=millis();if(uint32_t(now-last)<5000)return;
  char line[112];const int n=snprintf(line,sizeof(line),"[M63STAT] v4=%lu v6=%lu pass=%lu err=%lu\n",(unsigned long)v4,(unsigned long)v6,(unsigned long)passed,(unsigned long)writeErr);
  if(n<=0||size_t(n)>=sizeof(line)){++writeErr;last=now;return;}
  if(Serial.availableForWrite()<n)return;
  if(Serial.write(reinterpret_cast<const uint8_t*>(line),size_t(n))!=size_t(n))++writeErr;
  char extra[96];const int m=snprintf(extra,sizeof(extra),"[M69STAT] arp=%lu nb137=%lu nb138=%lu\n",(unsigned long)arp69,(unsigned long)nb137,(unsigned long)nb138);
  if(m>0 && size_t(m)<sizeof(extra) && Serial.availableForWrite()>=m)Serial.write(reinterpret_cast<const uint8_t*>(extra),size_t(m));
  last=now;
}
}
