#pragma once
#include <stdint.h>
#include <stddef.h>
namespace M63 {
// Pinned SDK305 hostap_input clone call and its stock failure-cleanup path.
static constexpr unsigned CALL_OFF=0x47f, RET_OFF=0x482;
static constexpr uintptr_t DRAM_LO=0x3ffe8000U, DRAM_HI=0x40000000U;
static bool dram(uintptr_t p,size_t n){return p>=DRAM_LO&&p<DRAM_HI&&n<=DRAM_HI-p;}
template<class R> static uint32_t bytes(uintptr_t p,unsigned n,R rd){
  const uintptr_t a=p&~uintptr_t(3);const unsigned sh=unsigned(p&3)*8;
  uint32_t w=rd(a)>>sh;if(sh+n*8>32)w|=rd(a+4)<<(32-sh);
  return n==4?w:w&((uint32_t(1)<<(n*8))-1);
}
template<class R> static uintptr_t callTarget(uintptr_t pc,R rd){
  const uint32_t ins=bytes(pc,3,rd);if((ins&63U)!=5)return 0;
  int32_t d=int32_t(ins>>6);if(d&0x20000)d-=0x40000;
  return uintptr_t(int32_t((pc&~uintptr_t(3))+4)+d*4);
}
// Step=0 means every check passed. A nonzero step identifies the first
// failure without dropping the startup guard or touching SDK memory.
struct SiteCheck {
  unsigned step=0;
  uintptr_t address=0, actual=0, expected=0;
};
template<class R> static SiteCheck checkSite(uintptr_t base,uintptr_t wrap,uintptr_t freeFn,R rd){
  if(base<0x40200000U||base>0x402ff000U||(base&3))return {1,base,base,0};
  if(wrap<0x40200000U||wrap>=0x40300000U)return {2,wrap,wrap,0};
  if(freeFn<0x40200000U||freeFn>=0x40300000U)return {3,freeFn,freeFn,0};
  struct Check {unsigned off,n;uintptr_t expected;};
  const Check checks[]={
    {0x473,2,0x4138},{0x475,3,0x071342},{0x478,2,0x7128},
    {0x47a,2,0x440b},{0x47c,3,0x075342},{CALL_OFF,0,wrap},
    {RET_OFF,3,0x0c1266},{0x485,2,0x4128},{0x487,3,0x071252},
    {0x48a,2,0x551b},{0x48c,3,0x075252},{0x48f,0,freeFn},
    {0x492,2,0x6168},{0x497,3,0x11e607}
  };
  for(unsigned i=0;i<sizeof(checks)/sizeof(checks[0]);++i){
    const auto& c=checks[i];const uintptr_t pc=base+c.off;
    const uintptr_t actual=c.n?bytes(pc,c.n,rd):callTarget(pc,rd);
    if(actual!=c.expected)return {i+4,pc,actual,c.expected};
  }
  return {};
}
template<class R> static bool siteOK(uintptr_t base,uintptr_t wrap,uintptr_t freeFn,R rd){
  return checkSite(base,wrap,freeFn,rd).step==0;
}
// Deliberately not the lwIP2 pbuf type. Old SDK's clone is a single RAM
// allocation with payload at +56, tot_len/len at +8/+10, ref at +14.
// hostap_input has already decremented its original ref=1 to zero here.
// Fail open on any unrecognized header/ownership/packet layout.
template<class R> static unsigned classify(uintptr_t p,R rd){
  if((p&3)||!dram(p,56))return 0;
  if(rd(p)!=0||rd(p+4)!=p+56||rd(p+12)!=0||rd(p+16)!=0)return 0;
  const uint32_t lengths=rd(p+8);const unsigned len=lengths&0xffffU;
  if(len!=lengths>>16||len<34||len>1514||!dram(p+56,(len+3)&~3U))return 0;
  const uintptr_t payload=p+56;uint8_t b[56]{};
  const unsigned n=len<54?34:54;
  for(unsigned i=0;i<n;i+=4){const uint32_t w=rd(payload+i);for(unsigned j=0;j<4;++j)b[i+j]=uint8_t(w>>(j*8));}
  // The audited clone-only caller and the immutable AP-only/max=1 setup
  // are the scope boundary, not a station MAC allowlist. Accept any valid
  // individual source address (including locally administered addresses).
  // This is not an authentication check; no station-table lookup in TX.
  if(b[6]&1U)return 0;
  uint8_t source=0;for(unsigned i=0;i<6;++i)source|=b[6+i];
  if(!source)return 0;
  bool broadcast=true;for(unsigned i=0;i<6;++i)broadcast &= b[i]==255;
  // M69: only the audited station-originated clone, never local output.
  if(broadcast && len>=42 && b[12]==8 && b[13]==6){
    // Read the complete ARP header only after validating its length.
    const uint32_t a=rd(payload+20);
    if(b[14]==0 && b[15]==1 && b[16]==8 && b[17]==0 && b[18]==6 && b[19]==4 && (a&0xffffU)==0x0100U)return 7;
  }
  if(broadcast && len>=42 && b[12]==8 && b[13]==0 && b[14]==0x45){
    const unsigned total=(unsigned(b[16])<<8)|b[17];
    // Fixed bench subnet, no fragments, exact UDP length, NetBIOS only.
    if(total>=28 && total<=len-14 && !(b[20]&0x3f) && !b[21] && b[23]==17 &&
       b[30]==192 && b[31]==168 && b[32]==4 && b[33]==255){
      const uint32_t w=rd(payload+36);
      const unsigned dst=((w&255U)<<8)|((w>>8)&255U);
      const unsigned udp=((w>>16&255U)<<8)|(w>>24);
      if(udp==total-20 && (dst==137 || dst==138))return dst;
    }
  }
  if(b[12]==8&&b[13]==0&&(b[14]>>4)==4){
    const unsigned ihl=(b[14]&15)*4,total=(unsigned(b[16])<<8)|b[17];
    if(ihl<20||total<ihl||total>len-14||(b[30]&0xf0)!=0xe0)return 0;
    if(b[0]==1&&b[1]==0&&b[2]==0x5e&&b[3]==(b[31]&0x7f)&&b[4]==b[32]&&b[5]==b[33])return 4;
  }else if(len>=54&&b[12]==0x86&&b[13]==0xdd&&(b[14]>>4)==6&&b[38]==0xff){
    const unsigned pl=(unsigned(b[18])<<8)|b[19];if(pl>len-54)return 0;
    if(b[0]==0x33&&b[1]==0x33&&b[2]==b[50]&&b[3]==b[51]&&b[4]==b[52]&&b[5]==b[53])return 6;
  }
  return 0;
}
}
