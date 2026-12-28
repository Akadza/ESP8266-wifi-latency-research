#include "M79Core.h"
#include <cassert>
int main(){
 M79::Ring r{};
 for(unsigned i=0;i<100;i++)r.add(i,i+1,i+2,i+3,i+4,i+5);
 assert(r.head==100);
 for(unsigned i=36;i<100;i++){auto& e=r.items[i&63];assert(e.cycle==i&&e.p==i+1&&e.a==i+2&&e.b==i+3&&e.states==i+4&&e.tag==i+5);}
 assert(M79::extent(100,95,true)==17);
 assert(M79::extent(100,95,false)==9);
 assert(M79::extent(100,20,true)==64);
 assert(M79::extent(2,0xfffffffeU,true)==16);
 assert(M79::dram(0x3ffe8000,40)&&!M79::dram(0x3ffe8001,40)&&!M79::dram(0x3ffffffc,40));
 assert(sizeof(M79::Ring)==1540&&sizeof(M79::Capture)<=1600);
}
