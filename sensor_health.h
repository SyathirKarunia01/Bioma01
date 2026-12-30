#pragma once
#include "sensor_health_state.h"
namespace PlantEngine {void record(unsigned,uint32_t,int);}
namespace SensorHealth {
Sensor sensors[4];
const char* fault(int code){
 switch(code){case -1:return "BUS UNAVAILABLE";case 0:return "OK";case 2:return "NO ACK";case ShortRead:return "SHORT READ";
 case Busy:case NotReady:return "NOT READY";case WrongChip:return "WRONG CHIP";
 case BadData:return "BAD DATA";case Rail:return "ADC SATURATED";case Spike:return "ADC JUMP";
 case UnstableADC:return "ADC UNSTABLE";case ADCTimeout:return "ADC TIMEOUT";case ADCStale:return "ADC DATA STALE";
 case DriverFailure:return "DRIVER ERROR";default:return "I2C ERROR";}
}
struct Event {uint32_t at; uint8_t sensor; State state; int code;};
Event events[16]{};
unsigned head=0,count=0;
int bus[2]={-1,-1};  // Last transport result, independently per address.
void record(unsigned i,uint32_t now,int code){
 PlantEngine::record(i,now,code);
 auto &s=sensors[i]; State before=s.state;
 if(code){
   // A jump is a filter rejection, not evidence of ADC saturation.
   if(i==2&&((s.error==Rail)!=(code==Rail)))s.failures=0;
   s.error=code;s.successes=0;if(s.failures<255)++s.failures;
   s.retries=s.failures-1;
   if(s.failures>=errorThreshold&&!(i==2&&code==Spike))s.state=ERROR;
   else if(s.failures>=2||!s.seen)s.state=WARNING;
 }else{
   s.last=now;s.seen=true;s.failures=0;s.error=0;s.retries=0;
   if(s.successes<255)++s.successes;
   s.state=OK;
 }
 if(before!=s.state || (code&&s.failures<=3)){
   events[head]={now,uint8_t(i),s.state,code};head=(head+1)%16;if(count<16)++count;
   Serial.printf("Sensor %s %s code=%d fail=%u good=%u uptime=%lu\n",names[i],labels[s.state],code,s.failures,s.successes,(unsigned long)now);
 }
}
}
