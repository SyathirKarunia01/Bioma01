#include "arcade_extra.h"
namespace {
using namespace ArcadeExtra;
// Deterministic adapter for the same save policy used by Preferences.
struct Blob {
 uint8_t bytes[12]{};
 size_t size=0;
 bool open=true,write=true,readable=true,verify=true;
 int writes=0,closed=0; bool written=false;
 constexpr bool begin(const char*,bool){written=false;return open;}
 constexpr void end(){++closed;}
 constexpr size_t getBytes(const char*,uint8_t* dst,size_t n){
   if(!readable||n!=size||(written&&!verify))return 0;
   for(size_t j=0;j<n;++j)dst[j]=bytes[j];
   return n;
 }
 constexpr size_t putBytes(const char*,const uint8_t* src,size_t n){
   ++writes;if(!write)return 0;
   for(size_t j=0;j<n;++j)bytes[j]=src[j];
   written=true;return size=n;
 }
};
constexpr bool storage(){
 Blob b{};Record cache[2]={{5,1},{0,1}};uint8_t modes[2]={1,1};
 const auto save=[&](int slot,int mode){return Detail::saveRecord(b,[&](const char*,size_t& n){
   n=b.size;return n?ESP_OK:ESP_ERR_NVS_NOT_FOUND;
 },slot,2,mode,cache,modes);};
 b.open=false;if(save(0,2)||b.closed)return false;b.open=true;
 if(save(-1,2)||save(0,4)||b.closed)return false;
 b.size=8;putWord(b.bytes,100);putWord(b.bytes+4,1);
 b.readable=false;if(save(0,2)||b.writes||b.closed!=1)return false;b.readable=true;
 b.write=false;if(save(0,2)||cache[0].best!=5||modes[0]!=1||b.size!=8)return false;b.write=true;
 if(!save(0,2)||cache[0].best!=100||modes[0]!=2||b.size!=12||b.writes!=2)return false;
 if(!save(0,2)||b.writes!=2)return false;
 b.verify=false;if(save(0,3)||modes[0]!=2||cache[0].mode!=2)return false;
 b.verify=true;b.bytes[8]^=1;if(save(0,2)||b.writes!=3)return false;
 return !decode(nullptr,12,0,cache[0]);
}
static_assert(storage(),"Storage failure, migration and repeat policy");
constexpr bool rhythmRun(){
 for(int mode=0;mode<4;++mode){
   State state{};
   for(int n=0;n<count(mode);++n)
     if(!mark(state,mode,n%3,UINT32_MAX-100)||state.note!=n+1)return false;
   if(mark(state,mode,2,0)||state.note!=state.perfect+state.good+state.miss||
      state.maxCombo!=2||state.flash!=149)return false;
 }
 return true;
}
static_assert(rhythmRun(),"Rhythm counters and end-of-chart guard");
constexpr bool physics(){
 State a{};serve(a);
 if(a.live||a.x!=112||a.y!=46||a.vy||flip(a,false))return false;
 moveFlipper(a,false,true,0);moveFlipper(a,false,true,-1);
 moveFlipper(a,false,true,ArcadeMotion::invalid);
 if(a.tip[0]||a.tipSpeed[0])return false;
 moveFlipper(a,false,true,1);moveFlipper(a,true,true,.05f);
 if(a.tip[0]!=a.tip[1]||a.tip[0]<-9.01f||a.tip[0]>-8.99f)return false;
 for(bool right:{false,true}){
   serve(a);const auto f=flipper(a,right);
   a.x=(f.x+f.ex)*.5f;a.y=(f.y+f.ey)*.5f;a.vy=-100;
   const float y=a.y;
   if(flip(a,right)||a.y!=y)return false;
   a.vy=100;
   if(!flip(a,right)||a.vy>=0||a.vy< -260||flip(a,right))return false;
   a.vy=std::numeric_limits<float>::infinity();if(flip(a,right))return false;
 }
 return true;
}
static_assert(physics(),"Flipper bounds, near-zero contact and velocity");
}
