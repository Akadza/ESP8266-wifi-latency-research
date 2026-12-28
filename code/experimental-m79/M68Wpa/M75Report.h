#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
namespace M75Report {
enum Result { WAIT, SENT, WRITE_ERROR };
// Task-context only. A complete line is admitted only by a nonblocking sender.
struct Queue {
  static constexpr unsigned CAP=8, WIDTH=128;
  uint32_t reports=0, formatErrors=0, writeErrors=0, skipped=0;
  bool active() const { return next_<count_; }
  bool begin(){
    if(active()){++skipped;return false;}
    next_=count_=0; building_=true; return true;
  }
  template<class... A> bool add(const char* fmt,A... a){
    if(!building_)return false;
    if(count_==CAP){cancelFormat();return false;}
    const int n=snprintf(lines_[count_],WIDTH,fmt,a...);
    if(n<=0 || size_t(n)>=WIDTH){cancelFormat();return false;}
    lengths_[count_++]=uint8_t(n);return true;
  }
  template<class Sender> void drain(Sender send){
    building_=false;
    if(!active())return;
    const auto rc=send(lines_[next_],int(lengths_[next_]),sizeof(lines_[next_]));
    if(rc==WAIT)return;
    if(rc==WRITE_ERROR){++writeErrors;next_=count_;return;}
    if(++next_==count_)++reports;
  }
 private:
  char lines_[CAP][WIDTH]{};
  uint8_t lengths_[CAP]{};
  unsigned next_=0,count_=0;
  bool building_=false;
  void cancelFormat(){++formatErrors;next_=count_=0;building_=false;}
};
}
