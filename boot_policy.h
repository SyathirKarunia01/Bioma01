#pragma once
#include <stdint.h>
#include <initializer_list>
namespace BootHealth {
constexpr uint32_t magic=0x42494F34, version=2, threshold=3, maximum=65535;
enum Stage:uint8_t {Base,Buttons,Bus,Display,Preferences,ADC,Weather,Soil,Archive,Advisor,Plant,Comfort,Settings,Calculator,Storage,Menu,Running,Recovery,StageCount};
enum Status:uint8_t {Untested,Active,Pass,Warning,Fail,Skipped};
enum Phase:uint32_t {Starting,Ready,Recovering,Retry};
// All fields are aligned 32-bit words. No compiler-dependent bools or padding.
struct Trace {
 uint32_t tag, format, stage, failures, boots, restarts, phase, reset;
 uint32_t status[StageCount], elapsed[StageCount], seal;
};
static_assert(sizeof(Trace)==(9+2*StageCount)*4,"RTC/NVS layout");
constexpr uint32_t mix(uint32_t h,uint32_t v){
 for(unsigned i=0;i<4;++i){h=(h^(v&255u))*16777619u;v>>=8;}
 return h;
}
constexpr uint32_t checksum(const Trace& t){
 uint32_t h=2166136261u;
 for(uint32_t v:{t.tag,t.format,t.stage,t.failures,t.boots,t.restarts,t.phase,t.reset})h=mix(h,v);
 for(unsigned i=0;i<StageCount;++i){h=mix(h,t.status[i]);h=mix(h,t.elapsed[i]);}
 return h;
}
// Warning is qualified evidence only for these explicitly named stages.
constexpr bool required(const Trace& t){
 return t.status[Base]==Pass&&t.status[Buttons]==Warning&&t.status[Bus]==Pass&&
 t.status[Display]==Warning&&t.status[Preferences]==Warning&&
 t.status[Storage]==Warning&&t.status[Menu]==Warning;
}
constexpr uint32_t resetCode(uint32_t reason){return reason<=15?reason:0;}
constexpr bool valid(const Trace& t){
 if(t.tag!=magic||t.format!=version||t.stage>=StageCount||t.failures>maximum||!t.boots||t.boots>maximum||t.restarts>t.boots||t.failures>t.restarts||t.phase>Retry||t.reset!=resetCode(t.reset)||t.seal!=checksum(t))return false;
 if(t.phase==Ready&&(t.stage!=Running||t.failures||t.status[Running]!=Pass||t.status[Recovery]!=Untested||!required(t)))return false;
 if(t.phase>=Recovering&&(t.stage!=Recovery||t.status[Recovery]==Pass))return false;
 if(t.phase==Starting&&(t.stage==Recovery||t.status[Running]==Pass||
    (t.status[Recovery]!=Untested&&t.status[Recovery]!=Fail)))return false;
 if(t.phase==Retry&&t.status[Recovery]!=Warning)return false;
 for(unsigned i=0;i<StageCount;++i){
  const auto s=t.status[i];
  if(s>Skipped||(s==Active&&i!=t.stage)||((s==Untested||s==Active||s==Skipped)&&t.elapsed[i]))return false;
 }
 return true;
}
constexpr unsigned mandatoryRetries=1;
static_assert(mandatoryRetries==1,"Recovery Fail encodes one consumed retry");
constexpr bool retrySpent(const Trace& t){return t.status[Recovery]==Fail;}
constexpr uint32_t inc(uint32_t n){return n<maximum?n+1:maximum;}
constexpr Trace transition(const Trace& old,bool trusted,bool fault,bool software,uint32_t reason){
 trusted=trusted&&valid(old);
 const bool attempt=trusted&&old.phase==Retry&&software;
 const bool spent=trusted&&(retrySpent(old)||old.phase==Retry);
 Trace t{};t.tag=magic;t.format=version;t.stage=Base;t.phase=Starting;t.reset=resetCode(reason);
 t.boots=inc(trusted?old.boots:0);t.restarts=trusted?inc(old.restarts):0;
 t.failures=trusted?old.failures:0;
 if(trusted&&old.phase==Starting&&fault)t.failures=inc(t.failures);
 if(spent)t.status[Recovery]=Fail;
 if(!attempt&&(spent||t.failures>=threshold||(trusted&&old.phase>=Recovering))){
   t.phase=Recovering;t.stage=Recovery;
 }
 t.seal=checksum(t);return t;
}
// All words are fed least-significant byte first, independent of layout.
struct Checkpoint { uint32_t sequence; Trace trace; uint32_t crc; };
static_assert(sizeof(Checkpoint)==sizeof(Trace)+8,"checkpoint layout");
constexpr uint32_t crcWord(uint32_t crc,uint32_t word){
 for(unsigned bit=0;bit<32;++bit){crc=(crc>>1)^(((crc^word)&1u)?0xedb88320u:0u);word>>=1;}
 return crc;
}
constexpr uint32_t journalCRC(const Checkpoint& c){
 const auto& t=c.trace;
 uint32_t crc=crcWord(0xffffffffu,c.sequence);
 for(uint32_t v:{t.tag,t.format,t.stage,t.failures,t.boots,t.restarts,t.phase,t.reset})crc=crcWord(crc,v);
 for(unsigned i=0;i<StageCount;++i){crc=crcWord(crc,t.status[i]);crc=crcWord(crc,t.elapsed[i]);}
 return ~crc;
}
constexpr bool validCheckpoint(const Checkpoint& c){return valid(c.trace)&&c.crc==journalCRC(c);}
constexpr bool migrateCheckpoint(Checkpoint& c){
 auto next=c;
 auto& t=next.trace;
 if(t.format!=1||t.seal!=checksum(t)||c.crc!=~crcWord(crcWord(0xffffffffu,c.sequence),t.seal))return false;
 if(t.reset!=resetCode(t.reset))return false;
 if(t.phase==Ready&&(t.stage!=Running||t.failures||t.status[Running]!=Pass))return false;
 t.format=version;
 // Preserve counters and evidence, without granting a new Ready on old evidence.
 if(t.phase==Ready){t.phase=Starting;t.status[Running]=Warning;}
 t.seal=checksum(t);next.crc=journalCRC(next);
 if(!validCheckpoint(next))return false;
 c=next;return true;
}
constexpr int newest(const Checkpoint& a,const Checkpoint& b){
 const bool x=validCheckpoint(a),y=validCheckpoint(b);
 return !x?(y?1:-1):!y?0:(b.sequence!=a.sequence&&uint32_t(b.sequence-a.sequence)<0x80000000u?1:0);
}
constexpr bool canFinish(const Trace& t,unsigned status){
 return valid(t)&&t.status[t.stage]==Active&&status>=Pass&&status<=Skipped;
}
constexpr bool sameTrace(const Trace& a,const Trace& b){
 if(a.tag!=b.tag||a.format!=b.format||a.stage!=b.stage||a.failures!=b.failures||
    a.boots!=b.boots||a.restarts!=b.restarts||a.phase!=b.phase||a.reset!=b.reset||a.seal!=b.seal)return false;
 for(unsigned i=0;i<StageCount;++i)if(a.status[i]!=b.status[i]||a.elapsed[i]!=b.elapsed[i])return false;
 return true;
}
constexpr bool retryAuthorized(const Trace& rtc,const Trace& flash,bool software){
 return software&&valid(rtc)&&valid(flash)&&rtc.phase==Retry&&flash.phase==Retry&&
        sameTrace(rtc,flash);
}
constexpr bool canReady(const Trace& t){
 return valid(t)&&t.phase==Starting&&t.stage==Menu&&t.status[Running]==Untested&&required(t);
}
}
