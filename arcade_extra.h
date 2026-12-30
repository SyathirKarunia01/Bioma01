#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <nvs.h>
#include "arcade_motion.h"
namespace ArcadeExtra {
constexpr int pinball=6,rhythm=7;
constexpr const char* categories[]={"SIMULATION","ARCADE"};
struct Record {uint32_t best,mode;};
inline Record records[2]={{0,1},{0,1}};
inline uint8_t modes[2]={1,1};
constexpr const char* keys[]={"pinball2","rhythm2"};
constexpr uint32_t word(const uint8_t* b){
 return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
}
constexpr void putWord(uint8_t* b,uint32_t n){
 for(unsigned j=0;j<4;++j)b[j]=uint8_t(n>>(8*j));
}
// CRC-32 for accidental corruption; bind the record to its game slot.
constexpr uint32_t checksum(const uint8_t* b,int slot){
 uint32_t crc=~uint32_t(slot);
 for(int j=0;j<8;++j){
   crc^=b[j];
   for(int k=0;k<8;++k)crc=(crc>>1)^((crc&1)?0xEDB88320u:0u);
 }
 return ~crc;
}
constexpr bool decode(const uint8_t* b,size_t n,int slot,Record& r){
 if(!b||(n!=8&&n!=12)||slot<0||slot>=2)return false;
 const Record candidate{word(b),word(b+4)};
 if(candidate.mode>=4||(n==12&&word(b+8)!=checksum(b,slot)))return false;
 r=candidate;
 return true;
}
constexpr bool recordChecks(){
 uint8_t b[12]{};
 Record r{7,1};
 putWord(b,UINT32_MAX);putWord(b+4,3);
 if(decode(b,0,0,r)||r.best!=7||!decode(b,8,0,r)||r.best!=UINT32_MAX||r.mode!=3)return false;
 putWord(b+8,checksum(b,0));
 if(!decode(b,12,0,r)||decode(b,12,1,r))return false;
 b[0]^=1;
 if(decode(b,12,0,r)||r.best!=UINT32_MAX)return false;
 b[4]=4;
 return !decode(b,8,0,r);
}
static_assert(recordChecks(),"Arcade record compatibility and corruption checks");
inline bool read(Preferences& p,int i,Record& r){
 if(i<0||i>=2)return false;
 uint8_t b[12];
 const size_t n=p.getBytesLength(keys[i]);
 return (n==8||n==12)&&p.getBytes(keys[i],b,n)==n&&decode(b,n,i,r);
}
constexpr char recordNamespace[]="bioma-arcade";
inline void load(){
 Preferences p;if(!p.begin(recordNamespace,true))return;
 for(int i=0;i<2;++i){Record r{};if(read(p,i,r)){records[i]=r;modes[i]=uint8_t(r.mode);}}
 p.end();
}
namespace Detail {
// Preferences length/key queries collapse errors. Only explicit NOT_FOUND
// permits creating a record; a wrong type or read error must not overwrite it.
inline esp_err_t blobSize(const char* key,size_t& size){
 nvs_handle_t handle;
 const auto opened=nvs_open(recordNamespace,NVS_READONLY,&handle);
 if(opened!=ESP_OK)return opened==ESP_ERR_NVS_NOT_FOUND?ESP_FAIL:opened;
 const auto result=nvs_get_blob(handle,key,nullptr,&size);
 nvs_close(handle);
 return result;
}
template<class Store,class Probe>
constexpr bool saveRecord(Store& p,Probe probe,int i,uint32_t score,int mode,Record* cache,uint8_t* selectedModes){
 if(i<0||i>=2||mode<0||mode>=4||!p.begin(recordNamespace,false))return false;
 Record disk{};
 size_t n=0;
 const auto status=probe(keys[i],n);
 uint8_t b[12]{};
 const bool valid=status==ESP_OK&&(n==8||n==12)&&
   p.getBytes(keys[i],b,n)==n&&decode(b,n,i,disk);
 bool ok=valid||status==ESP_ERR_NVS_NOT_FOUND;
 uint32_t best=score>disk.best?score:disk.best;
 if(cache[i].best>best)best=cache[i].best;
 const Record next{best,uint32_t(mode)};
 if(ok&&(!valid||n!=12||disk.best!=next.best||disk.mode!=next.mode)){
   putWord(b,next.best);putWord(b+4,next.mode);putWord(b+8,checksum(b,i));
   uint8_t verify[12]{};
   ok=p.putBytes(keys[i],b,sizeof b)==sizeof b&&
      p.getBytes(keys[i],verify,sizeof verify)==sizeof verify&&
      decode(verify,sizeof verify,i,disk)&&disk.best==next.best&&disk.mode==next.mode;
 }
 p.end();
 if(ok){cache[i]=next;selectedModes[i]=uint8_t(next.mode); }
 return ok;
}
}
inline bool save(int i,uint32_t score,int mode){
 Preferences p;
 return Detail::saveRecord(p,Detail::blobSize,i,score,mode,records,modes);
}
struct State{float x,y,vx,vy,tip[2],tipSpeed[2];int hits,note,combo,judgment,perfect,good,miss,maxCombo;uint32_t flash,carry,bumper[3];bool live;};
inline State s{};
constexpr bool validMode(int m){return m>=0&&m<4;}
constexpr int count(int m){return validMode(m)?24+8*m:0;}
constexpr int bx[]={33,64,95},by[]={28,20,28};
constexpr uint8_t patterns[4][8]={{0,1,2,3,0,2,1,3},{0,2,1,3,2,0,3,1},{0,1,0,2,3,2,1,3},{0,3,1,2,1,0,2,3}};
constexpr int lane(int mode,int n){return n>=0&&n<count(mode)?patterns[mode][n%8]:-1;}
constexpr int beat(int mode,int n){return n>=0&&n<count(mode)?2400+n*(560-mode*85)+(n%4==3?60:0):-1;}
constexpr int lateWindow(int mode){return validMode(mode)?145-mode*15:0;}
constexpr int judge(int mode,int delta){return !validMode(mode)?0:delta>=-(55-mode*5)&&delta<=55-mode*5?2:delta>=-(lateWindow(mode))&&delta<=lateWindow(mode)?1:0;}
static_assert(beat(3,1)>beat(3,0)&&judge(0,-50)==2&&judge(3,101)==0&&lane(1,8)==0&&lane(4,0)==-1&&beat(0,24)==-1,"Rhythm timing");
constexpr bool chartBounds(){
 for(int mode=0;mode<4;++mode){
   for(int i=0;i<count(mode);++i){
     if(lane(mode,i)<0||lane(mode,i)>3)return false;
     if(i&&beat(mode,i)-beat(mode,i-1)<=2*lateWindow(mode))return false;
   }
   const int perfect=55-mode*5;
   if(judge(mode,-perfect)!=2||judge(mode,perfect)!=2||
      judge(mode,-perfect-1)!=1||judge(mode,perfect+1)!=1)return false;
   if(judge(mode,-lateWindow(mode)-1)||judge(mode,lateWindow(mode)+1)||
      judge(mode,-lateWindow(mode))!=1||judge(mode,lateWindow(mode))!=1||judge(mode,0)!=2)return false;
 }
 return true;
}
static_assert(count(0)==24&&count(1)==32&&count(2)==40&&count(3)==48);
static_assert(chartBounds(),"Rhythm lanes and non-overlapping scoring windows");
constexpr bool mark(State& state,int mode,int rating,uint32_t elapsed){
 if(state.note<0||state.note>=count(mode)||rating<0||rating>2)return false;
 state.judgment=rating;state.flash=elapsed+250;++state.note;
 if(!rating){++state.miss;state.combo=0;return true;}
 if(rating==2)++state.perfect;else ++state.good;
 ++state.combo;
 if(state.combo>state.maxCombo)state.maxCombo=state.combo;
 return true;
}
constexpr void serve(State& s){for(auto& cooldown:s.bumper)cooldown=0;s.x=112;s.y=46;s.vx=s.vy=0;s.live=false;s.carry=0;s.tip[0]=s.tip[1]=s.tipSpeed[0]=s.tipSpeed[1]=0;}
inline void serve(){serve(s);}
struct Flipper{float x,y,ex,ey;};
constexpr float safeTip(float tip){return !ArcadeMotion::finite(tip)||tip>0?0:tip<-11?-11:tip;}
constexpr Flipper flipper(const State& s,bool right){return {right?107.f:20.f,46,right?72.f:55.f,51.f+safeTip(s.tip[right])};}
inline Flipper flipper(bool right){return flipper(s,right);}
constexpr void moveFlipper(State& s,bool right,bool held,float dt){
 const float old=safeTip(s.tip[right]);
 const float step=!ArcadeMotion::finite(dt)||dt<=0?0:dt>.05f?.05f:dt;
 const float next=ArcadeMotion::approachTimed(old,held?-11.f:0.f,held?180.f:125.f,step);
 s.tip[right]=next;
 s.tipSpeed[right]=step>0?float(constrain((double(next)-old)/step,-180.0,125.0)):0.f;
}
inline void moveFlipper(bool right,bool held,float dt){moveFlipper(s,right,held,dt);}
constexpr bool flip(State& s,bool right){
 if(!ArcadeMotion::finite(s.x)||!ArcadeMotion::finite(s.y)||
    !ArcadeMotion::finite(s.vx)||!ArcadeMotion::finite(s.vy)||
    !ArcadeMotion::finite(s.tip[right])||!ArcadeMotion::finite(s.tipSpeed[right])||
    s.x<16.f||s.x>111.f||s.y<35.f||s.y>56.f)return false;
 const Flipper f=flipper(s,right);
 const float dx=f.ex-f.x,dy=f.ey-f.y;
 const float t=constrain(((s.x-f.x)*dx+(s.y-f.y)*dy)/(dx*dx+dy*dy),0.f,1.f);
 const float px=f.x+t*dx,py=f.y+t*dy;
 float nx=s.x-px,ny=s.y-py;
 const float d=nx*nx+ny*ny;
 if(!(d<9.f))return false;
 if(d<.000001f){const float len=sqrtf(dx*dx+dy*dy);nx=dy*(right?-1:1)/len;ny=-fabsf(dx)/len;}
 else{const float len=sqrtf(d);nx/=len;ny/=len;}
 const float vx=constrain(s.vx,-220.f,220.f),vy=constrain(s.vy,-260.f,260.f);
 const float relative=vx*nx+(vy-t*constrain(s.tipSpeed[right],-180.f,125.f))*ny;
 if(relative>=0)return false;
 s.x=px+nx*3.01f;s.y=py+ny*3.01f;
 s.vx=constrain(vx-1.68f*relative*nx,-220.f,220.f);
 s.vy=constrain(vy-1.68f*relative*ny,-260.f,260.f);
 return true;
}
inline bool flip(bool right){return flip(s,right);}
}
