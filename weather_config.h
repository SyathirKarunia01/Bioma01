#pragma once
#include <cstdint>
#include <cstddef>
#include <array>
#include <type_traits>
namespace Weather {
struct Cal {float offset=0,x1=0,y1=0,x2=0,y2=0;bool two=false;};
struct Config {
  Cal cal[3];float ref=1013.25f, jump=10;int dry=3400,wet=1700;bool soil=false,refSet=false;
  uint8_t mode=1,alpha=2,window=0,temp=0,press=0,feet=0,interval=0;
};
// The deployed blob contains native bools. Inspect bytes before memcpy.
static_assert(std::is_standard_layout_v<Cal> && std::is_standard_layout_v<Config> &&
              std::is_trivially_copyable_v<Config> && sizeof(bool)==1 &&
              sizeof(float)==4 && sizeof(int)==4 && alignof(Config)==4 && alignof(Cal)==4);
static_assert(sizeof(Cal)==24 && offsetof(Cal,offset)==0 && offsetof(Cal,x1)==4 &&
              offsetof(Cal,y1)==8 && offsetof(Cal,x2)==12 && offsetof(Cal,y2)==16 &&
              offsetof(Cal,two)==20);
static_assert(sizeof(Config)==100 && offsetof(Config,cal)==0 && offsetof(Config,ref)==72 &&
              offsetof(Config,jump)==76 && offsetof(Config,dry)==80 && offsetof(Config,wet)==84 &&
              offsetof(Config,soil)==88 && offsetof(Config,refSet)==89 && offsetof(Config,mode)==90 &&
              offsetof(Config,alpha)==91 && offsetof(Config,window)==92 && offsetof(Config,temp)==93 &&
              offsetof(Config,press)==94 && offsetof(Config,feet)==95 && offsetof(Config,interval)==96);
using ConfigImage=std::array<uint8_t,sizeof(Config)>;
constexpr bool validBoolBytes(const ConfigImage& image){
 for(auto offset:{20u,44u,68u,88u,89u})if(image[offset]>1)return false;
 return true;
}
constexpr bool boolByteFixtures(){
 ConfigImage image{};
 if(!validBoolBytes(image))return false;
 for(auto offset:{20u,44u,68u,88u,89u}){
  image[offset]=2;
  if(validBoolBytes(image))return false;
  image[offset]=1;
 }
 image[97]=image[98]=image[99]=255; // Legacy padding is not a field.
 return validBoolBytes(image);
}
static_assert(boolByteFixtures(),"Reject all invalid Weather bool fields before decoding");
inline bool sameConfig(const Config& a,const Config& b){
 if(a.ref!=b.ref||a.jump!=b.jump||a.dry!=b.dry||a.wet!=b.wet||a.soil!=b.soil||a.refSet!=b.refSet||
    a.mode!=b.mode||a.alpha!=b.alpha||a.window!=b.window||a.temp!=b.temp||a.press!=b.press||a.feet!=b.feet||a.interval!=b.interval)return false;
 for(int i=0;i<3;++i){const auto& x=a.cal[i];const auto& y=b.cal[i];
  if(x.offset!=y.offset||x.x1!=y.x1||x.y1!=y.y1||x.x2!=y.x2||x.y2!=y.y2||x.two!=y.two)return false;
 }
 return true;
}
extern Config cfg;
extern float raw[3], soilIndex;
bool valid(int,float);
float correctedValue(const Cal&,float);
bool validConfig(const Config&);
void invalidateCalibrationReadings(int);
}
