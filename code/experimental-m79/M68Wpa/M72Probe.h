#pragma once
#include "M72Core.h"
#ifndef TX60_HOST_TEST
extern "C" int __real_hostap_input(void*,void*,int,int);
extern "C" int __real_ethernet_input(void*,void*);
extern "C" int __wrap_ethernet_input(void*,void*);
extern "C" void* m72_getif(int) asm("eagle_lwip_getif");
#endif
#include "M73Probe.h"
namespace M72 {
#ifndef TX60_HOST_TEST
static Book book{};
static uint32_t sdkCalls=0,invalid=0;
static uintptr_t iface=0;
#endif
static bool enabled=false;
struct Scope { Stamp stamp; uint32_t sdk; bool match; };
static Scope* active=nullptr;
struct Event { uint32_t seq,start,end,sdk,eth; uint16_t port; uint8_t status; };
static Event ring[32]{};
static M75::Journal tcpJournal{};
static uint32_t head=0,tail=0,matched=0,missing=0,lost=0,errors=0;
static bool begin(){
#ifndef TX60_HOST_TEST
  static_assert(sizeof(uintptr_t)==4,"SDK callback is a 32-bit pointer");
  if(!Tx60::taskContext())return false;
  iface=reinterpret_cast<uintptr_t>(m72_getif(1));
  if(!dram(iface,20))return false;
  const uintptr_t original=reinterpret_cast<uintptr_t>(&__real_ethernet_input);
  const uintptr_t hook=reinterpret_cast<uintptr_t>(&__wrap_ethernet_input);
  if(original<0x40200000U||original>=0x40300000U||
     hook<0x40200000U||hook>=0x40300000U||original==hook)return false;
  // NONOS SDK tasks are cooperative. No yielding or logging between
  // the checked read, aligned 32-bit store and readback.
  // This is the SDK netif (not LWIP2), only SoftAP interface 1.
  uintptr_t before=0,after=0;
  const bool ok=installCallback(reinterpret_cast<volatile uintptr_t*>(iface+16),original,hook,before,after);
  Serial.printf("[M72GATE] if=%08lx before=%08lx original=%08lx callback=%08lx expected=%08lx ok=%u\n",
    (unsigned long)iface,(unsigned long)before,(unsigned long)original,(unsigned long)after,(unsigned long)hook,unsigned(ok));
  if(!ok)return false;
#endif
  enabled=true;return true;
}
#ifndef TX60_HOST_TEST
static bool callbackStillInstalled(){
  if(!enabled||!Tx60::taskContext())return false;
  const uintptr_t live=reinterpret_cast<uintptr_t>(m72_getif(1));
  if(live!=iface||!dram(live,20))return false;
  return Pool61::readWord(live+16)==reinterpret_cast<uintptr_t>(&__wrap_ethernet_input);
}
#endif
static void syn(uint16_t port,uint32_t seq){
  if(!enabled)return;
  Event e{};e.port=port;e.seq=seq;e.eth=micros();
  if(active){e.sdk=active->sdk;if(active->match){e.status=1;e.start=active->stamp.start;e.end=active->stamp.end;}}
  if(e.status)++matched;else ++missing;
  if(head-tail>=32){++lost;return;}
  ring[head++%32]=e;
}
// Only called from the existing lwIP Ethernet task wrapper; scope is valid
// only during the synchronous real SDK ethernet_input callback.
static void segment(const M75::Packet& p){
  if(!enabled)return;
  M75::Event e{};e.pkt=p;e.eth=micros();
  if(active){e.sdk=active->sdk;if(active->match){
    e.host=active->stamp.start;e.done=active->stamp.end;e.mac=active->stamp.mac;e.status=e.mac.valid?2:1;
  }}
  tcpJournal.add(e);
}
static void drainSegments(){
  const auto* e=tcpJournal.front();if(!e)return;char line[112];
  // Fixed-width hex, single ASCII record under the existing UART FIFO limit.
  const int n=snprintf(line,sizeof(line),"[M75RX] %u %04x %08lx %08lx %04x %04x %02x %04x %02x %02x %08lx %08lx %08lx %08lx\n",
    unsigned(e->status),unsigned(e->pkt.port),(unsigned long)e->pkt.seq,(unsigned long)e->pkt.ack,
    unsigned(e->pkt.ipId),unsigned(e->pkt.payload),unsigned(e->pkt.flags),
    unsigned(e->mac.sc),unsigned(e->mac.fc),unsigned(e->mac.tid),
    (unsigned long)e->host,(unsigned long)e->done,(unsigned long)e->sdk,(unsigned long)e->eth);
  const auto rc=Pool61::send(line,n,sizeof(line));if(rc!=Pool61::WAIT)tcpJournal.pop(rc==Pool61::SENT);
}
static void drain(){
  if(head==tail)return;
  const auto& e=ring[tail%32];char line[112];
  int n=snprintf(line,sizeof(line),"[M72RX] %u %u %08lx %08lx %08lx %08lx %08lx\n",unsigned(e.status),unsigned(e.port),(unsigned long)e.seq,(unsigned long)e.start,(unsigned long)e.end,(unsigned long)e.sdk,(unsigned long)e.eth);
  auto rc=Pool61::send(line,n,sizeof(line));
  if(rc!=Pool61::WAIT){++tail;if(rc==Pool61::WRITE_ERROR)++errors;}
}
}
#ifndef TX60_HOST_TEST
extern "C" int __wrap_hostap_input(void* a,void* b,int c,int d){
  if(!Tx60::taskContext()||!M72::enabled)return __real_hostap_input(a,b,c,d);
  const uintptr_t eb=reinterpret_cast<uintptr_t>(b);
  if(!M72::dram(eb,4)){++M72::invalid;return __real_hostap_input(a,b,c,d);}
  const uint32_t start=micros();const unsigned i=M72::book.enter(eb,start);
  M72::book.slots[i].boundary=M73::inspect(eb,start,M72::book.slots[i].mac);
  const int result=__real_hostap_input(a,b,c,d);
  // Never dereference EB after real hostap_input: it may have recycled it.
  M72::book.finish(i,eb,start,micros());return result;
}
extern "C" int __wrap_ethernet_input(void* p,void* n){
  if(!Tx60::taskContext()||!M72::enabled||reinterpret_cast<uintptr_t>(n)!=M72::iface)return __real_ethernet_input(p,n);
  ++M72::sdkCalls;M72::Scope scope{};scope.sdk=micros();const uintptr_t raw=reinterpret_cast<uintptr_t>(p);
  // SDK pbuf (not LWIP2 pbuf): +16 is EB; EB+0 is back-reference.
  // Read only before real ethernet_input frees the SDK pbuf.
  if(M72::dram(raw,20)){
    const uintptr_t eb=Pool61::readWord(raw+16);
    if(M72::dram(eb,4)&&Pool61::readWord(eb)==raw)scope.match=M72::book.take(eb,scope.sdk,scope.stamp);
    else ++M72::invalid;
  }else ++M72::invalid;
  if(scope.match&&scope.stamp.boundary)M73::sdk(scope.stamp.eb,scope.stamp.start);
  auto* prior=M72::active;M72::active=&scope;
  const int rc=__real_ethernet_input(p,n);M72::active=prior;return rc;
}
#endif
