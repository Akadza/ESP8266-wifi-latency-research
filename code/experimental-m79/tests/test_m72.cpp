#include "../M68Wpa/M72Core.h"
#include <cassert>
#include <cstdio>
int main(){
 volatile uintptr_t slot=0x4023bdb4;
 const uintptr_t original=0x4023bdb4,hook=0x40201368;
 uintptr_t before=0,after=0;
 assert(M72::installCallback(&slot,original,hook,before,after));
 assert(before==original&&after==hook&&slot==hook);
 assert(M72::installCallback(&slot,original,hook,before,after)&&before==hook);
 slot=0x40209999;
 assert(!M72::installCallback(&slot,original,hook,before,after)&&slot==0x40209999);
 assert(!M72::installCallback(&slot,original,original,before,after)&&slot==0x40209999);
 assert(!M72::installCallback(nullptr,original,hook,before,after));
 M72::Book b; M72::Stamp s;
 auto i=b.enter(0x3ffe9000,100);b.slots[i].mac={0xfff0,9,16,true};b.finish(i,0x3ffe9000,100,150);
 assert(b.take(0x3ffe9000,200,s)&&s.start==100&&s.end==150&&s.mac.valid&&s.mac.sc==0xfff0&&s.mac.fc==9);
 assert(!b.take(0x3ffe9000,201,s)&&b.absent==1);
 i=b.enter(1,0xfffffff0);b.finish(i,1,0xfffffff0,5);
 assert(b.take(1,10,s));i=b.enter(2,100);b.finish(i,2,100,200);
 assert(!b.take(2,2000200,s)&&b.stale==1);
 i=b.enter(3,10);b.slots[i].mac={0x30,9,16,true};auto j=b.enter(3,20);assert(!b.slots[j].mac.valid);b.finish(i,3,10,30);
 assert(i==j&&!b.take(3,40,s)&&b.replaced==1);
 for(unsigned k=1;k<=33;++k)b.enter(k,k);
 assert(b.evicted==1&&!b.take(1,34,s));
 assert(M72::dram(0x3ffe8000,20)&&!M72::dram(0x3fffffff,20)&&!M72::dram(0x3ffe8001,4));
 std::puts("PASS M72 callback compare/install/readback, unexpected slot unchanged, EB match and expiry");
}
