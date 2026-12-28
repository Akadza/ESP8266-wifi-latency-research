#pragma once
#include <stdint.h>
#include <stddef.h>
namespace Syn59Probe {
struct Packet { uint32_t seq,ack; uint16_t port; };
static uint16_t u16(const uint8_t* b){return (uint16_t(b[0])<<8)|b[1];}
static uint32_t u32(const uint8_t* b){return (uint32_t(b[0])<<24)|(uint32_t(b[1])<<16)|(uint32_t(b[2])<<8)|b[3];}
// Inspect only a bounded header prefix; total describes the complete packet.
static bool parse(const uint8_t* b,size_t n,size_t total,bool eth,bool tx,Packet& p){
  if(!b||n>total) return false;
  if(eth){if(n<14||u16(b+12)!=0x0800) return false;b+=14;n-=14;total-=14;}
  if(n<20||(b[0]>>4)!=4||b[9]!=6||(u16(b+6)&0x3fff)) return false;
  const size_t ihl=(b[0]&15U)*4U, len=u16(b+2);
  if(ihl<20||n<ihl+20||len<ihl+20||len>total) return false;
  const uint32_t ap=0xc0a80401U,client=tx?u32(b+16):u32(b+12);
  if((tx?u32(b+12):u32(b+16))!=ap||(client&0xffffff00U)!=0xc0a80400U||client==ap) return false;
  const uint8_t* tcp=b+ihl;
  const size_t thl=(tcp[12]>>4)*4U;
  if(thl<20||len<ihl+thl) return false;
  if((tcp[13]&0x17U)!=(tx?0x12U:2U)||u16(tcp+(tx?0:2))!=80) return false;
  p={u32(tcp+4),u32(tcp+8),u16(tcp+(tx?2:0))}; return true;
}
}
