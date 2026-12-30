#pragma once
#include <Arduino.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
namespace Intelligence {
constexpr double magnitude(double x){return x<0?-x:x;}
constexpr double rate(double delta,uint32_t ms){return ms?delta*60000/ms:0;}
constexpr uint32_t interval(unsigned sensor,unsigned mode,bool changing,bool error,unsigned custom){
 return error?2000:sensor>=3||mode>3?2000:sensor==2?50:changing||mode==0?1000:mode==2?4000:mode==1&&sensor==0?2000:mode==3?(custom>=1&&custom<=4?custom*1000:2000):2500;
}
constexpr auto fitCheck(){PlantEngine::Fit f;for(int i=0;i<6;++i)f.add(i,2*i);return f;}
static_assert(fitCheck().slope()==2&&fitCheck().yy==70,"fit slope and centered squares");
static_assert(interval(0,0,false,false,0)==1000&&interval(1,1,false,false,0)==2500&&interval(1,3,false,false,4)==4000&&interval(2,1,false,false,0)==50,"sampling modes");
static_assert(rate(8,120000)==4&&rate(8,0)==0,"response rate");
static_assert(interval(0,2,false,false,0)==4000&&interval(1,2,true,false,0)==1000&&interval(0,0,true,true,0)==2000&&interval(0,9,false,false,0)==2000,"sampling policy");
constexpr bool forward(uint32_t from,uint32_t to){return to-from!=0&&to-from<0x80000000u;}
static_assert(forward(UINT32_MAX,0)&&!forward(0,UINT32_MAX)&&!forward(0,0));
constexpr bool recent(uint32_t stamp,uint32_t now,uint32_t limit){return now-stamp<0x80000000u&&now-stamp<=limit;}
constexpr bool follows(uint32_t previous,uint32_t stamp,uint32_t limit){return forward(previous,stamp)&&recent(previous,stamp,limit);}
static_assert(recent(UINT32_MAX,0,1)&&!recent(1,0,15000));
static_assert(follows(UINT32_MAX,0,1)&&!follows(0,0,1)&&!follows(1,0,15000)&&!follows(0,15001,15000));
enum class Trend { Insufficient, Stable, Spike, Drift, Noisy, Stale };
// Welford population moments; baseline has no time axis.
struct Moments {
 unsigned n=0;double mean=0,m2=0;
 static constexpr bool finite(double x){return x>=-std::numeric_limits<double>::max()&&x<=std::numeric_limits<double>::max();}
 constexpr bool add(double y){
  if(!finite(y)||n==UINT32_MAX)return false;
  const double d=y-mean;if(!finite(d))return false;
  const double next=mean+d/(n+1), square=m2+d*(y-next);
  if(!finite(next)||!finite(square)||square<0)return false;
  ++n;mean=next;m2=square;return true;
 }
 constexpr double variance() const{return n?m2/n:std::numeric_limits<double>::quiet_NaN();}
};
// Fit::add returns void; validate the candidate before publishing its state.
constexpr bool addFit(PlantEngine::Fit& fit,double x,double y){
 if(!Moments::finite(x)||!Moments::finite(y)||fit.n==UINT32_MAX)return false;
 auto next=fit;next.add(x,y);
 if(!Moments::finite(next.mx)||!Moments::finite(next.my)||!Moments::finite(next.xx)||
    !Moments::finite(next.yy)||!Moments::finite(next.xy)||next.xx<0||next.yy<0)return false;
 fit=next;return true;
}
constexpr bool checkedFitFixture(){
 PlantEngine::Fit f;
 if(!addFit(f,0,3)||addFit(f,1,NAN)||addFit(f,1,std::numeric_limits<double>::infinity())||f.n!=1||f.my!=3)return false;
 f.n=UINT32_MAX;return !addFit(f,1,5)&&f.n==UINT32_MAX&&f.my==3;
}
static_assert(checkedFitFixture(),"invalid regression inputs must not mutate the fit");
constexpr Moments momentsCheck(){Moments m;m.add(2);m.add(4);m.add(6);return m;}
static_assert(momentsCheck().mean==4&&momentsCheck().variance()==8./3.);
struct Stats {
 double avg=NAN,var=NAN,base=NAN,baseVar=0,median=NAN,slopePerMinute=0;
 float ring[9]{};uint32_t stamps[9]{},baseAt=0;unsigned n=0,stableWindows=0;
 unsigned baselinePoints=0;double candidateMin=0,candidateMax=0;Moments candidate;
 uint32_t lastStamp=0;bool stampSeen=false;
 bool changing=false,baselineValid=false,baselineCurrent=false;Trend trend=Trend::Insufficient;
 constexpr void resetCandidate(){stableWindows=baselinePoints=0;candidate={};}
 constexpr void stale(){n=0;resetCandidate();baselineCurrent=false;changing=false;trend=Trend::Stale;slopePerMinute=0;avg=median=var=NAN;}
 constexpr void push(double x,double tolerance,uint32_t stamp){
  if(!Moments::finite(tolerance)||tolerance<0)return;
  if(!Moments::finite(x)||x>std::numeric_limits<float>::max()||x<-std::numeric_limits<float>::max())return;
  if(stampSeen&&!forward(lastStamp,stamp))return;
  if(n&&!follows(stamps[n-1],stamp,15000))stale();
  const bool jump=n>=3&&magnitude(x-median)>tolerance&&magnitude(x-ring[n-1])>tolerance;
  if(n==9){for(unsigned i=0;i<8;++i){ring[i]=ring[i+1];stamps[i]=stamps[i+1];}--n;}
  lastStamp=stamp;stampSeen=true;ring[n]=x;stamps[n++]=stamp;
  PlantEngine::Fit f;float sorted[9]{};for(unsigned i=0;i<n;++i){if(!addFit(f,double(stamps[i]-stamps[0])/60000.,ring[i])){stale();return;}sorted[i]=ring[i];}
  for(unsigned i=1;i<n;++i)for(unsigned j=i;j&&sorted[j]<sorted[j-1];--j){float tmp=sorted[j];sorted[j]=sorted[j-1];sorted[j-1]=tmp;}
  median=(double(sorted[(n-1)/2])+sorted[n/2])/2;avg=f.my;var=std::max(0.,f.yy/n);
  slopePerMinute=f.slope();const double span=double(sorted[n-1])-sorted[0];
  trend=jump?Trend::Spike:n<6?Trend::Insufficient:
    magnitude(slopePerMinute)*(double(stamp-stamps[0])/60000.)>tolerance&&f.r2()>=.65?Trend::Drift:
    span>tolerance?Trend::Noisy:Trend::Stable;
  changing=trend==Trend::Spike||trend==Trend::Drift;
  if(!baselineCurrent){
   // Vote only after nine new points; overlapping rolling windows never vote twice.
   if(jump||trend==Trend::Drift||trend==Trend::Noisy){resetCandidate();return;}
   if(++baselinePoints==9){
    baselinePoints=0;
    if(n!=9||trend!=Trend::Stable){resetCandidate();return;}
    const double lo=stableWindows?std::min(candidateMin,double(sorted[0])):sorted[0];
    const double hi=stableWindows?std::max(candidateMax,double(sorted[8])):sorted[8];
    if(hi-lo>tolerance)resetCandidate();
    candidateMin=stableWindows?lo:sorted[0];candidateMax=stableWindows?hi:sorted[8];
    for(float y:ring)if(!candidate.add(y)){resetCandidate();return;}
    if(++stableWindows==3){base=candidate.mean;baseVar=candidate.variance();baseAt=stamp;baselineValid=baselineCurrent=true;resetCandidate();}
   }
  }
 }
} stats[5];
constexpr bool statsFixtures(){
 Stats s;
 const uint32_t start=UINT32_MAX-10000;
 for(unsigned i=0;i<26;++i)s.push(12,1,start+i*5000);
 if(s.baselineValid||s.candidate.n!=18)return false;
 s.push(12,1,start+26*5000);
 if(!s.baselineValid||s.base!=12||s.baseVar!=0||s.median!=12)return false;
 s.push(100,1,start+26*5000);s.push(100,1,start+25*5000);
 s.push(std::numeric_limits<double>::quiet_NaN(),1,start+27*5000);
 s.push(std::numeric_limits<double>::infinity(),1,start+27*5000);
 if(s.avg!=12)return false;
 s.push(15,1,start+27*5000);if(s.trend!=Trend::Spike)return false;
 s.stale();if(!s.baselineValid||s.baselineCurrent||s.n||s.trend!=Trend::Stale)return false;
 s.push(99,1,start+27*5000);s.push(99,1,start+26*5000);
 if(s.n)return false;
 s.push(12,1,start+31*5000);if(s.trend!=Trend::Insufficient)return false;
 Stats noise;
 for(unsigned i=0;i<45;++i)noise.push(i%2?10:14,1,i*5000);
 if(noise.baselineValid||noise.n!=9||(noise.trend!=Trend::Noisy&&noise.trend!=Trend::Spike)||noise.median!=14||noise.var<3.9||noise.var>4.)return false;
 Stats drift;
 for(unsigned i=0;i<27;++i)drift.push(i*.5,1,i*5000);
 return !drift.baselineValid&&drift.trend==Trend::Drift&&drift.slopePerMinute>5.99;
}
static_assert(statsFixtures(),"independent baseline, stale, ordering, spike and drift");
constexpr bool statsInvalidInputFixture(){
 Stats s;
 s.push(-2,2,0);s.push(0,2,5000);
 s.push(7,NAN,10000);s.push(7,-1,10000);
 if(s.n!=2||s.lastStamp!=5000||s.avg!=-1||s.median!=-1||s.var!=1||s.baselinePoints!=2)return false;
 s.push(0,2,10000);return s.n==3&&s.lastStamp==10000&&s.median==0;
}
static_assert(statsInvalidInputFixture(),"invalid tolerance leaves statistics untouched; zero and negative readings are valid");
constexpr double tolerance[]={.6,3,1,4,80};
struct Schedule {uint32_t current=0,previous=0,n=0;double avg=0;} schedules[2];
struct Config {uint8_t version=1,mode=1,seconds[2]={2,3},low=2,high=12;uint16_t check=6654;} cfg,draft;
constexpr uint16_t checksum(Config c){return 4153+c.version*17+c.mode*31+c.seconds[0]*53+c.seconds[1]*79+c.low*113+c.high*157;}
constexpr bool sameConfig(Config a,Config b){return a.version==b.version&&a.mode==b.mode&&
 a.seconds[0]==b.seconds[0]&&a.seconds[1]==b.seconds[1]&&a.low==b.low&&a.high==b.high&&a.check==b.check;}
constexpr bool valid(Config c){return c.version==1&&c.mode<=3&&c.seconds[0]>=1&&c.seconds[0]<=4&&c.seconds[1]>=1&&c.seconds[1]<=4&&c.low>=1&&c.low<c.high&&c.high<=50&&c.check==checksum(c);}
static_assert(valid(Config{}));
constexpr bool configCorruptionFixture(){
 Config c;c.check^=1;if(valid(c))return false;
 c=Config{};c.seconds[1]=5;c.check=checksum(c);return !valid(c);
}
static_assert(configCorruptionFixture(),"reject checksum corruption and out-of-range settings");
static_assert(sizeof(Config)==8&&alignof(Config)==2&&offsetof(Config,check)==6,"deployed Intelligence blob");
bool usingDefaults=true;
void init(){Config c;usingDefaults=!(loadConfig("sensorIntel1",c)&&valid(c));cfg=usingDefaults?Config{}:c;}
// A fresh acquisition does not make a cached trend or risk fresh again.
constexpr bool changingAt(const Stats& s,uint32_t now){
 return s.changing&&s.stampSeen&&recent(s.lastStamp,now,15000);
}
constexpr bool riskSpeedsSampling(int risk,unsigned complete,uint32_t stamp,uint32_t now,
                                  bool airFresh,bool soilFresh){
 return risk>=2&&complete==4&&airFresh&&soilFresh&&recent(stamp,now,7500);
}
constexpr bool samplingFreshnessFixture(){
 Stats s; s.changing=true;s.stampSeen=true;s.lastStamp=UINT32_MAX;
 return changingAt(s,14999)&&!changingAt(s,15000)&&!changingAt(s,UINT32_MAX-1)&&
  riskSpeedsSampling(2,4,UINT32_MAX,7499,true,true)&&
  !riskSpeedsSampling(2,4,UINT32_MAX,7500,true,true)&&
  !riskSpeedsSampling(2,4,UINT32_MAX,0,false,true)&&
  !riskSpeedsSampling(2,4,UINT32_MAX,0,true,false)&&
  !riskSpeedsSampling(2,3,UINT32_MAX,0,true,true);
}
static_assert(samplingFreshnessFixture(),"adaptive sampling requires fresh trend and risk sources");
uint32_t schedule(unsigned i,bool error){
 if(i>=2)return 0;
 auto& s=schedules[i];
 const uint32_t now=millis();
 const bool changing=riskSpeedsSampling(Wellbeing::risk,Wellbeing::complete,Wellbeing::sampled,now,
   SensorHealth::sensors[0].fresh(),SensorHealth::sensors[2].fresh())||
   (SensorHealth::sensors[i].fresh()&&
    (changingAt(stats[i==0?0:2],now)||(i==0&&changingAt(stats[1],now))));
 uint32_t goal=interval(i,cfg.mode,changing,error,cfg.seconds[i]);s.previous=s.current;
 s.current=!error&&s.current&&goal>s.current?std::min(goal,s.current+250):goal;
 if(s.n<UINT32_MAX){++s.n;s.avg+=(double(s.current)-s.avg)/s.n;}return s.current;
}
struct Context {uint8_t plant=255,stage=0;uint32_t session=0;};
Context current(){const auto& d=PlantEngine::db; if(d.active>=PlantEngine::profiles||d.plant[d.active].stage>=4)return {};return {d.active,d.plant[d.active].stage,d.session};}
bool same(Context a,Context b){return a.plant==b.plant&&a.stage==b.stage&&a.session==b.session;}
constexpr bool improvesPeak(bool exists,bool returned,uint32_t previous,uint32_t observed,float oldValue,float filtered){
 return !exists||(!returned&&forward(previous,observed)&&filtered>oldValue+.5f);
}
static_assert(improvesPeak(false,false,0,0,0,0));
static_assert(improvesPeak(true,false,UINT32_MAX,0,50,51));
static_assert(!improvesPeak(true,false,10,9,50,90)&&!improvesPeak(true,false,10,10,50,90));
static_assert(!improvesPeak(true,false,10,11,50,50.25f)&&!improvesPeak(true,true,10,11,50,90));
constexpr uint32_t waterLimit=21600000, soilLimit=12000, waterSettling=15000;
// Continuity starts immediately; settling only excludes points from the fit.
constexpr bool soilContinuous(uint32_t previous,uint32_t stamp,uint32_t now,bool newPoint){
 return newPoint?follows(previous,stamp,soilLimit)&&recent(stamp,now,soilLimit):recent(previous,now,soilLimit);
}
static_assert(soilContinuous(UINT32_MAX,11999,12000,true)&&
              !soilContinuous(UINT32_MAX,12000,12000,true)&&
              !soilContinuous(UINT32_MAX,UINT32_MAX,12000,false)&&
              !soilContinuous(10,9,11,true)&&!soilContinuous(10,10,11,true));
struct SoilPoint {float moisture; int raw; uint32_t at;};
struct Water {SoilPoint block[3]{};unsigned pending=0;Context id;char name[17]{};uint32_t at=0,peakAt=0,peakSourceAt=0,firstObserved=0,lastObserved=0,lastInput=0,dryingAt=0,dryingFirst=0,returned=0,stable=0;float before=NAN,peak=NAN,last=NAN,threshold=NAN;int raw=0,peakRaw=0;bool inputSeen=false;unsigned n=0,stableVotes=0,fallVotes=0;float stableMin=0,stableMax=0;bool peakConfirmed=false,gap=false,done=false,interrupted=false,hasReturn=false,hasStable=false;PlantEngine::Fit drying;};
Water waters[12];unsigned waterHead=0,waterCount=0;
SoilPoint pre[3]{};
float meanSoil(){return (pre[0].moisture+pre[1].moisture+pre[2].moisture)/3;}
int meanRaw(){return int((int64_t(pre[0].raw)+pre[1].raw+pre[2].raw)/3); }unsigned preN=0;
// Acquisition cursor survives window resets: never replay a published batch.
uint32_t soilLast=0;bool soilSeen=false;
constexpr void clearSoilWindow(SoilPoint (&points)[3],unsigned& count){count=0;for(auto& point:points)point={};}
void clearSoilWindow(){clearSoilWindow(pre,preN);}
Context soilContext;int dryRef=0,wetRef=0;
Water* water(unsigned age){return age<waterCount&&age<12?&waters[(waterHead+11-age)%12]:nullptr;}

// peakAt: end of the filter window. peakSourceAt: paired ADC/moisture measurement.
constexpr bool pairedPeakTime(uint32_t source,uint32_t end){
 // A three-sample block has two independently bounded acquisition gaps.
 return recent(source,end,2*soilLimit);
}
static_assert(pairedPeakTime(UINT32_MAX-9999,14000)&&!pairedPeakTime(UINT32_MAX-9999,14001));
constexpr bool validPeak(const Water& w){return w.peakConfirmed&&Moments::finite(w.before)&&Moments::finite(w.peak)&&
 follows(w.at,w.peakSourceAt,waterLimit)&&follows(w.at,w.peakAt,waterLimit)&&pairedPeakTime(w.peakSourceAt,w.peakAt);}
constexpr bool responseReady(const Water& w){return !w.gap&&!w.interrupted&&w.n>=3&&
 follows(w.firstObserved,w.lastObserved,waterLimit)&&w.lastObserved-w.firstObserved>=30000&&validPeak(w);}
constexpr bool validResponse(const Water& w){return w.done&&responseReady(w);}
double residualVariance(const Water& w){const auto& f=w.drying;return f.n>=6&&f.xx>0?
 std::max(0.,(f.yy-f.xy*f.slope())/f.n):NAN;}
bool validDrying(const Water& w){const auto& f=w.drying;return !w.gap&&!w.interrupted&&validPeak(w)&&
 f.n>=6&&f.xx>0&&f.yy>0&&f.slope()<0&&isfinite(f.slope())&&f.r2()>=.65&&
 follows(w.peakAt,w.dryingAt,waterLimit)&&follows(w.dryingFirst,w.dryingAt,waterLimit)&&w.dryingAt-w.dryingFirst>=60000&&residualVariance(w)<=9;}
// Check continuity before finalizing at the observation deadline.
constexpr void finishWaterIfDue(Water& w,uint32_t now,bool continuous){
 if(w.done)return;
 if(!continuous){w.gap=w.done=true;return;}
 if(recent(w.at,now,UINT32_MAX)&&now-w.at>=waterLimit)w.done=true;
}
// Watering owns its post-event block; the rolling pre-water window is only a reference.
constexpr void observeWater(Water& w,SoilPoint point){
 const uint32_t stamp=point.at;
 if(w.done||!follows(w.at,stamp,waterLimit)||!(point.moisture>=0&&point.moisture<=100))return;
 if(w.inputSeen){
  if(!forward(w.lastInput,stamp))return;
  if(!follows(w.lastInput,stamp,soilLimit)){w.gap=w.done=true;return;}
 }else if(!follows(w.at,stamp,soilLimit)){w.gap=w.done=true;return;}
 w.inputSeen=true;w.lastInput=stamp;
 if(stamp-w.at<=waterSettling)return;
 w.block[w.pending++]=point;
 if(w.pending<3)return;
 w.pending=0;
   // Capture acquisition order before sorting whole samples by moisture.
   const uint32_t first=w.block[0].at;
   const uint32_t last=w.block[2].at;
   SoilPoint points[]={w.block[0],w.block[1],w.block[2]};
   for(unsigned i=1;i<3;++i)for(unsigned j=i;j&&points[j].moisture<points[j-1].moisture;--j){const auto tmp=points[j];points[j]=points[j-1];points[j-1]=tmp;};
   const auto& peak=points[1];const float m=peak.moisture;
   // Each median block consumes three never-before-voted observations.
   if(!w.n)w.firstObserved=first;
   w.lastObserved=last;++w.n;
   if((!Moments::finite(w.peak)||forward(w.peakSourceAt,peak.at))&&improvesPeak(Moments::finite(w.peak),w.hasReturn,w.peakAt,stamp,w.peak,m)){
    w.peakConfirmed=false;w.peak=m;w.peakAt=stamp;w.peakSourceAt=peak.at;w.peakRaw=peak.raw;w.hasStable=false;w.stableVotes=0;w.drying={};w.dryingFirst=w.dryingAt=0;w.fallVotes=0;w.last=m;
   }else if(forward(w.peakAt,stamp)){
    const float value=m;
    if(!w.stableVotes||std::max(w.stableMax,value)-std::min(w.stableMin,value)>1.f){
     w.stable=stamp;w.stableMin=w.stableMax=value;w.stableVotes=1;w.hasStable=false;
    }else{
     w.stableMin=std::min(w.stableMin,value);w.stableMax=std::max(w.stableMax,value);
     if(w.stableVotes<3)++w.stableVotes;
     w.hasStable=w.stableVotes>=3&&stamp-w.stable>=30000;
    }
   }
   // Require two filtered observations below the confirmed peak before fitting.
   // A rebound breaks the drying segment rather than extending it through wetting.
   if(Moments::finite(w.peak)&&forward(w.peakAt,first)){
    if(m>w.last+.25f||m>w.peak-.5f){w.fallVotes=0;w.drying={};w.dryingFirst=w.dryingAt=0;}
    else{
     if(w.fallVotes<2)++w.fallVotes;
     if(w.drying.n&&!follows(w.dryingAt,stamp,3*soilLimit)){w.drying={};w.dryingFirst=w.dryingAt=0;w.fallVotes=1;}
     // At most one fit point per three distinct millisecond timestamps
     // within waterLimit; addFit also guards the counter itself.
     if(w.fallVotes>=2&&m<=w.peak-.5f){
      w.peakConfirmed=true;
      const bool firstFitPoint=!w.drying.n;
      if(addFit(w.drying,double(stamp-w.peakAt)/3600000.,m)){
       if(firstFitPoint)w.dryingFirst=stamp;
       w.dryingAt=stamp;
      }else{w.drying={};w.dryingFirst=w.dryingAt=0;w.fallVotes=0;}
     }
    }
    if(w.peakConfirmed&&w.peak>w.threshold&&points[2].moisture<=w.threshold&&!w.hasReturn){w.returned=stamp-w.at;w.hasReturn=true;}
    w.last=m;
   }
}
constexpr bool waterSettlingFixture(){
 Water w;w.at=UINT32_MAX-10000;
 observeWater(w,{30,300,w.at+soilLimit});
 if(w.done||!w.inputSeen||w.pending||w.lastInput!=w.at+soilLimit)return false;
 observeWater(w,{31,310,w.at+waterSettling});
 if(w.pending||w.lastInput!=w.at+waterSettling)return false;
 observeWater(w,{32,320,w.at+waterSettling+1});
 return !w.done&&w.pending==1&&w.block[0].raw==320;
}
static_assert(waterSettlingFixture(),"settling updates continuity without seeding the median");
constexpr bool waterFixtures(){
 Water w;w.at=UINT32_MAX-10000;w.before=30;w.threshold=42;
 for(unsigned i=1;i<=3;++i)observeWater(w,{90,900,w.at+i*5000});
 if(w.n||w.pending)return false;
 for(unsigned i=4;i<=30;++i){
  const float m=50.f-float((i-4)/3);
  const uint32_t t=w.at+i*5000;
  observeWater(w,{m,1000+int(i),t});
  observeWater(w,{99,0,t});observeWater(w,{99,0,t-1});
  if(i<=9&&w.peakConfirmed)return false;
 }
 if(w.n!=9||!validPeak(w)||w.peakRaw!=1005||!w.hasReturn||w.drying.n<6||w.drying.slope()>=0)return false;
 Water ended=w;ended.done=true;if(!validResponse(ended))return false;
 for(unsigned i=0;i<3;++i)observeWater(w,{49,90,w.lastInput+5000});
 if(w.drying.n)return false;
 observeWater(w,{40,90,w.lastInput+soilLimit+1});
 return w.gap&&w.done&&!validResponse(w);
}
static_assert(waterFixtures(),"watering blocks, paired peak, drying, rebound, gap and rollover");
constexpr bool waterExpiryFixture(){
 Water w;w.at=UINT32_MAX-10000;w.before=30;w.threshold=42;
 for(unsigned i=1;i<=21;++i)observeWater(w,{50.f-float(i/3),int(i),w.at+i*5000});
 if(!responseReady(w))return false;
 const uint32_t expiry=w.at+waterLimit;
 Water clean=w;finishWaterIfDue(clean,expiry-1,true);
 if(clean.done)return false;
 finishWaterIfDue(clean,expiry,true);
 finishWaterIfDue(w,expiry,false);
 return validResponse(clean)&&w.done&&w.gap&&!validResponse(w);
}
static_assert(waterExpiryFixture(),"a gap at expiry must invalidate an otherwise ready response");
constexpr bool waterAcquisitionOrderFixtures(){
 Water w;w.at=UINT32_MAX-30000;w.before=30;w.threshold=40;
 for(unsigned i=1;i<=3;++i)observeWater(w,{30,300,w.at+i*5000});
 // Earliest sample is the median; the lowest moisture arrived last.
 for(unsigned b=0;b<3;++b){
  const uint32_t first=w.at+20000+b*11250;
  const float m=50.f-b;
  observeWater(w,{m,500+int(b),first});
  observeWater(w,{m+.25f,600+int(b),first+3750});
  observeWater(w,{m-.25f,400+int(b),first+7500});
 }
 w.done=true;
 return w.n==3&&w.pending==0&&w.firstObserved==w.at+20000&&
        w.lastObserved==w.at+50000&&w.peakAt==w.at+27500&&
        w.peakSourceAt==w.at+20000&&w.peakRaw==500&&w.peak==50&&
        w.drying.n==1&&w.dryingFirst==w.lastObserved&&validResponse(w);
}
static_assert(waterAcquisitionOrderFixtures(),"acquisition timestamps survive moisture sorting and rollover");
constexpr bool spacedWaterPeakFixture(){
 Water w;w.at=UINT32_MAX-25000;w.before=30;w.threshold=40;
 for(unsigned i=1;i<=11;++i){
  const float values[]={50,51,49,48,48,48,46,46,46};
  observeWater(w,{i<=2?30.f:values[i-3],int(i),w.at+5000+(i-1)*10000});
 }
 return w.peakRaw==3&&w.peakAt-w.peakSourceAt==20000&&validPeak(w)&&responseReady(w);
}
static_assert(spacedWaterPeakFixture(),"early median remains paired across two valid gaps");
constexpr bool waterRepeatedPeakFixtures(){
 Water w;w.at=UINT32_MAX-5000;w.before=30;w.threshold=49;
 constexpr float values[]={0,50,52,51,50,54,51,48};
 for(unsigned i=1;i<=24;++i){
  const unsigned b=i<=3?0:(i-4)/3+1;
  observeWater(w,{values[b],int(i),w.at+i*5000});
  if(i==15&&(!w.peakConfirmed||w.peak!=52))return false;
  if(i==18&&(w.peakConfirmed||w.peak!=54||w.drying.n))return false;
 }
 Water late;late.at=w.at;observeWater(late,{50,1,late.at+soilLimit+1});
 return w.n==7&&w.peakRaw==17&&w.hasReturn&&w.returned==120000&&
        responseReady(w)&&!validResponse(w)&&late.done&&late.gap;
}
static_assert(waterRepeatedPeakFixtures(),"replacement peak, return on confirmation and first input gap");
constexpr bool preWaterFresh(const SoilPoint (&points)[3],uint32_t now){
 return follows(points[0].at,points[1].at,soilLimit)&&
        follows(points[1].at,points[2].at,soilLimit)&&recent(points[2].at,now,soilLimit);
}
constexpr SoilPoint preWaterFixture[]={{30,300,UINT32_MAX-9999},{31,310,0},{32,320,10000}};
static_assert(preWaterFresh(preWaterFixture,22000)&&!preWaterFresh(preWaterFixture,22001));
constexpr bool preWaterResetFixture(){
 SoilPoint points[3]={{30,300,1000},{31,310,6000},{32,320,11000}};
 unsigned count=3;
 if(!preWaterFresh(points,12000))return false;
 clearSoilWindow(points,count);
 return count==0&&!preWaterFresh(points,12000);
}
static_assert(preWaterResetFixture(),"consumed reference cannot be reused by a second watering event");
void logWater(uint32_t now){
 auto id=current();if(id.plant==255)return;
 if(auto* old=water(0)){if(!old->done){old->interrupted=same(id,old->id);old->gap=!old->interrupted;old->done=true;}}
 auto& w=waters[waterHead];w={};w.id=id;snprintf(w.name,sizeof w.name,"%s",PlantEngine::profile().name);w.at=now;
 if(preN==3&&dryRef==Advanced::cfg.dry&&wetRef==Advanced::cfg.wet&&preWaterFresh(pre,now)&&same(soilContext,w.id)&&Advanced::calibrated()&&sOK&&SensorHealth::sensors[2].fresh()){
  w.before=meanSoil();w.raw=meanRaw();w.threshold=PlantEngine::profile().target[w.id.stage][2].lo;
 }else w.done=true;
 // A subsequent event must collect its own pre-watering samples. Keep soilLast.
 clearSoilWindow();
 waterHead=(waterHead+1)%12;if(waterCount<12)++waterCount;
}
constexpr bool riskFields(unsigned p,int side,unsigned status,unsigned level){return p<4&&(side==-1||side==1)&&status<=4&&level<=4;}
static_assert(riskFields(3,-1,2,4)&&!riskFields(4,1,0,1)&&!riskFields(0,0,0,1)&&!riskFields(0,1,5,1)&&!riskFields(0,1,0,5));
struct Risk {Context id;uint32_t start=0,end=0;float first=0,extreme=0,last=0;int8_t side=0;uint8_t param=0,severity=0,status=0;};
Risk active[4], risks[24];unsigned riskHead=0,riskCount=0;
const Risk* risk(unsigned age){return age<riskCount&&age<24?&risks[(riskHead+23-age)%24]:nullptr;}
void closeRisk(Risk& r,unsigned status,uint32_t at){if(!r.side)return;r.end=at;r.status=status;risks[riskHead]=r;riskHead=(riskHead+1)%24;if(riskCount<24)++riskCount;r={};}
constexpr unsigned severity(int risk){return risk<=0?0:risk>4?4:risk;}
static_assert(severity(-1)==0&&severity(0)==0&&severity(8)==4,"risk categories");
bool riskFresh(unsigned p){
 if(p>=4)return false;
 const auto& source=SensorHealth::sensors[p==2?2:0];
 if(!source.seen||source.failures||!source.fresh())return false;
 if(p==2)return sOK&&Advanced::calibrated()&&isfinite(Advanced::reading(3));
 const auto t=Advanced::reading(0),h=Advanced::reading(1);
 return p==0?isfinite(t):p==1?isfinite(h):isfinite(t)&&isfinite(h)&&isfinite(PlantIntel::vapor(t,h).vpd);
}
uint32_t sampled=0,riskSample=0,riskContextAt=0;bool riskSeen=false;
Context statsContext;uint32_t statsStamp[5]{};bool statsSeen[5]{};
constexpr void discardPublishedStats(Stats& state,uint32_t& cursor,bool& seen,
                                     uint32_t stamp,bool published){
 state={};
 if(published&&(!seen||forward(cursor,stamp))){cursor=stamp;seen=true;}
}
constexpr bool statsContextBoundaryFixture(){
 Stats state;state.push(12,1,UINT32_MAX);
 uint32_t cursor=UINT32_MAX;bool seen=true;
 discardPublishedStats(state,cursor,seen,0,true);
 if(state.n||state.stampSeen||!seen||cursor!=0||forward(cursor,0)||forward(cursor,UINT32_MAX))return false;
 discardPublishedStats(state,cursor,seen,UINT32_MAX,true);
 return cursor==0&&forward(cursor,1);
}
static_assert(statsContextBoundaryFixture(),"discard published samples on context change without rewinding acquisition");
void tick(uint32_t now){
 auto context=current();
 for(auto& a:active)if(a.side){if(!same(a.id,context)||riskContextAt!=Wellbeing::contextAt)closeRisk(a,4,now);else if(!riskFresh(a.param))closeRisk(a,3,now);else if(!recent(a.end,now,7500))closeRisk(a,2,a.end);}
 for(unsigned i=0;i<5;++i)if(!SensorHealth::sensors[i<2?0:i==2?1:2].fresh()&&stats[i].trend!=Trend::Stale)stats[i].stale();
 auto id=context;
 // Risk observations run on their own clock; duplicates must not skip sensor work.
 if(Wellbeing::complete&&recent(Wellbeing::sampled,now,7500)&&
    (!riskSeen||forward(riskSample,Wellbeing::sampled))){
 const uint32_t riskDt=riskSeen?Wellbeing::sampled-riskSample:0;riskSample=Wellbeing::sampled;riskContextAt=Wellbeing::contextAt;riskSeen=true;
 for(int j=0;j<4;++j){auto& r=active[j];int side=Wellbeing::state[j].side;const float value=Wellbeing::observed[j];
  bool good=riskFresh(j)&&isfinite(value)&&isfinite(Wellbeing::parts[j])&&Wellbeing::parts[j]>=0&&Wellbeing::parts[j]<=100;
  if(r.side&&(!same(r.id,id)||!good||riskDt>7500||side!=r.side))closeRisk(r,!good?3:riskDt<=7500?(side==0?1:2):2,riskDt<=7500?riskSample:r.end);
  if(id.plant==255||!good||(side!=-1&&side!=1))continue;
  if(!r.side)r={id,riskSample,riskSample,value,value,value,int8_t(side),uint8_t(j),0,0};
  r.end=riskSample;r.last=value;r.extreme=side>0?max(r.extreme,value):min(r.extreme,value);r.severity=std::max(unsigned(r.severity),severity(1+int(std::clamp((100.-Wellbeing::parts[j])/25.,0.,3.))));
 }
 }

 const bool calibrationChanged=dryRef!=Advanced::cfg.dry||wetRef!=Advanced::cfg.wet;
 if(calibrationChanged){dryRef=Advanced::cfg.dry;wetRef=Advanced::cfg.wet;stats[3]={};stats[4]={};clearSoilWindow();if(auto* w=water(0))if(!w->done)w->gap=w->done=true;}
 const uint32_t stamp=SensorHealth::sensors[2].last;
 const float pairedMoisture=Advanced::calibratedIndex(Weather::soilADC);
 bool soil=sOK&&id.plant!=255&&Advanced::calibrated()&&Advanced::validReading(3,pairedMoisture)&&SensorHealth::sensors[2].fresh();
 const bool ordered=!soilSeen||forward(soilLast,stamp);
 const bool soilGap=soilSeen&&!soilContinuous(soilLast,stamp,now,soil&&ordered);
 const bool contextChanged=!same(id,soilContext);
 if(contextChanged){clearSoilWindow();soilContext=id;}
 // Discard the batch visible at the boundary, even if not previously consumed.
 if((contextChanged||calibrationChanged)&&SensorHealth::sensors[2].seen){
  if(ordered){soilLast=stamp;soilSeen=true;}
  for(unsigned i=3;i<5;++i)if(!statsSeen[i]||forward(statsStamp[i],stamp)){statsStamp[i]=stamp;statsSeen[i]=true;}
 }
 if(!soil||soilGap)clearSoilWindow();
 const bool newSoil=soil&&!contextChanged&&!calibrationChanged&&ordered&&recent(stamp,now,soilLimit);
 if(newSoil){soilContext=id;soilLast=stamp;soilSeen=true;pre[0]=pre[1];pre[1]=pre[2];pre[2]={pairedMoisture,Weather::soilADC,stamp};if(preN<3)++preN;}
 if(auto* record=water(0)){auto& w=*record;if(!w.done){
  // Before the first post-event sample, the gap clock starts at watering,
  // not at a pre-event publication. A late processing tick can still
  // accept an on-time acquisition if the new point itself is fresh.
  const uint32_t previous=w.inputSeen?w.lastInput:w.at;
  const bool postEvent=newSoil&&forward(previous,stamp);
  finishWaterIfDue(w,now,same(id,w.id)&&soil&&
    soilContinuous(previous,stamp,now,postEvent));
  if(!w.done&&newSoil)observeWater(w,pre[2]);
 }}

 const bool statsContextChanged=!same(id,statsContext);
 if(statsContextChanged){
  for(unsigned i=0;i<5;++i){
   const auto& sensor=SensorHealth::sensors[i<2?0:i==2?1:2];
   discardPublishedStats(stats[i],statsStamp[i],statsSeen[i],sensor.last,sensor.seen);
  }
  statsContext=id;
 }
 if(now-sampled>=5000){
  sampled=now;
  // The statistics page does not use VPD; read only the five inputs it needs.
  const double v[]={Advanced::reading(0),Advanced::reading(1),Advanced::reading(2),
                    Advanced::calibrated()?Advanced::reading(3):NAN,sOK?double(Weather::soilADC):NAN};
  for(unsigned i=0;i<5;++i){
   const auto& sensor=SensorHealth::sensors[i<2?0:i==2?1:2];
   if(!isfinite(v[i])||!sensor.fresh())stats[i].stale();
   else if((!statsSeen[i]||forward(statsStamp[i],sensor.last))&&recent(sensor.last,now,15000)){
    statsSeen[i]=true;statsStamp[i]=sensor.last;stats[i].push(v[i],tolerance[i],sensor.last);
   }
  }
 }

}
int detail=0,field=-1;const char* notice="";
void input(int screen,int b){
 if(screen<10||screen>15||b<0||b>5)return; // Router: Up/Down/OK/Back/Left/Right.
 if(field>=0){if(b==3){field=-1;notice="";return;}if(b<2)field=(field+(b?1:4))%5;
  if(b>=4){int d=b==4?-1:1;if(field==0)draft.mode=(draft.mode+4+d)%4;else if(field<=2)draft.seconds[field-1]=constrain(int(draft.seconds[field-1])+d,1,4);else if(field==3)draft.low=constrain(int(draft.low)+d,1,int(draft.high)-1);else draft.high=constrain(int(draft.high)+d,int(draft.low)+1,50);}
   if(b==2){draft.check=checksum(draft);if(!valid(draft)){notice="INVALID SETTINGS";return;}
   if(sameConfig(draft,cfg)){field=-1;notice="UNCHANGED";return;}
   if(saveConfig("sensorIntel1",draft)){cfg=draft;usingDefaults=false;field=-1;notice="SAVED";}else notice="STORAGE ERROR";
  }return;
 }
 if(b==3){notice="";PlantEngine::screen=-1;PlantEngine::row=0;detail=0;return;}
 notice="";
 if(b<2){
  // Include the last risk record even when all active slots and history are full.
  const int pages=screen==10?48:screen==11?3*PlantEngine::journalCap:screen==12?56:screen==13?10:screen==14?2:3;
  detail=(detail%pages+pages+(b?1:-1))%pages;
 }
 if(b==2&&screen==10&&detail==0)logWater(millis());
 if(b==2&&(screen==14||(screen==10&&detail%4==3))){draft=cfg;field=0;notice="";}
 if(b==2&&screen==11&&current().plant!=255){PlantEngine::screen=0;PlantEngine::row=0;PlantEngine::phase=PlantEngine::profile().stage;}
 if(b==5&&screen==10&&current().plant!=255){using namespace PlantEngine;if(db.used>=journalCap){notice="JOURNAL FULL";return;}slot=db.used;entry={db.session,millis()/1000,db.active,7,0,{},{}};PlantEngine::screen=2;part=0;edit=3;}
}
const char* sensorStatus(unsigned i){if(i>=3)return "INSUFFICIENT";auto& s=SensorHealth::sensors[i];if(i==2&&!Advanced::calibrated())return "NOT CALIBRATED";return s.failures?"ERROR":!s.seen?"INSUFFICIENT":!s.fresh()?"STALE":!isfinite(Advanced::reading(i==2?3:i==1?2:0))||(i==0&&!isfinite(Advanced::reading(1)))?"INVALID":s.successes<3?"INSUFFICIENT":"PASS";}
void draw(int screen){
 if(screen<10||screen>15)return;
 using PlantEngine::line;using PlantEngine::val;using PlantEngine::profile;using PlantEngine::db;
 const char* names[]={"WATERING RESPONSE","PLANT PROGRESS","PLANT RISK HISTORY","SENSOR DRIFT","ADAPTIVE SAMPLING","CROSS-VALIDATION"};
 drawStatusBar(names[screen-10],"");const char* footer="1/2 DETAIL L/R Back";
 if(field>=0){const char* fields[]={"Mode 0/1/2/3","AHT custom sec","BMP custom sec","Low response pp","High response pp"};unsigned vals[]={draft.mode,draft.seconds[0],draft.seconds[1],draft.low,draft.high};line(14,fields[field]);val(26,"Value",vals[field]);line(43,*notice?notice:usingDefaults?"USING DEFAULTS":"");footer="1/2 FLD L/R +/- 3 SAVE";}
 else if(screen==10){
  
  Water* selected=nullptr;unsigned found=0,n=0,nd=0;double delta=0,minutes=0,drying=0;
  for(unsigned i=0;i<waterCount;++i){auto& w=*water(i);if(!same(w.id,current()))continue;if(found++==unsigned(detail/4))selected=&w;if(validResponse(w)){++n;delta+=w.peak-w.before;minutes+=(w.peakSourceAt-w.at)/60000.;if(validDrying(w)&&w.drying.slope()<0){++nd;drying+=-w.drying.slope();}}}
  if(!selected)line(16,"INSUFFICIENT DATA");else{auto& w=*selected;double inc=w.peak-w.before;
   if(detail%4==0){line(13,w.name);line(24,w.gap?"DATA GAP":w.interrupted?"NEW WATERING":!w.done?(responseReady(w)?"RESPONSE IN PROGRESS":"OBSERVING"):!validResponse(w)?"INSUFFICIENT DATA":residualVariance(w)>9?"RESPONSE UNSTABLE":inc<cfg.low*.5?"NO RESPONSE":inc<cfg.low?"LOW RESPONSE":inc<cfg.high?"MODERATE RESPONSE":"HIGH RESPONSE");val(35,"Before",w.before,"% rel");val(45,"Peak",validPeak(w)?w.peak:NAN,"% rel");}
   else if(detail%4==1){val(13,"Increase",validPeak(w)?inc:NAN,"pp");val(24,"Peak time",validPeak(w)?(w.peakSourceAt-w.at)/60000.:NAN,"min");val(35,"Rate",validPeak(w)?rate(inc,w.peakSourceAt-w.at):NAN,"pp/m");val(45,"Drying",validDrying(w)&&w.drying.slope()<0?-w.drying.slope():NAN,"pp/h");}
   else if(detail%4==2){val(13,"Return",w.hasReturn?w.returned/60000.:NAN,"min");val(24,"Stable",w.hasStable?(w.stable-w.at)/60000.:NAN,"min");val(35,"Avg gain",n?delta/n:NAN,"pp");val(45,"Avg peak",n?minutes/n:NAN,"min");}
   else{val(13,"Before ADC",isfinite(w.before)?w.raw:NAN);val(24,"Peak ADC",validPeak(w)?w.peakRaw:NAN);val(35,"Avg dry",nd?drying/nd:NAN,"pp/h");line(45,"3 RESPONSE SETTINGS");}
  }footer=*notice?notice:"1/2 PG 3 LOG 4< 6 NOTE";
 }else if(screen==11){
  if(current().plant==255){line(16,"INSUFFICIENT DATA");drawMenuFooter(footer);return;}
  unsigned p=db.active;const auto& plant=db.plant[p];unsigned obs=0,st=0,w=0,ris=0;const PlantEngine::Entry* recent=nullptr;const PlantEngine::Entry* event=nullptr;
  for(int i=min(int(db.used),PlantEngine::journalCap);i-->0;){auto& e=db.log[i];if(e.plant!=p)continue;if(e.category==12){if(st++==unsigned(detail/3))event=&e;}else{++obs;if(!recent)recent=&e;}}
  for(unsigned i=0;i<waterCount;++i)w+=water(i)->id.plant==p;
  for(unsigned i=0;i<riskCount;++i)ris+=risk(i)->id.plant==p;
  line(13,plant.name);
  if(detail%3==0){line(24,PlantEngine::stages[plant.stage]);val(35,"Observations",obs);val(45,"Water records",w);}
  else if(detail%3==1){val(24,"Risk records",ris);val(35,"Comfort",Intelligence::recent(Wellbeing::sampled,millis(),7500)?Wellbeing::total:NAN,"/100");line(45,recent?recent->text:"NO OBSERVATION");}
  else{val(24,"Stage records",st);line(35,event?event->text:"NO STAGE EVENT");val(45,"At uptime",event?event->seconds:NAN,"s");}footer="1/2 PG 3 STAGES L/R Back";
 }else if(screen==12){
  unsigned n=0,recovered=0;uint64_t sum=0;uint32_t longest=0;const Risk* r=nullptr;
  for(const auto& a:active)if(a.side&&a.id.plant==db.active){if(n++==unsigned(detail/2))r=&a;sum+=a.end-a.start;longest=max(longest,a.end-a.start);}
  for(unsigned i=0;i<riskCount;++i){const auto& a=*risk(i);if(a.id.plant!=db.active)continue;if(n++==unsigned(detail/2))r=&a;sum+=a.end-a.start;longest=max(longest,a.end-a.start);recovered+=a.status==1;}
  if(detail%2==0){val(13,"Events",n);val(24,"Recovered",recovered);val(35,"Sum",double(sum)/60000,"min");val(45,"Longest",longest/60000.,"min");}
  else if(!r)line(17,"NO EVENT");else if(!riskFields(r->param,r->side,r->status,r->severity))line(17,"INVALID EVENT");else{const char* types[][2]={{"LOW TEMPERATURE","HIGH TEMPERATURE"},{"LOW HUMIDITY","HIGH HUMIDITY"},{"SOIL TOO DRY","SOIL TOO WET"},{"LOW VPD","HIGH VPD"}};line(13,types[r->param][r->side>0]);line(24,r->status==0?"ACTIVE":r->status==1?"RECOVERED":r->status==3?"SENSOR UNAVAILABLE":r->status==4?"CONTEXT CHANGED":"GAP / UNRESOLVED");val(35,"Extreme",r->extreme,PlantEngine::units[r->param]);val(45,"Duration",(r->end-r->start)/60000.,"min");}
 }else if(screen==13){unsigned i=detail%5;auto& s=stats[i];const char* tags[]={"AHT Temperature","AHT Humidity","BMP Pressure","Soil relative","Soil raw ADC"};line(13,tags[i]);val(24,"Hist base",s.baselineValid?s.base:NAN);val(35,detail<5?"Avg":"Median",s.n?(detail<5?s.avg:s.median):NAN);if(detail>=5&&s.n)val(45,"SD",sqrt(max(0.,s.var)));else line(45,s.trend==Trend::Stale?"STALE":s.trend==Trend::Spike?"SPIKE":s.trend==Trend::Drift?"DRIFT":s.trend==Trend::Noisy?"HIGH VARIATION":(!s.baselineCurrent||s.n<6)?"INSUFFICIENT DATA":s.var>tolerance[i]*tolerance[i]?"HIGH VARIATION":fabs(s.avg-s.base)>2*tolerance[i]?"POSSIBLE SHIFT":"NORMAL");
 }else if(screen==14){unsigned i=detail%2;auto& s=schedules[i];const char* modes[]={"FAST","NORMAL","POWER SAVING","CUSTOM"};line(13,cfg.mode<4?modes[cfg.mode]:"INVALID MODE");val(24,i?"BMP ms":"AHT ms",s.current?double(s.current):NAN);val(35,"Previous",s.previous?double(s.previous):NAN,"ms");val(45,"Avg plan",s.n?s.avg:NAN,"ms");footer=*notice?notice:usingDefaults?"DEFAULTS / 3 EDIT":"1/2 PG 3 EDIT L/R Back";
 }else{
  const float air=Advanced::reading(0),rh=Advanced::reading(1);
  const auto& aht=SensorHealth::sensors[0];
  const bool fresh=aht.seen&&!aht.failures&&aht.fresh()&&isfinite(air)&&isfinite(rh);auto a=Advanced::airMetrics();auto v=PlantIntel::vapor(fresh?air:NAN,fresh?rh:NAN);
  auto result=[](bool ready,bool ok){return !ready?"INSUFFICIENT DATA":ok?"PASS":"CHECK";};
  if(detail%3==0){line(13,"AHT temp / RH");line(24,sensorStatus(0));line(35,"BMP pressure");line(45,sensorStatus(1));}
  else if(detail%3==1){line(13,"VPD formula check");line(24,result(fresh,isfinite(v.vpd)&&fabs(v.vpd-Advanced::vpd())<.02&&v.vpd>=0));line(35,"Dew & abs humidity");line(45,result(fresh&&rh>0,isfinite(a.dew)&&a.dew<=air+1e-10&&isfinite(a.absolute)&&a.absolute>0));}
  else{line(13,"Soil relative index");line(24,Advanced::calibrated()?sensorStatus(2):"NOT CALIBRATED");line(38,"Math, not calibration");}
 }
 drawMenuFooter(footer);
}
}
