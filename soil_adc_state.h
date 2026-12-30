#pragma once
#include <Arduino.h>
#include "diagnostic_math.h"
#include "soil_delivery.h"
namespace SoilADC {
struct Batch {
 static constexpr unsigned size=16;
 int values[size]={};
 uint32_t startedAt=0;
 unsigned count=0, invalid=0, rails=0;
 int lo=4095, hi=0, raw=-1;
 long sum=0;
 void add(int x){if(count>=size)return;values[count++]=x;if(!DiagnosticMath::raw(x)){++invalid;return;}
  raw=x;lo=min(lo,x);hi=max(hi,x);sum+=x;rails+=!DiagnosticMath::adc(x);}
 int mean()const{return count==16&&!invalid?DiagnosticMath::mean16(sum):-1;}
};
inline Batch window, latest;
inline bool enabled=false, successful=false, complete=false;
inline uint32_t sequence=0, enabledAt=0, at=0, lastSuccess=0, sampledAt=0;
inline int tolerance=80;
inline const char* quality(const Batch& b,int limit){
 if(b.count!=16)return "NOT TESTED";
 if(b.invalid)return "INVALID SAMPLES";
 if(b.rails)return "ADC LIMIT / CLIP";
 return DiagnosticMath::stable(b.lo,b.hi,limit)?"STABLE ADC":"UNSTABLE ADC";
}
inline bool good(const Batch& b){return b.mean()>=0&&!b.rails&&DiagnosticMath::stable(b.lo,b.hi,tolerance);}
}
