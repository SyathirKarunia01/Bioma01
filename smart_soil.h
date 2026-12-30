#pragma once
namespace Advanced {bool calibrated(); float calibratedIndex(float);}
namespace Soil {
constexpr int ADC_MAX=4095;
enum MoisturePolarity : uint8_t { ADC_LOWER_WHEN_WET, ADC_HIGHER_WHEN_WET };
struct Config {
 MoisturePolarity polarity=ADC_LOWER_WHEN_WET;
 uint8_t mode=1,alpha=2,window=0,interval=0;
 int jump=350,edge[4]={20,40,60,80},low=30,high=80,hys=5,start=30,stop=50; // Legacy fields: preserve NVS layout and values.

} cfg,pending;
constexpr float alpha[]={.1,.2,.3,.5,.6,1};
constexpr int windows[]={5,10,20,50},intervals[]={1,5,10,30,60};
int ring[50],head=0,count=0,sum=0,last=-1,suspect=-1,condition=-1,alert=0;
uint32_t sequence=0, accepted=0, spikes=0;
float filtered=NAN,index=NAN;
bool changed=false;
// Session-only history. Both ADC values are 12-bit; 255 marks invalid percent.
struct Record {uint32_t time;uint32_t raw:12,filtered:12,percent:8;};
static_assert(sizeof(Record)==8,"Compact soil history entry");
struct History {
 Record values[1441];unsigned head=0,count=0;uint32_t at=0;
 void put(Record r){values[head]=r;head=(head+1)%1441;if(count<1441)++count;at=r.time;}
 const Record& get(unsigned i)const{return values[(head+1440-i)%1441];}
} recent,daily;
float percent(float x){
 if(!isfinite(x)||x<0||x>ADC_MAX)return NAN;
 if(Advanced::calibrated())return Advanced::calibratedIndex(x);
 return 100.f*(cfg.polarity==ADC_LOWER_WHEN_WET?ADC_MAX-x:x)/ADC_MAX;
}
float voltage=NAN;
void resetFilter(){head=count=sum=0;last=suspect=-1;filtered=index=NAN;condition=-1;alert=0;sOK=false;}
void init(){
 if(!loadConfig("soilEstimate1",cfg))return;
 const Config d{};
 if(cfg.polarity>ADC_HIGHER_WHEN_WET)cfg.polarity=d.polarity;
 if(cfg.mode>2)cfg.mode=d.mode;
 if(cfg.alpha>=6)cfg.alpha=d.alpha;
 if(cfg.window>=4)cfg.window=d.window;
 if(cfg.interval>=5)cfg.interval=d.interval;
 if(cfg.jump<50||cfg.jump>4000)cfg.jump=d.jump;
 if(cfg.edge[0]<1||cfg.edge[3]>99||cfg.edge[0]>=cfg.edge[1]||cfg.edge[1]>=cfg.edge[2]||cfg.edge[2]>=cfg.edge[3])
   for(int i=0;i<4;++i)cfg.edge[i]=d.edge[i];
 if(cfg.low<0||cfg.high>100||cfg.low>=cfg.high){cfg.low=d.low;cfg.high=d.high;}
 if(cfg.hys<0||cfg.hys>(cfg.high-cfg.low)/2)cfg.hys=0;
 if(cfg.start<0||cfg.stop>100||cfg.start>=cfg.stop){cfg.start=d.start;cfg.stop=d.stop;}
}
enum class SampleResult { Accepted, Invalid, Rail, Unstable, Jump };
struct Sample { SampleResult result; int raw=-1; float moisture=NAN; };
Sample sample(const SoilADC::Batch& batch,uint32_t now){
 ++sequence;adc=batch.mean();sOK=false;changed=false;voltage=NAN;
 if(!SoilADC::good(batch)){suspect=-1;return {adc<0?SampleResult::Invalid:batch.rails?SampleResult::Rail:SampleResult::Unstable};}
 if(last>=0&&abs(adc-last)>cfg.jump){
   if(suspect<0||abs(adc-suspect)>max(20,cfg.jump/2)){suspect=adc;++spikes;changed=true;return {SampleResult::Jump};}
 }
 voltage=analogReadMilliVolts(SOIL_PIN)*.001f; // Separate voltage conversion, not part of the raw window.
 suspect=-1;last=adc;accepted=now;sOK=true;
 if(cfg.mode==2){int n=windows[cfg.window];if(count==n)sum-=ring[head];else ++count;sum+=(ring[head]=adc);head=(head+1)%n;filtered=float(sum)/count;}
 else filtered=cfg.mode==1&&isfinite(filtered)?filtered+alpha[cfg.alpha]*(adc-filtered):adc;
 index=percent(filtered);
 condition=-1;
 if(isfinite(index)){condition=0;while(condition<4&&index>=cfg.edge[condition])++condition;
   alert=index<=cfg.low?-1:index>=cfg.high?1:alert<0&&index<cfg.low+cfg.hys?-1:alert>0&&index>cfg.high-cfg.hys?1:0;
 }else alert=0;
 if(now-recent.at>=1000UL*intervals[cfg.interval]||now-daily.at>=60000){
  Record r={now,uint32_t(adc),uint32_t(lroundf(filtered)),uint32_t(condition<0?255:lroundf(index))};
  if(now-recent.at>=1000UL*intervals[cfg.interval])recent.put(r);
  if(now-daily.at>=60000)daily.put(r);
 }
 return {SampleResult::Accepted,adc,index};
}
int screen=0,setting=0,range=0,series=0;bool opened=false,confirm=false;
const char* note="";
void save(){
 bool same=cfg.polarity==pending.polarity&&cfg.mode==pending.mode&&cfg.alpha==pending.alpha&&
   cfg.window==pending.window&&cfg.interval==pending.interval&&cfg.jump==pending.jump&&
   cfg.low==pending.low&&cfg.high==pending.high&&cfg.hys==pending.hys&&cfg.start==pending.start&&cfg.stop==pending.stop;
 for(int i=0;i<4;++i)same &= cfg.edge[i]==pending.edge[i];
 if(same)note="OK";
 else if(saveConfig("soilEstimate1",pending)){cfg=pending;resetFilter();note="OK";}
 else note="ERR";
 confirm=false;
}
void button(int i){
 if(!opened){if(i==2){opened=true;screen=setting=0;note="";}return;}
 if(i==3){if(confirm)confirm=false;else opened=false;note="";return;}
 if(confirm){if(i==2)save();return;}
 if(i<2){screen=(screen+(i==0?10:1))%11;setting=0;note="";return;}
 int d=i==4?-1:1;
 if(screen==9){if(i==2)series=(series+1)%3;else range=(range+5+d)%5;return;}
 int n=screen==7?4:screen==8?7:screen==10||screen==6?1:0;
 if(!n)return;
 if(i==2&&screen!=6){setting=(setting+1)%n;return;}
 pending=cfg;
 if(screen==7){if(setting==0)pending.mode=(cfg.mode+3+d)%3;if(setting==1)pending.alpha=(cfg.alpha+6+d)%6;if(setting==2)pending.window=(cfg.window+4+d)%4;if(setting==3)pending.interval=(cfg.interval+5+d)%5;}
 if(screen==8){if(setting<4)pending.edge[setting]=constrain(cfg.edge[setting]+d,setting?cfg.edge[setting-1]+1:1,setting<3?cfg.edge[setting+1]-1:99);if(setting==4)pending.low=constrain(cfg.low+d,0,cfg.high-1);if(setting==5)pending.high=constrain(cfg.high+d,cfg.low+1,100);if(setting==6)pending.hys=constrain(cfg.hys+d,0,(cfg.high-cfg.low)/2);}
 if(screen==10)pending.jump=constrain(cfg.jump+10*d,50,4000);
 if(screen==6)pending.polarity=cfg.polarity==ADC_LOWER_WHEN_WET?ADC_HIGHER_WHEN_WET:ADC_LOWER_WHEN_WET;
 confirm=true;
}
}
