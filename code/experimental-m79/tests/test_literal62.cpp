#include "Pool61Core.h"
#include <cassert>
#include <map>
#include <cstdio>
struct Mem {std::map<uintptr_t,uint8_t> b; void put(uintptr_t a,uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)b[a+i]=(v>>(8*i))&255;} uint32_t operator()(uintptr_t a)const{assert((a&3)==0);uint32_t v=0;for(unsigned i=0;i<4;++i){auto it=b.find(a+i);if(it!=b.end())v|=uint32_t(it->second)<<(8*i);}return v;}};
int main(){using namespace Pool61;
 for(bool m62:{false,true}){Mem m;uintptr_t a=m62?0x40232444:0x402361f4,s=m62?0x4023290c:0x402366b8;uintptr_t ah=a-(m62?16:12),sb=s-(m62?16:12),out=0;
 m.put(a+0x11,m62?0xfff7e1:0xfff8e1,3);m.put(a+0x24,m62?0xfff301:0xfff401,3);m.put(s+0x13,m62?0xfff7c1:0xfff8c1,3);
 assert(literalSite(a,0x11,0xe1,m,out)&&out==ah);assert(literalSite(a,0x24,1,m,out)&&out==ah);assert(literalSite(s,0x13,0xc1,m,out)&&out==sb);
 m.put(a+0x11,0xfff7e0,3);assert(!literalSite(a,0x11,0xe1,m,out));m.put(a+0x11,0xff01e1,3);assert(!literalSite(a,0x11,0xe1,m,out));assert(!literalSite(a+1,0x11,0xe1,m,out));}
 puts("literal62: passed both linked layouts and rejection cases");}
