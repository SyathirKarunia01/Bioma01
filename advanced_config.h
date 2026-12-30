#pragma once
#include <cmath>
#include <limits>
#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <initializer_list>
#include "diagnostic_math.h"
namespace Advanced {
using std::isnan; using std::isfinite;
struct Range {float low,high;};
struct LegacyConfig {
 Range target[4]={{NAN,NAN},{NAN,NAN},{NAN,NAN},{NAN,NAN}};
 Range limit[3]={{NAN,NAN},{NAN,NAN},{NAN,NAN}};
 float hysteresis=2; int timeout=15, interval=10, dry=0,wet=0;
};
struct Config : LegacyConfig { Range pressureLimit{NAN,NAN}; };
inline Config cfg;
inline bool configCorrected=false,profileError=false;
inline constexpr int targetRangeCount=sizeof Config::target/sizeof(Range);
inline constexpr int pressureLimitIndex=sizeof Config::limit/sizeof(Range);
inline constexpr int pressureLowField=2*pressureLimitIndex;
inline constexpr int pressureHighField=pressureLowField+1;
inline constexpr int alertFieldCount=pressureHighField+1;
inline constexpr bool optionalTargetEndpoint(int i){return i>=0&&i<targetRangeCount;}
inline constexpr bool optionalPressureEndpoint=true; // Either pressure threshold may be disabled.
inline constexpr bool optionalLimitEndpoint(int i){
 return (i>=0&&i<pressureLimitIndex)||(i==pressureLimitIndex&&optionalPressureEndpoint);
}
constexpr Range* alertRange(Config& c,int i){
 if(i<0||i>pressureLimitIndex)return nullptr;
 return i==pressureLimitIndex?&c.pressureLimit:&c.limit[i];
}
constexpr float* alertEndpoint(Config& c,int field){
 if(field<0||field>=alertFieldCount)return nullptr;
 auto* r=alertRange(c,field/2);
 return field%2?&r->high:&r->low;
}
inline constexpr float vpdTargetMax=60.f;
static_assert(vpdTargetMax>0 && vpdTargetMax<=std::numeric_limits<float>::max());
inline constexpr Range targetBounds[]={{-40,85},{0,100},{0,vpdTargetMax},{0,100}};
inline constexpr Range limitBounds[]={{-40,85},{0,100},{0,100}};
inline constexpr Range pressureBounds{300,1100}; // BMP280 hPa
inline constexpr Range secondsBounds{5,120}, hysteresisBounds{.5f,10};
static_assert(sizeof targetBounds/sizeof(Range)==sizeof Config::target/sizeof(Range));
static_assert(sizeof limitBounds/sizeof(Range)==pressureLimitIndex);
constexpr bool finiteValue(float v){
 return v>=-std::numeric_limits<float>::max()&&v<=std::numeric_limits<float>::max();
}
constexpr bool validBounds(Range r){return finiteValue(r.low)&&finiteValue(r.high)&&r.low<=r.high;}
constexpr bool within(float v,Range r){return validBounds(r)&&v>=r.low&&v<=r.high;}
// C++17 does not require std::isnan or std::isfinite to be constexpr.
constexpr bool unsetEndpoint(float v){return v!=v;}
constexpr bool validRange(Range r,float lo,float hi,bool strict=false,bool optional=true){
 const Range bounds{lo,hi};
 if(!validBounds(bounds))return false;
 const auto ok=[&](float v){return (optional&&unsetEndpoint(v))||within(v,bounds);};
 return ok(r.low)&&ok(r.high)&&(unsetEndpoint(r.low)||unsetEndpoint(r.high)||
        (strict?r.low<r.high:r.low<=r.high));
}
constexpr Range alertEditBounds(int field){
 if(field<0||field>=alertFieldCount)return {NAN,NAN};
 const int i=field/2;
 return i==pressureLimitIndex?pressureBounds:limitBounds[i];
}
constexpr bool pressureMappingFixture(){
 Config c{};
 for(int i=0;i<=pressureLimitIndex;++i){
  Range* expected=i==pressureLimitIndex?&c.pressureLimit:&c.limit[i];
  const Range bounds=i==pressureLimitIndex?pressureBounds:limitBounds[i];
  if(alertRange(c,i)!=expected||alertEndpoint(c,2*i)!=&expected->low||
     alertEndpoint(c,2*i+1)!=&expected->high)return false;
  for(int side=0;side<2;++side){
   const Range actual=alertEditBounds(2*i+side);
   if(actual.low!=bounds.low||actual.high!=bounds.high)return false;
  }
 }
 if(alertRange(c,-1)||alertRange(c,pressureLimitIndex+1))return false;
 return alertEndpoint(c,pressureLowField)==&c.pressureLimit.low&&
        alertEndpoint(c,pressureHighField)==&c.pressureLimit.high&&
        alertEndpoint(c,pressureLowField-1)==&c.limit[pressureLimitIndex-1].high&&
        !alertEndpoint(c,-1)&&!alertEndpoint(c,alertFieldCount)&&
        !validBounds(alertEditBounds(-1))&&!validBounds(alertEditBounds(alertFieldCount))&&
        within(300,alertEditBounds(pressureLowField))&&within(1100,alertEditBounds(pressureHighField))&&
        !within(299,alertEditBounds(pressureLowField))&&!within(1101,alertEditBounds(pressureHighField));
}
static_assert(pressureLowField==6&&pressureHighField==7&&pressureMappingFixture());
constexpr bool fitsInt(float v){
 // Compare in double: float(INT_MAX) rounds up on ESP32-S3.
 return double(v)>=double(std::numeric_limits<int>::min())&&
        double(v)<=double(std::numeric_limits<int>::max());
}
static_assert(!within(0,{1,-1})&&!within(0,{-INFINITY,INFINITY})&&
              !within(NAN,secondsBounds)&&!within(INFINITY,secondsBounds));
static_assert(fitsInt(120)&&fitsInt(-2147483648.f)&&!fitsInt(2147483648.f)&&
              !fitsInt(NAN)&&!fitsInt(INFINITY)&&!fitsInt(-INFINITY));
static_assert(within(5,secondsBounds)&&within(120,secondsBounds)&&!within(121,secondsBounds));
// Calibration is validated separately: legacy settings and SoilProfile are separate blobs.
constexpr bool validConfig(const Config& c){
 for(unsigned i=0;i<sizeof c.target/sizeof(Range);++i)
  if(!validRange(c.target[i],targetBounds[i].low,targetBounds[i].high,i==2,optionalTargetEndpoint(i)))return false;
 for(unsigned i=0;i<sizeof c.limit/sizeof(Range);++i)
  if(!validRange(c.limit[i],limitBounds[i].low,limitBounds[i].high,true,optionalLimitEndpoint(i)))return false;
 return validRange(c.pressureLimit,pressureBounds.low,pressureBounds.high,true,optionalPressureEndpoint)&&
  within(c.hysteresis,hysteresisBounds)&&within(c.timeout,secondsBounds)&&within(c.interval,secondsBounds);
}
constexpr int soilModule=4;
struct SoilProfile {uint8_t bytes[8];};
constexpr uint16_t crc(const SoilProfile& p){uint16_t c=0xffff;for(int i=0;i<6;++i){c^=uint16_t(p.bytes[i])<<8;for(int b=0;b<8;++b)c=uint16_t((c<<1)^((c&0x8000)?0x1021:0));}return c;}
constexpr SoilProfile encode(int d,int w){if((d||w)&&!DiagnosticMath::profile(d,w))return {};SoilProfile p{{1,soilModule,uint8_t(d),uint8_t(d>>8),uint8_t(w),uint8_t(w>>8),0,0}};auto c=crc(p);p.bytes[6]=c;p.bytes[7]=c>>8;return p;}
constexpr bool decode(const SoilProfile& p,int& d,int& w){
 int a=p.bytes[2]|p.bytes[3]<<8,b=p.bytes[4]|p.bytes[5]<<8;
 if(p.bytes[0]!=1||p.bytes[1]!=soilModule||crc(p)!=(p.bytes[6]|p.bytes[7]<<8)||((a||b)&&!DiagnosticMath::profile(a,b)))return false;
 d=a;w=b;return true;
}
constexpr bool soilFixtures(){
 int d=0,w=0;auto p=encode(1000,1500);
 if(crc(p)!=0x9a20||!decode(p,d,w)||d!=1000||w!=1500)return false;
 for(unsigned i=0;i<sizeof p.bytes;++i){
  for(unsigned bit=0;bit<8;++bit){
   auto damaged=p;damaged.bytes[i]^=uint8_t(1u<<bit);
   if(decode(damaged,d,w)||d!=1000||w!=1500)return false;
  }
 }
 for(int i=0;i<2;++i){
  p=encode(1,151);++p.bytes[i]; // Reject foreign version/module even with a valid CRC.
  const auto sum=crc(p);p.bytes[6]=sum;p.bytes[7]=sum>>8;
  if(decode(p,d,w)||d!=1000||w!=1500)return false;
 }
 // Exercise decode's range validation independently of encode's rejection.
 for(int offset : {2,4}){
  const int other=offset==2?1500:1000;
  for(int invalid : {0,other-149,other,4095,65535}){
   p=encode(1000,1500);
   p.bytes[offset]=uint8_t(invalid);p.bytes[offset+1]=uint8_t(invalid>>8);
   const auto sum=crc(p);p.bytes[6]=sum;p.bytes[7]=sum>>8;
   if(decode(p,d,w)||d!=1000||w!=1500)return false;
  }
 }
 return !decode(encode(-1,1500),d,w)&&!decode(encode(1000,1149),d,w)&&
        !decode(encode(4095,1000),d,w)&&!decode(encode(0,1500),d,w)&&
        decode(encode(1,151),d,w)&&decode(encode(0,0),d,w)&&!d&&!w;
}
static_assert(soilFixtures(),"Soil CRC, encoding and reset marker");
// One NVS blob is the commit unit. Do not mirror into the two legacy keys:
// interruption between mirror writes would reintroduce a split configuration.
struct ConfigRecord { uint32_t version; Config settings; SoilProfile soil; };
inline constexpr char configKey[]="advConfig3";
constexpr bool checkedRecord(const ConfigRecord& r,Config& out){
 int d=0,w=0;
 if(r.version!=1||!validConfig(r.settings)||r.settings.dry||r.settings.wet||!decode(r.soil,d,w))return false;
 out=r.settings;out.dry=d;out.wet=w;return true;
}
constexpr bool sameConfig(const Config& a,const Config& b){
 const auto same=[](float x,float y){return x==y||(unsetEndpoint(x)&&unsetEndpoint(y));};
 const auto range=[&](Range x,Range y){return same(x.low,y.low)&&same(x.high,y.high);};
 for(int i=0;i<targetRangeCount;++i)if(!range(a.target[i],b.target[i]))return false;
 for(int i=0;i<pressureLimitIndex;++i)if(!range(a.limit[i],b.limit[i]))return false;
 return range(a.pressureLimit,b.pressureLimit)&&a.hysteresis==b.hysteresis&&
  a.timeout==b.timeout&&a.interval==b.interval&&a.dry==b.dry&&a.wet==b.wet;
}

// Deployed ESP32 NVS ABI: advConfig1, advConfig2 and advConfig3.
static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559 && sizeof(int)==4);
static_assert(std::is_trivially_copyable_v<Range> && sizeof(Range)==8 && alignof(Range)==4 &&
              offsetof(Range,low)==0 && offsetof(Range,high)==4);
static_assert(std::is_trivially_copyable_v<LegacyConfig> && sizeof(LegacyConfig)==76 && alignof(LegacyConfig)==4 &&
              offsetof(LegacyConfig,target)==0 && offsetof(LegacyConfig,limit)==32 &&
              offsetof(LegacyConfig,hysteresis)==56 && offsetof(LegacyConfig,timeout)==60 &&
              offsetof(LegacyConfig,interval)==64 && offsetof(LegacyConfig,dry)==68 && offsetof(LegacyConfig,wet)==72);
static_assert(std::is_trivially_copyable_v<Config> && sizeof(Config)==84 && alignof(Config)==4);
static_assert(std::is_trivially_copyable_v<SoilProfile> && sizeof(SoilProfile)==8 && alignof(SoilProfile)==1);
static_assert(std::is_trivially_copyable_v<ConfigRecord> && sizeof(ConfigRecord)==96 && alignof(ConfigRecord)==4);

// GCC's target ABI supports offsetof on these non-standard-layout types.
// Pin the deployed offsets, including fields embedded in the reset journal.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(Config,target)==0&&offsetof(Config,limit)==32&&
              offsetof(Config,hysteresis)==56&&offsetof(Config,timeout)==60&&
              offsetof(Config,interval)==64&&offsetof(Config,dry)==68&&
              offsetof(Config,wet)==72&&offsetof(Config,pressureLimit)==76);
static_assert(offsetof(ConfigRecord,version)==0&&offsetof(ConfigRecord,settings)==4&&
              offsetof(ConfigRecord,soil)==88);
#pragma GCC diagnostic pop

// Decode only into a local candidate; never publish rejected legacy bytes.
template<class Load>
constexpr bool recoverLegacyConfig(Load load,Config& out){
 Config candidate{};
 if(!load("advConfig2",candidate)||!validConfig(candidate)){
  LegacyConfig old{};
  if(!load("advConfig1",old))return false;
  candidate=Config{};
  static_cast<LegacyConfig&>(candidate)=old;
  if(!validConfig(candidate))return false;
 }
 // Keep a valid embedded pair from the selected settings blob as a fallback.
 // The caller gives an independent soilCal1 record precedence.
 if(!DiagnosticMath::profile(candidate.dry,candidate.wet))candidate.dry=candidate.wet=0;
 out=candidate;
 return true;
}
constexpr bool legacyRecoveryFixtures(){
 for(int scenario=0;scenario<7;++scenario){
  Config out{};out.timeout=90;
  const bool ok=recoverLegacyConfig([scenario](const char*,auto& c){
   using T=std::remove_reference_t<decltype(c)>;
   if constexpr(std::is_same_v<T,Config>){
    c.timeout=(scenario==1||scenario==5)?25:0;c.pressureLimit={300,1100};c.dry=scenario==5?4095:1000;c.wet=1500;
    return scenario!=0&&scenario!=4&&scenario!=6;
   }else{
    c.timeout=scenario==3?0:35;c.dry=2000;c.wet=scenario==6?1999:2500;
    return scenario>=2;
   }
  },out);
  if(!ok){Config before{};before.timeout=90;if(!sameConfig(before,out))return false;}
  const bool v2=scenario==1||scenario==5;
  const bool v1=scenario==2||scenario==4||scenario==6;
  if(ok!=(v2||v1)||out.timeout!=(v2?25:v1?35:90)||
     out.dry!=(scenario==1?1000:(scenario==2||scenario==4)?2000:0)||
     out.wet!=(scenario==1?1500:(scenario==2||scenario==4)?2500:0)||
     unsetEndpoint(out.pressureLimit.low)==v2)return false;
 }
 return true;
}
static_assert(legacyRecoveryFixtures(),"Legacy Advanced fallback and output isolation");

constexpr bool configFixtures(){
 Config c{};
 if(!validConfig(c)||!sameConfig(c,Config{})||validRange({NAN,1},0,2,false,false))return false;
 for(int i=0;i<targetRangeCount+pressureLimitIndex+1;++i){
  const bool target=i<targetRangeCount;
  const int j=i-targetRangeCount;
  Range& r=target?c.target[i]:*alertRange(c,j);
  const Range b=target?targetBounds[i]:alertEditBounds(2*j);
  r=b;if(!validConfig(c)||sameConfig(c,Config{}))return false;
  r={b.low,NAN};if(!validConfig(c))return false;
  r={NAN,b.high};if(!validConfig(c))return false;
  r={b.low,b.low};if(validConfig(c)!=(target&&i!=2))return false;
  r={b.high,b.low};if(validConfig(c))return false;
  r={NAN,INFINITY};if(validConfig(c))return false;
  r={-INFINITY,NAN};if(validConfig(c))return false;
  r={b.low-1,NAN};if(validConfig(c))return false;
  r={NAN,b.high+1};if(validConfig(c))return false;
  r={NAN,NAN};
 }
 c.hysteresis=.5f;c.timeout=5;c.interval=120;
 if(!validConfig(c))return false;
 c.interval=121;if(validConfig(c))return false;
 c=Config{};
 ConfigRecord record{1,c,encode(4094,1)};
 Config out{};
 if(!checkedRecord(record,out)||out.dry!=4094||out.wet!=1)return false;
 const Config before=out;
 record.version=2;if(checkedRecord(record,out)||!sameConfig(before,out))return false;
 record.version=1;record.settings.dry=1;
 if(checkedRecord(record,out)||!sameConfig(before,out))return false;
 record.settings=c;record.soil.bytes[7]^=1;
 return !checkedRecord(record,out)&&sameConfig(before,out);
}
static_assert(configFixtures(),"Advanced bounds and NVS record validation");

}
