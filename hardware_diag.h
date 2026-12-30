#pragma once
#include <Arduino.h>
#include <algorithm>
#include <cmath>
#include <climits>
#include <esp_err.h>
#include <esp_system.h>
#include <esp_idf_version.h>
#include "buzzer.h"
#include "soil_adc.h"
#if ESP_IDF_VERSION_MAJOR >= 5 && __has_include(<driver/temperature_sensor.h>)
#include <driver/temperature_sensor.h>
#define BIOMA_TSENS 5
#elif ESP_IDF_VERSION_MAJOR == 4 && ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(4,4,2) && __has_include(<driver/temp_sensor.h>)
#include <driver/temp_sensor.h>
#define BIOMA_TSENS 4
#else
#define BIOMA_TSENS 0
#endif
namespace HardwareDiag {
struct Stats {
 unsigned n=0; double mean=0,m2=0,lo=0,hi=0;
 void add(double x){if(!std::isfinite(x)||n==UINT_MAX)return;if(!n)lo=hi=x;if(x<lo)lo=x;if(x>hi)hi=x;
 double d=x-mean;mean+=d/++n;m2+=d*(x-mean);}
 double sd()const{return n>1?sqrt(fmax(0,m2/(n-1))):0;}
};
constexpr bool rail(int x){return x==0||x==4095;}
constexpr bool nearRail(int x){return DiagnosticMath::raw(x)&&(x<=40||x>=4055);}
static_assert(rail(0)&&rail(4095)&&!rail(2048)&&nearRail(4055),"ADC boundaries");
inline Stats temp, adcStats;
inline uint32_t tempGoodAt=0,tempAt=0,tempErrors=0,adcAt=0,adcDuration=0;
inline unsigned interval=2000,warning=0,critical=0,noise=80;
inline bool audio=false,tempReady=false,tempTried=false,tempOK=false;
inline float current=NAN;
inline esp_err_t tempInitError=ESP_ERR_NOT_SUPPORTED;
inline uint32_t thermalNoticeAt=0;
inline bool thermalNotified=false;
constexpr bool elapsed(uint32_t now,uint32_t since,uint32_t ms){return now-since>=ms;}
static_assert(elapsed(4,UINT32_MAX-4,9)&&!elapsed(4,UINT32_MAX-4,10),"Timer rollover");
constexpr int thermalLevel(double t,unsigned warn,unsigned crit,int prior){
 return crit&&t>=double(crit)-(prior==2?2:0)?2:warn&&t>=double(warn)-(prior==1?2:0)?1:0;
}
static_assert(thermalLevel(79,60,80,2)==2&&thermalLevel(77,60,80,2)==1&&thermalLevel(59,60,80,0)==0,"Thermal hysteresis");
inline double smooth=NAN,rate=0;
inline int thermal=0,trend=0,candidate=0,agree=0;
#if BIOMA_TSENS==5
inline temperature_sensor_handle_t tsens=nullptr;
#endif
constexpr unsigned nextTolerance(int x){return x<20||x>=200?20:unsigned(x/20+1)*20;}
constexpr unsigned safeInterval(unsigned x){return x>=1000&&x<=10000&&x%1000==0?x:2000;}
static_assert(nextTolerance(190)==200&&nextTolerance(200)==20&&nextTolerance(-1)==20,"Tolerance bounds");
static_assert(safeInterval(0)==2000&&safeInterval(10000)==10000,"Thermal interval");
inline bool tempFresh(uint32_t now){return tempOK&&now-tempGoodAt<3*safeInterval(interval);}
inline void thermalTick(uint32_t now){
 interval=safeInterval(interval);
 if(critical&&(critical<26||critical>98))critical=0;
 if(warning&&(warning<25||warning>95||(critical&&warning>=critical)))warning=0;
 if(!tempTried){tempTried=true;
#if BIOMA_TSENS==5
 temperature_sensor_config_t config=TEMPERATURE_SENSOR_CONFIG_DEFAULT(20,100);
 tempInitError=temperature_sensor_install(&config,&tsens);
 if(tempInitError==ESP_OK){
  tempInitError=temperature_sensor_enable(tsens);
  if(tempInitError!=ESP_OK){const auto cleanup=temperature_sensor_uninstall(tsens);
   if(cleanup==ESP_OK)tsens=nullptr;else Serial.printf("[CHIP] uninstall error %d\n",int(cleanup));}
 }
#elif BIOMA_TSENS==4
 temp_sensor_config_t config=TSENS_CONFIG_DEFAULT();config.dac_offset=TSENS_DAC_L1;
 tempInitError=temp_sensor_set_config(config);
 if(tempInitError==ESP_OK)tempInitError=temp_sensor_start();
#endif
 tempReady=tempInitError==ESP_OK;
 Serial.printf("[CHIP] IDF %s driver=%d init=%s\n",esp_get_idf_version(),BIOMA_TSENS,esp_err_to_name(tempInitError));
 }
 if(!tempReady||now-tempAt<interval)return;
 uint32_t dt=now-tempAt;if(dt>=3*interval){smooth=NAN;agree=0;trend=-1;}tempAt=now;float t=NAN;esp_err_t err=ESP_ERR_NOT_SUPPORTED;
#if BIOMA_TSENS==5
 err=temperature_sensor_get_celsius(tsens,&t);
#elif BIOMA_TSENS==4
 err=temp_sensor_read_celsius(&t);
#endif
 if(err!=ESP_OK||!isfinite(t)||t<20||t>100){if(!tempErrors||tempOK)Serial.printf("[CHIP] read unavailable at %lu ms (%d)\n",(unsigned long)now,int(err));if(tempErrors<UINT32_MAX)++tempErrors;tempOK=false;current=NAN;smooth=NAN;agree=0;trend=-1;return;}
 tempOK=true;tempGoodAt=now;current=t;temp.add(t);
 if(isfinite(smooth)){const double alpha=-std::expm1(-double(dt)/6952.12); // 25% at 2 s
 double next=smooth+alpha*(t-smooth);rate=(next-smooth)*60000./dt;smooth=next;
 int nextTrend=rate>6?3:rate>1.5?2:rate< -1.5?1:0;
 if(nextTrend!=candidate){candidate=nextTrend;agree=0;trend=-1;}if(agree<3&&++agree==3)trend=candidate;
 }else{smooth=t;trend=-1;}
 const int next=thermalLevel(t,warning,critical,thermal);
 if(next!=thermal&&next){
  Serial.printf("[CHIP] threshold %d at %lu ms\n",next,(unsigned long)now);
  if(audio&&(!thermalNotified||elapsed(now,thermalNoticeAt,10000))){
   Buzzer::notify(millis(),180);thermalNotified=true;thermalNoticeAt=now;
  }
 }
 thermal=next;
}
inline constexpr unsigned adcLimit=3200; // 200 complete batches
constexpr bool adcExpired(uint32_t now,uint32_t since){return elapsed(now,since,1000);}
static_assert(!adcExpired(499,UINT32_MAX-499)&&adcExpired(500,UINT32_MAX-499),"ADC timeout rollover");
inline bool adcRun=false, adcComplete=false;
inline unsigned adcTotal=0,adcBad=0, adcRails=0, adcNear=0, adcUnstable=0;
inline int raw=-1, samples[64], sampleHead=0,sampleCount=0;
inline SoilADC::Batch diagnosticBatch;
inline uint32_t diagnosticAt=0, diagnosticOKAt=0, diagnosticSequence=0;
inline bool diagnosticOK=false, adcTimeout=false;
inline void clearADC(){
 adcStats={};adcTotal=adcBad=adcDuration=adcRails=adcNear=adcUnstable=0;
 sampleCount=sampleHead=0;raw=-1;adcComplete=false;
 diagnosticBatch={};diagnosticAt=diagnosticOKAt=0;diagnosticOK=adcTimeout=false;
 adcAt=millis();diagnosticSequence=SoilADC::sequence;
}
inline void stopADC(uint32_t now){if(adcRun)adcDuration=now-adcAt;adcRun=false;}
inline void adcObserve(int x,bool valid,uint32_t now){
 if(!adcRun||adcTotal>=adcLimit)return;
 ++adcTotal;adcDuration=now-adcAt;
 if(!valid||!DiagnosticMath::raw(x)){++adcBad;return;}
 raw=x;adcStats.add(x);adcRails+=rail(x);adcNear+=nearRail(x);
 samples[sampleHead]=x;sampleHead=(sampleHead+1)%64;if(sampleCount<64)++sampleCount;
}
constexpr bool batchEligible(uint32_t seq,uint32_t seen,uint32_t start,uint32_t first){
 return seq!=seen&&first-start<0x80000000u;
}
static_assert(!batchEligible(7,7,10,11)&&!batchEligible(8,7,10,9)&&batchEligible(0,UINT32_MAX,UINT32_MAX,0),"ADC sequence and batch start");
inline void adcTick(uint32_t now){
 if(diagnosticOK&&elapsed(now,diagnosticOKAt,500))diagnosticOK=false;
 if(!adcRun)return;
 if(adcExpired(now,diagnosticBatch.count?diagnosticAt:adcAt)){
  adcTimeout=true;diagnosticOK=false;stopADC(now);return;
 }
 const auto& batch=SoilADC::latest;
 const auto seq=SoilADC::sequence;
 if(seq==diagnosticSequence)return;
 const bool eligible=batchEligible(seq,diagnosticSequence,adcAt,batch.startedAt);
 diagnosticSequence=seq;
 if(!eligible||batch.count!=SoilADC::Batch::size||elapsed(now,SoilADC::at,500))return;
 diagnosticBatch=batch;diagnosticAt=SoilADC::at;
 diagnosticOK=!batch.invalid&&!nearRail(batch.lo)&&!nearRail(batch.hi)&&DiagnosticMath::stable(batch.lo,batch.hi,noise);
 if(diagnosticOK)diagnosticOKAt=diagnosticAt;
 if(!batch.invalid&&!DiagnosticMath::stable(batch.lo,batch.hi,noise))++adcUnstable;
 for(unsigned i=0;i<batch.count;++i)adcObserve(batch.values[i],DiagnosticMath::raw(batch.values[i]),now);
 if(adcTotal>=adcLimit){adcComplete=true;stopADC(now);}
}
inline double medianOf(const int* values,unsigned n){
 if(!values||!n||n>64)return NAN;
 int sorted[64];std::copy_n(values,n,sorted);std::sort(sorted,sorted+n);
 return .5*sorted[(n-1)/2]+.5*sorted[n/2];
}
inline bool diagnosticTests(){
 SoilADC::Batch b;
 for(int i=0;i<16;++i)b.add(1000+i);
 if(b.mean()!=1008||b.raw!=1015||b.lo!=1000||b.hi!=1015||b.invalid||b.rails)return false;
 SoilADC::Batch bad;bad.add(0);bad.add(4095);bad.add(-1);
 SoilADC::Batch empty, invalid;for(unsigned i=0;i<16;++i)invalid.add(-1);
 if(empty.mean()!=-1||invalid.invalid!=16||invalid.raw!=-1||invalid.mean()!=-1)return false;
 const int group[]={4095,0,30,10};
 if(medianOf(group,4)!=20||!std::isnan(medianOf(group,0))||!nearRail(40)||nearRail(-1)||nearRail(41))return false;
 Stats stats;stats.add(NAN);stats.add(INFINITY);stats.add(20);stats.add(30);
 stats.add(INFINITY);
 Stats reset=stats;reset={};
 if(reset.n||reset.mean||reset.m2||!adcExpired(1050,50)||adcExpired(1049,50)||batchEligible(5,5,10,12))return false;
 return bad.rails==2&&bad.invalid==1&&bad.raw==4095&&bad.mean()==-1&&
 std::abs(stats.sd()-std::sqrt(50.))<1e-9&&stats.n==2&&stats.mean==25&&stats.lo==20&&stats.hi==30&&nextTolerance(180)==200;
}
inline void tick(uint32_t now){thermalTick(now);adcTick(now);}
inline double median(){return medianOf(samples,sampleCount);}
inline const char* chipStatus(){
 if(!tempTried)return "CHIP NOT TESTED";
 if(!tempReady)return BIOMA_TSENS?"CHIP INIT ERROR":"SENSOR NOT AVAILABLE";
 if(!tempOK)return tempErrors?"CHIP READ ERROR":"CHIP NOT TESTED";
 if(!tempFresh(millis()))return "CHIP STALE";
 return thermal==2?"CHIP CRITICAL":thermal?"CHIP WARNING":"CHIP NORMAL";
}
inline const char* adcStatus(){return SoilADC::latest.count&&millis()-SoilADC::at>=500?"ADC DATA STALE":SoilADC::quality(SoilADC::latest,SoilADC::tolerance);}
}
