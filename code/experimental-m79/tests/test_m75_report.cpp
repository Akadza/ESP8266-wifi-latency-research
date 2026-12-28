#include "M75Report.h"
#include <cassert>
#include <string>
#include <vector>
int main(){
 using namespace M75Report;
 Queue q; std::vector<std::string> log; size_t free=0; unsigned attempts=0; bool shortWrite=false;
 auto send=[&](const char* s,int n,size_t cap){
   ++attempts; assert(n>0 && size_t(n)<cap);
   if(size_t(n)>free)return WAIT;
   if(shortWrite)return WRITE_ERROR;
   log.emplace_back(s,size_t(n)); return SENT;
 };
 assert(q.begin()); assert(q.add("one %d\n",42)); assert(q.add("two\n")); assert(q.active());
 q.drain(send); assert(log.empty() && q.active() && attempts==1);
 assert(!q.begin() && q.skipped==1);
 free=127; q.drain(send); assert(log.size()==1 && log[0]=="one 42\n" && q.active());
 q.drain(send); assert(log.size()==2 && log[1]=="two\n" && !q.active() && q.reports==1);
 q.drain(send); assert(attempts==3);
 assert(q.begin()); assert(q.add("next\n")); shortWrite=true; q.drain(send);
 assert(!q.active() && q.writeErrors==1 && q.reports==1);
 shortWrite=false;
 assert(q.begin()); std::string tooLong(128,'a'); assert(!q.add("%s",tooLong.c_str()));
 assert(!q.active() && q.formatErrors==1);
 assert(q.begin()); for(unsigned i=0;i<Queue::CAP;i++)assert(q.add("%u\n",i));
 assert(!q.add("overflow\n") && !q.active() && q.formatErrors==2);
 assert(q.begin()); assert(q.add("recovered\n")); q.drain(send);
 assert(q.reports==2 && !q.active() && log.back()=="recovered\n");
}
