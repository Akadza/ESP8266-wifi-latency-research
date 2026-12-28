#include "M78Core.h"
#include <cassert>
int main(){
 volatile M78::Stage s{};
 M78::mark(s,0,0);M78::mark(s,42,3);
 assert(s.first==0&&s.last==42&&s.count==2&&s.context==3);
 for(unsigned i=0;i<300;i++)M78::mark(s,i,0);
 assert(s.count==255&&s.first==0&&s.last==299);
 const uint32_t base=0xfffffff0U,end=0x40;assert(end-base==80);
 M78::Event e{};e.span=8000;e.count[M78::Enable]=2;e.first[M78::Enable]=100;e.lastEnable=7999;
 assert(M78::plausible(e,100));e.lastEnable=9000;assert(!M78::plausible(e,100));
 e.lastEnable=99;assert(!M78::plausible(e,100));e.lastEnable=100;assert(!M78::plausible(e,10000001));
 e.count[M78::Fetch]=1;e.first[M78::Fetch]=8001;assert(!M78::plausible(e,100));
 M78::Journal j;for(unsigned i=0;i<16;i++)assert(j.push(e));assert(!j.push(e)&&j.lost==1);
 j.tail++;assert(j.push(e));assert(j.head-j.tail==16);
}
