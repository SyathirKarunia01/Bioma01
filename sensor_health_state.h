#pragma once
#include <Arduino.h>
namespace SensorHealth {
enum State { OK, WARNING, ERROR };
inline const char* const labels[]={"NORMAL","WARNING","ERROR"};
inline const char* const names[]={"AHT20","BMP280","SOIL","ESP32-S3"};
enum Fault { NoAck=2, ShortRead=16, Busy, NotReady, BadData, WrongChip, Rail, Spike, DriverFailure, UnstableADC, ADCTimeout, ADCStale };
constexpr uint8_t errorThreshold=3;
struct Sensor {
 State state=WARNING;
 uint32_t last=0;
 uint8_t failures=0, successes=0, retries=0;
 int error=0;
 bool seen=false;
 State display(uint32_t now) const {return state==OK&&now-last>=15000?WARNING:state;}
 bool fresh() const {return seen&&!failures&&display(millis())==OK;}
 const char* status(uint32_t now) const {
   if(display(now)==ERROR)return "ERROR";
   if(!seen&&!failures)return "WAITING";
   if(seen&&failures==1&&display(now)==OK)return "LAST";
   return labels[display(now)];
 }
};
extern Sensor sensors[4];
const char* fault(int);
}
