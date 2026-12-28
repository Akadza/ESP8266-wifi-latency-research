#pragma once
#include "M73Core.h"
#ifndef TX60_HOST_TEST
extern "C" void* m73_node(const uint8_t*) asm("cnx_node_search");
namespace M73 {
struct Event {uint32_t t,eb,node;uint16_t sc,prev;uint8_t fc,tid,kind;};
static Event ring[32]{};
static uint32_t head=0,tail=0,lost=0,errors=0,entries=0,delivered=0,unknown=0;
static bool enabled=false;
static uint32_t wrapRetry=0, sameRetry=0, oldRetry=0;
static bool range(uintptr_t p,unsigned n){return p>=0x3ffe8000U && p<0x40000000U && n<=0x40000000U-p;}
static uint32_t bytes(uintptr_t p,unsigned n){return M63::bytes(p,n,Pool61::readWord);}
static bool begin(){
  volatile uintptr_t base=reinterpret_cast<uintptr_t>(&__real_hostap_input);
  if(base<0x40200000U||base>0x402ff000U||(base&3))return false;
  const unsigned op[]={0x012dc2,0x012cc2,0x49b0b6};
  const unsigned actualOff[]={0x32,0x35,0x2f};
  for(unsigned i=0;i<3;++i)if(bytes(base+actualOff[i],3)!=op[i]){Serial.printf("[M73GATE] fail=%u\n",i);return false;}
  // Exact R2 patch, including the unchanged final SC store.
  static constexpr uint8_t expected[]={0x68,0x11,0x82,0x21,0x11,0x80,0x00,0x90,0x9c,0x66,0x72,0x0c,0x01,0x37,0x67,0x11,0x92,0x10,0x5f,0x90,0x9a,0xc0,0x00,0x99,0x11,0xe6,0x19,0x05,0x86,0x96,0xff,0x00,0x00,0x00,0xa2,0x50,0x5f};
  for(unsigned i=0;i<sizeof(expected);++i)if(bytes(base+0x205+i,1)!=expected[i]){
    Serial.printf("[M73R2GATE] fail=+%03x actual=%02x expected=%02x\n",unsigned(0x205+i),unsigned(bytes(base+0x205+i,1)),unsigned(expected[i]));return false;
  }
  enabled=true;Serial.println("[M73R2GATE] ok=1 comparator=cyclic16 sdk305=1");return true;
}
static void push(Event e){if(head-tail>=32){++lost;return;}ring[head++%32]=e;}
static bool inspect(uintptr_t eb,uint32_t t,M75::Mac& meta){
  if(!enabled||!M72::dram(eb,20))return false;
  const uintptr_t desc=Pool61::readWord(eb+16),p=Pool61::readWord(eb+4);
  if(!M72::dram(desc,12)||!M72::dram(p,8))return false;
  const uint32_t w=Pool61::readWord(desc);
  const unsigned len=((w>>14)&3)?((Pool61::readWord(desc+4)>>8)&65535):((w>>16)&4095);
  const uintptr_t h=Pool61::readWord(p+4);
  if(len<24||!range(h,24))return false;
  const unsigned f=bytes(h,2);
  if((f&0x0f)!=8||((f>>8)&3)!=1)return false;
  const uint16_t sc=bytes(h+22,2);
  const bool qos=(f&0x8c)==0x88;
  if(qos&&(len<26||!range(h,26)))return false;
  const unsigned tid=qos?(bytes(h+24,1)&15):16;
  meta={sc,uint8_t(f>>8),uint8_t(tid),true};
  if(!boundary(sc))return false;
  alignas(4) uint8_t mac[8]{};for(unsigned i=0;i<6;++i)mac[i]=bytes(h+10+i,1);
  const uintptr_t node=reinterpret_cast<uintptr_t>(m73_node(mac));
  const bool valid=M72::dram(node,224);
  const uint16_t prev=valid?bytes(node+190+2*tid,2):0;
  if(!valid)++unknown;
  else if((f>>8)&8u){
    if(sc==prev)++sameRetry;
    else if(sc<prev&&newer(sc,prev))++wrapRetry;
    else if(!newer(sc,prev))++oldRetry;
  }
  ++entries;push({t,uint32_t(eb),uint32_t(node),sc,prev,uint8_t(f>>8),uint8_t(tid),uint8_t(valid?1:0)});return true;
}
static void sdk(uintptr_t eb,uint32_t t){++delivered;push({t,uint32_t(eb),0,0,0,0,0,2});}
static void drain(){if(head==tail)return;const auto& e=ring[tail%32];char line[100];const int n=snprintf(line,sizeof(line),"[M73RX] %u %08lx %08lx %08lx %04x %04x %02x %u\n",unsigned(e.kind),(unsigned long)e.t,(unsigned long)e.eb,(unsigned long)e.node,unsigned(e.sc),unsigned(e.prev),unsigned(e.fc),unsigned(e.tid));auto rc=Pool61::send(line,n,sizeof(line));if(rc!=Pool61::WAIT){++tail;if(rc==Pool61::WRITE_ERROR)++errors;}}
}
#endif
