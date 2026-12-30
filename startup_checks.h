#pragma once
#include <stddef.h>
#include <stdint.h>

namespace StartupChecks {
constexpr bool jobIndexValid(size_t index, size_t count){return index<count;}
static_assert(jobIndexValid(0,11)&&jobIndexValid(10,11)&&
              !jobIndexValid(11,11)&&!jobIndexValid(0,0));

// Unsigned elapsed time rejects batches begun before this job, even at rollover.
constexpr bool adcBatchInTime(uint32_t baseline,uint32_t sequence,uint32_t job,
                              uint32_t start,uint32_t end){
  return sequence!=baseline&&end-job<1000&&start-job<=end-job;
}
static_assert(adcBatchInTime(0xffffffffu,0,0xfffffff0u,0xfffffff5u,10)&&
              !adcBatchInTime(1,1,10,12,30)&&!adcBatchInTime(1,2,10,9,30)&&
              !adcBatchInTime(1,2,10,12,1010));

struct OledProbe {
  static constexpr uint8_t limit=3;
  uint8_t failures=0;
  constexpr bool record(bool ok){
    if(ok)failures=0;
    else if(failures<limit)++failures;
    return failures==limit;
  }
};
constexpr bool probeTests(){
  OledProbe p;
  return !p.record(false)&&!p.record(false)&&!p.record(true)&&
         !p.record(false)&&!p.record(false)&&p.record(false)&&
         p.record(false)&&!p.record(true);
}
static_assert(probeTests(),"OLED disconnect debounce");
constexpr bool resetDisplayReady(bool online,uint8_t probeFailures,bool dirty,bool currentView){
 return online&&!probeFailures&&!dirty&&currentView;
}
static_assert(resetDisplayReady(true,0,false,true)&&
              !resetDisplayReady(false,0,false,true)&&
              !resetDisplayReady(true,1,false,true)&&
              !resetDisplayReady(true,0,true,true)&&
              !resetDisplayReady(true,0,false,false),"reset confirmation requires current transmitted view");
// A successful transfer from another view or session cannot authorize erase.
struct ResetViewStamp {
 bool valid=false;
 uint32_t session=0, sequence=0;
 unsigned phase=0;
 bool erase=false;
 constexpr bool matches(uint32_t id,uint32_t seq,unsigned view,bool selection) const {
   return valid&&session==id&&sequence==seq&&phase==view&&erase==selection;
 }
};
constexpr ResetViewStamp resetFixture{true,7,42,2,true};
static_assert(resetFixture.matches(7,42,2,true)&&
             !resetFixture.matches(8,42,2,true)&&!resetFixture.matches(7,43,2,true)&&
             !resetFixture.matches(7,42,1,true)&&!resetFixture.matches(7,42,2,false)&&
             !ResetViewStamp{}.matches(0,0,0,false),"reset frame identity");
}
