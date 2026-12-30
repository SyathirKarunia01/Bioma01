#pragma once
#include <stdint.h>

namespace SoilADC {
constexpr uint32_t freshnessMs=500;
enum class Delivery { None, Fresh, Stale, Timeout };
struct Consumer {
 uint32_t sequence=0;
 bool seen=false, timedOut=false;
 constexpr Delivery poll(uint32_t now,uint32_t enabledAt,bool complete,
                         uint32_t seq,uint32_t first,uint32_t last){
  if(complete&&(!seen||seq!=sequence)){
   seen=true;sequence=seq;
   if(now-first>=freshnessMs){timedOut=true;return Delivery::Stale;}
   timedOut=false;return Delivery::Fresh;
  }
  if(!timedOut&&now-(complete?last:enabledAt)>=freshnessMs){
   timedOut=true;return Delivery::Timeout;
  }
  return Delivery::None;
 }
};
constexpr bool deliveryChecks(){
 Consumer c;
 return c.poll(499,0,false,0,0,0)==Delivery::None&&
        c.poll(500,0,false,0,0,0)==Delivery::Timeout&&
        c.poll(501,0,false,0,0,0)==Delivery::None&&
        c.poll(600,0,true,UINT32_MAX,525,600)==Delivery::Fresh&&
        c.poll(601,0,true,UINT32_MAX,525,600)==Delivery::None&&
        c.poll(680,0,true,0,605,680)==Delivery::Fresh&&
        c.poll(1280,0,true,1,760,1200)==Delivery::Stale&&
        c.poll(1281,0,true,1,760,1200)==Delivery::None&&
        c.poll(1360,0,true,2,1285,1360)==Delivery::Fresh;
}
static_assert(deliveryChecks(),"ADC delivery and recovery");
static_assert(Consumer{}.poll(30,0,true,0,UINT32_MAX-44,30)==Delivery::Fresh,
              "ADC timestamp rollover");
}
