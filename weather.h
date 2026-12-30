#pragma once
#include <cfloat>
#include "weather_config.h"
#include "advanced_tools_port.h"
namespace Weather {
Config cfg;
constexpr float alphas[]={.1,.2,.3,.5,1};
constexpr int windows[]={5,10,20,50}, intervals[]={1,5,10,30,60};
float raw[3]={NAN,NAN,NAN}, corrected[3]={NAN,NAN,NAN}, height=NAN;
bool jump[3]{};
int soilADC=0;float soilIndex=NAN;
struct Filter {
  float v[50]{},sum=0,out=NAN;unsigned pos=0,count=0;
  float add(float x){
    if(cfg.mode==0)return out=x;
    if(cfg.mode==1)return out=isfinite(out)?out+alphas[cfg.alpha]*(x-out):x;
    unsigned n=windows[cfg.window];if(count==n)sum-=v[pos];else ++count;
    sum+=(v[pos]=x);pos=(pos+1)%n;return out=sum/count;
  }
} filters[4];
bool valid(int i,float x){return i>=0&&i<3&&isfinite(x)&&(i==0?x>=-40&&x<=85:i==1?x>=0&&x<=100:x>=300&&x<=1100);}
float correctedValue(const Cal &c,float x){if(!isfinite(x)||!isfinite(c.offset))return NAN;
 if(!c.two)return x+c.offset;
 const double dx=double(c.x2)-c.x1;
 if(!isfinite(dx)||fabs(dx)<.009)return NAN;
 const double y=c.y1+(double(x)-c.x1)*(double(c.y2)-c.y1)/dx+c.offset;
 return isfinite(y)&&fabs(y)<=FLT_MAX?float(y):NAN;}
void track(int i,float x){jump[i]=isfinite(raw[i])&&fabsf(x-raw[i])>cfg.jump;raw[i]=x;corrected[i]=valid(i,x)?correctedValue(cfg.cal[i],x):NAN;}
void accept(int i,float &out){out=filters[i].add(corrected[i]);}
void apply(){for(auto &f:filters)f=Filter{};}
void invalidateCalibrationReadings(int p){
 if(p<0||p>=3)return;
 const int first=p<2?0:2,last=p<2?1:2;
 for(int i=first;i<=last;++i){filters[i]=Filter{};raw[i]=corrected[i]=NAN;jump[i]=false;}
 if(p<2){aOK=false;air=rh=NAN;}else{bOK=false;bt=pressure=height=NAN;}
}
bool validConfig(const Config& c){
 if(!isfinite(c.ref)||c.ref<800||c.ref>1200||!isfinite(c.jump)||c.jump<1||c.jump>100||
    c.mode>=3||c.alpha>=5||c.window>=4||c.interval>=5||c.temp>1||c.press>=3||c.feet>1)return false;
 for(int i=0;i<3;++i){const auto& x=c.cal[i];
  if(!isfinite(x.offset)||x.offset< -50000||x.offset>120000||
     !isfinite(x.x1)||!isfinite(x.x2)||!isfinite(x.y1)||!isfinite(x.y2)||
     (x.two&&(!valid(i,x.x1)||!valid(i,x.x2)||!valid(i,x.y1)||!valid(i,x.y2)||fabs(double(x.x2)-x.x1)<.009)))return false;
 }
 return true;
}
void weatherStationInit(){
  if(!Advanced::loadWeatherRecord(cfg)&&ownsConfigStorage()&&nvs&&
     !Advanced::calibrationResetBlocksLegacy()){
    const char* keys[]={"tempOff","rhOff","presOff"};for(int j=0;j<3;++j)cfg.cal[j].offset=prefs.getFloat(keys[j],0);
    const uint32_t legacyQnh=prefs.getUInt("qnh",0);
    if(legacyQnh>=950&&legacyQnh<=1080){cfg.ref=legacyQnh;cfg.refSet=true;}
  }
  const Config defaults{};
  for(int i=0;i<3;++i){
    auto& c=cfg.cal[i];
    if(!isfinite(c.offset)||c.offset< -50000||c.offset>120000||
       (c.two&&(!valid(i,c.x1)||!valid(i,c.x2)||!valid(i,c.y1)||!valid(i,c.y2)||fabsf(c.x2-c.x1)<.009f)))c=Cal{};
  }
  if(!isfinite(cfg.ref)||cfg.ref<800||cfg.ref>1200){cfg.ref=defaults.ref;cfg.refSet=false;}
  if(!isfinite(cfg.jump)||cfg.jump<1||cfg.jump>100)cfg.jump=defaults.jump;
  if(cfg.mode>=3)cfg.mode=defaults.mode;
  if(cfg.alpha>=5)cfg.alpha=defaults.alpha;
  if(cfg.window>=4)cfg.window=defaults.window;
  if(cfg.interval>=5)cfg.interval=defaults.interval;
  if(cfg.temp>1)cfg.temp=defaults.temp;
  if(cfg.press>=3)cfg.press=defaults.press;
  if(cfg.feet>1)cfg.feet=defaults.feet;
  apply();
}
struct Sample {uint32_t time;float v[8];};
struct History {
  Sample data[1441];unsigned head=0,count=0;uint32_t at=0;
  void add(const Sample &s){data[head]=s;head=(head+1)%1441;if(count<1441)++count;}
  const Sample &get(unsigned i)const{return data[(head+1440-i)%1441];}
} recent, daily;
void weatherHistoryUpdate(uint32_t now){
  if(now-recent.at<uint32_t(intervals[cfg.interval])*1000)return;
  recent.at=now;
  const bool a=aOK&&SensorHealth::sensors[0].fresh();
  const bool b=bOK&&SensorHealth::sensors[1].fresh();
  const bool soil=sOK&&SensorHealth::sensors[2].fresh();
  const auto metrics=liveAirMetrics();
  Sample s={now,{a?air:NAN,a?rh:NAN,b?pressure:NAN,b?bt:NAN,b?height:NAN,a?float(metrics.dew):NAN,a?float(metrics.absolute):NAN,soil?soilIndex:NAN}};
  bool any=false;for(float v:s.v)any|=isfinite(v);if(!any)return;
  recent.add(s);if(now-daily.at>=60000){daily.at=now;daily.add(s);}
}
int view=0,section=0,option=0,detail=0,channel=0,period=0,field=0,precision=0;
float form[4]{}, preview=NAN;
bool entered[4]{},confirm=false;
const char* notice="";
void save(const Config &next){
 Config persisted{};
 if(FactoryReset::phase!=FactoryReset::Phase::Idle||!validConfig(next)){notice="Gagal menyimpan";return;}
 if((Advanced::loadWeatherRecord(persisted)&&sameConfig(persisted,next))||
    Advanced::saveWeatherRecord(next)==Advanced::SaveStatus::Verified){
   cfg=next;apply();notice="Tersimpan";
 }else notice="Gagal menyimpan";
}
void resetForm(){field=precision=0;confirm=false;notice="";for(int j=0;j<4;++j){form[j]=0;entered[j]=false;}
  if(view==10&&option<3)form[0]=cfg.cal[option].offset;
  if(view==11){form[1]=bOK?pressure:0;entered[1]=bOK;}
}
void edit(float step){float amount=precision==0?.01f:precision==1?.1f:precision==2?1:precision==3?10:100;form[field]=constrain(form[field]+step*amount,-50000.f,120000.f);entered[field]=true;}
void button(int i){
  if(view==9&&(Soil::opened||i==2)){Soil::button(i);return;}
  int step=i==0||i==4?-1:1;
  if(i==3){if(confirm){confirm=false;notice="Dibatalkan";}else if(section){section=0;notice="";}else if(detail){detail=0;}else menu=true;return;}
  if(!section&&view==14&&i==2){detail=(detail+1)%5;return;}
  if(!section){if(i<2){view=(view+16+step)%16;detail=0;}else if(i>=4)detail=view==14?(detail+5+step)%5:max(0,detail+step);else if(view>=10&&view!=14){section=1;option=0;resetForm();}return;}
  if(view==13){if(i<2)channel=(channel+8+step)%8;else if(i>=4)period=(period+5+step)%5;return;}
  Config next=cfg;
  if(confirm){if(i!=2)return;confirm=false;
    if(view==11){next.ref=preview;next.refSet=true;}
    else if(option==6){next=Config{};next.mode=cfg.mode;next.alpha=cfg.alpha;next.window=cfg.window;next.temp=cfg.temp;next.press=cfg.press;next.feet=cfg.feet;next.interval=cfg.interval;next.jump=cfg.jump;}
    else {auto &c=next.cal[option-3];c={0,form[0],form[1],form[2],form[3],true};}
    save(next);return;
  }
  if(section==2){
    if(i>=4){edit(step);return;}
    if(i==0){precision=(precision+1)%5;return;}
    int fields=view==11?2:option<3?1:4;
    if(i==1){field=(field+1)%fields;return;}
    if(fields==1){
      if(isfinite(raw[option])&&!valid(option,raw[option]+form[0])){notice="Hasil di luar rentang";return;}
      next.cal[option]=Cal{};next.cal[option].offset=form[0];save(next);section=1;return;}
    for(int j=0;j<fields;++j)if(!entered[j]){notice="Isi semua nilai dahulu";return;}
    if(view==11){float base=1-form[0]/44330.f;preview=base>0&&form[1]>0?form[1]/powf(base,5.255f):NAN;
      if(!valid(2,form[1])||!isfinite(preview)||preview<800||preview>1200){notice="Periksa tinggi dan tekanan";return;}
    }else{
      for(int j=0;j<4;++j)if(!valid(option-3,form[j])){notice="Nilai di luar rentang";return;}
      if(fabsf(form[2]-form[0])<.009f){notice="X1 dan X2 harus berbeda";return;}
      Cal c={0,form[0],form[1],form[2],form[3],true};preview=correctedValue(c,isfinite(raw[option-3])?raw[option-3]:form[0]);
      if(!valid(option-3,preview)){notice="Hasil di luar rentang";return;}
    }
    confirm=true;return;
  }
  if(view==11){section=2;return;}
  int n=view==10?7:view==12?3:6;
  if(i<2){option=(option+n+step)%n;resetForm();return;}
  if(view==10){if(i!=2)return;
    if(option<6){section=2;return;}
    if(option==6){confirm=true;return;}

  }
  if(i<4)step=1;
  if(view==12){if(option==0)next.mode=(cfg.mode+3+step)%3;if(option==1)next.alpha=(cfg.alpha+5+step)%5;if(option==2)next.window=(cfg.window+4+step)%4;}
  else {if(option==0)next.temp^=1;if(option==1)next.press=(cfg.press+3+step)%3;if(option==2)next.feet^=1;if(option==3)next.interval=(cfg.interval+5+step)%5;if(option==4){next.ref=constrain(cfg.ref+step,800.f,1200.f);next.refSet=true;}if(option==5)next.jump=constrain(cfg.jump+step,1.f,100.f);}
  save(next);
}
}
