#pragma once
#include "soil_adc_state.h"
namespace SoilADC {
inline void init(){if(enabled)return;analogReadResolution(12);analogSetPinAttenuation(SOIL_PIN,ADC_11db);enabledAt=millis();enabled=true;sampledAt=enabledAt-5;}
inline void tick(uint32_t now){
 if(!enabled||now-sampledAt<5)return;
 if(now-sampledAt>100||(window.count&&now-window.startedAt>=freshnessMs))window={};
 sampledAt=now;if(!window.count)window.startedAt=now;window.add(analogRead(SOIL_PIN));
 if(window.count==16){latest=window;window={};at=now;complete=true;++sequence;
  if(good(latest)){successful=true;lastSuccess=now;}}
}
}
