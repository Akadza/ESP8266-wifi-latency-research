#pragma once
#include <stdint.h>
#include <stddef.h>
namespace M75 {
struct Packet {uint32_t seq=0,ack=0;uint16_t port=0,ipId=0,payload=0;uint8_t flags=0;};
struct Mac {uint16_t sc=0;uint8_t fc=0,tid=0;bool valid=false;};
static uint16_t u16(const uint8_t* b){return uint16_t(uint16_t(b[0])<<8|b[1]);}
static uint32_t u32(const uint8_t* b){return uint32_t(b[0])<<24|uint32_t(b[1])<<16|uint32_t(b[2])<<8|b[3];}
// Inspect only the bounded Ethernet/IP/TCP prefix; never inspect payload.
static bool parse(const uint8_t* b,size_t n,size_t total,Packet& out){
  if(!b||n>total||n<54||u16(b+12)!=0x0800)return false;
  b+=14;n-=14;total-=14;
  if((b[0]>>4)!=4||b[9]!=6||(u16(b+6)&0x3fff))return false;
  const size_t ihl=(b[0]&15U)*4U,len=u16(b+2);
  if(ihl<20||n<ihl+20||len<ihl+20||len>total)return false;
  const uint32_t src=u32(b+12);
  if(u32(b+16)!=0xc0a80401U||(src&0xffffff00U)!=0xc0a80400U||src==0xc0a80401U)return false;
  const uint8_t* tcp=b+ihl;const size_t thl=(tcp[12]>>4)*4U;
  if(thl<20||len<ihl+thl||u16(tcp+2)!=80)return false;
  const uint8_t flags=tcp[13];const size_t payload=len-ihl-thl;
  // ACK (with optional ECN flags), no SYN/FIN/RST; data and pure ACK distinguished by length.
  if((flags&0x17U)!=0x10U||(!payload&&(flags&0x28U)))return false;
  out={u32(tcp+4),u32(tcp+8),u16(tcp),u16(b+4),uint16_t(payload),flags};return true;
}
// A single record per delivered TCP segment; never log every radio retry.
// Status 0: no matched SDK stamp, 1: stamp only, 2: stamp + MAC header.
struct Event {
  Packet pkt{};
  uint32_t host=0,done=0,sdk=0,eth=0;
  Mac mac{};
  uint8_t status=0;
};
struct Journal {
  static constexpr unsigned N=32;
  Event ring[N]{};
  uint32_t head=0,tail=0,ack=0,data=0,matched=0,missing=0,macMissing=0,lost=0,sent=0,errors=0,peak=0;
  void add(const Event& e){
    if(e.pkt.payload)++data;else ++ack;
    if(e.status){++matched;if(e.status!=2)++macMissing;}else ++missing;
    if(head-tail>=N){++lost;return;}
    ring[head++%N]=e;const uint32_t depth=head-tail;if(depth>peak)peak=depth;
  }
  const Event* front()const{return head==tail?nullptr:&ring[tail%N];}
  void pop(bool ok){if(head==tail)return;++tail;if(ok)++sent;else ++errors;}
};
static_assert(sizeof(Event)<=44,"M75 event exceeds RAM budget");
}
