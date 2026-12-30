#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <esp_attr.h>
#include <nvs.h>
#include <cstring>
#include <esp_system.h>
#include <esp_idf_version.h>
#include <esp_heap_caps.h>
#include "identity.h"
#include "boot_policy.h"
namespace BootHealth {
inline constexpr const char* names[]={"Base","Buttons","I2C","OLED","Preferences","ADC","Weather","Soil","Archive","Advisor","Plant","Comfort","Settings","Calculator","Storage/RFID","Menu","Running","Recovery"};
inline constexpr const char* states[]={"NOT TESTED","RUNNING","PASS","WARNING","FAIL","SKIPPED"};
static_assert(sizeof names/sizeof *names==StageCount,"Stage labels");
RTC_NOINIT_ATTR inline Trace retained;
RTC_NOINIT_ATTR inline uint32_t retrySequence;
inline Trace previous{}, history{};
inline bool safe=false, trusted=false, previousAvailable=false;
inline uint32_t began=0;
inline esp_err_t journalError=ESP_ERR_INVALID_STATE;
inline const char* name(unsigned i){return i<StageCount?names[i]:"--";}
inline const char* reasonName(esp_reset_reason_t r,bool en=true){switch(r){
 case ESP_RST_POWERON:return en?"Power on":"Daya menyala";
 case ESP_RST_SW:return en?"Software reset":"Reset perangkat lunak";
 case ESP_RST_PANIC:return "Panic";
 case ESP_RST_TASK_WDT:return "Task watchdog";
 case ESP_RST_INT_WDT:return "Interrupt watchdog";
 case ESP_RST_WDT:return "Watchdog";
 case ESP_RST_BROWNOUT:return en?"Low supply voltage":"Tegangan rendah";
 case ESP_RST_DEEPSLEEP:return en?"Deep sleep":"Tidur dalam";
 case ESP_RST_EXT:return en?"External reset":"Reset eksternal";
 case ESP_RST_SDIO:return "SDIO";
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
 case ESP_RST_USB:return "USB";
 case ESP_RST_JTAG:return "JTAG";
 case ESP_RST_EFUSE:return "eFuse";
 case ESP_RST_PWR_GLITCH:return en?"Power glitch":"Gangguan daya";
 case ESP_RST_CPU_LOCKUP:return en?"CPU lockup":"CPU terkunci";
#endif
 default:return en?"Unknown":"Tidak diketahui";
}}
inline bool fault(esp_reset_reason_t r){return r==ESP_RST_PANIC||r==ESP_RST_TASK_WDT||r==ESP_RST_INT_WDT||r==ESP_RST_WDT||r==ESP_RST_BROWNOUT
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
 ||r==ESP_RST_PWR_GLITCH||r==ESP_RST_CPU_LOCKUP
#endif
 ;}
inline void seal(){retained.seal=checksum(retained);}
inline const char* stateName(unsigned s){return s<=Skipped?states[s]:"INVALID";}
inline void report(){
 constexpr auto caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
 const auto free=heap_caps_get_free_size(caps), block=heap_caps_get_largest_free_block(caps);
 const unsigned stack=uxTaskGetStackHighWaterMark(nullptr);
 Serial.printf("[BOOT] %s reset=%s RTC=%s previous=%s phase=%lu boots=%lu restarts=%lu failures=%lu safe=%d\n",Identity::firmwareName,reasonName(esp_reset_reason()),trusted?"valid":"unavailable",previousAvailable?name(previous.stage):"--",(unsigned long)previous.phase,(unsigned long)retained.boots,(unsigned long)retained.restarts,(unsigned long)retained.failures,safe);
 Serial.printf("[MEM] internal free=%u min=%u largest=%u PSRAM=%u/%u current task stack HWM=%u bytes; %s\n",unsigned(free),unsigned(heap_caps_get_minimum_free_size(caps)),unsigned(block),ESP.getFreePsram(),ESP.getPsramSize(),stack,free<24576||block<8192||stack<1024?"WARNING: low or unavailable resource":"resource snapshot only");
 for(unsigned i=0;i<StageCount;++i)Serial.printf("[DIAG] %s: %s %lu ms; previous=%s %lu ms\n",name(i),stateName(retained.status[i]),(unsigned long)retained.elapsed[i],previousAvailable?stateName(previous.status[i]):"--",(unsigned long)previous.elapsed[i]);
}
inline Checkpoint journal[2]{};
inline int journalSlot=-1;
inline constexpr const char* slots[]={"trace0","trace1"};
inline esp_err_t readCheckpoint(nvs_handle_t h,const char* key,Checkpoint& out){
 size_t bytes=sizeof(out);Checkpoint tmp{};
 const auto err=nvs_get_blob(h,key,&tmp,&bytes);
 if(err!=ESP_OK)return err;
 if(bytes!=sizeof(tmp)||(!validCheckpoint(tmp)&&!migrateCheckpoint(tmp)))return ESP_ERR_INVALID_STATE;
 out=tmp;return ESP_OK;
}
inline void loadJournal(){
 journal[0]={};journal[1]={};journalSlot=-1;
 nvs_handle_t h;
 const auto err=nvs_open("bioma-boot",NVS_READONLY,&h);
 journalError=err;
 if(err!=ESP_OK){Serial.printf("[BOOT] journal open: %s\n",esp_err_to_name(err));return;}
 for(int i=0;i<2;++i){const auto r=readCheckpoint(h,slots[i],journal[i]);
  Serial.printf("[BOOT] %s read: %s\n",slots[i],esp_err_to_name(r));}
 nvs_close(h);journalSlot=newest(journal[0],journal[1]);
}
inline bool checkpoint(const Trace& candidate){
 if(!valid(candidate)){journalError=ESP_ERR_INVALID_STATE;return false;}
 const int target=journalSlot==0?1:0;
 Checkpoint next{journalSlot<0?1u:journal[journalSlot].sequence+1u,candidate,0};
 next.crc=journalCRC(next);
 nvs_handle_t h;
 auto err=nvs_open("bioma-boot",NVS_READWRITE,&h);
 if(err==ESP_OK){
  err=nvs_set_blob(h,slots[target],&next,sizeof next);
  if(err==ESP_OK)err=nvs_commit(h);
  Checkpoint check{};
  if(err==ESP_OK)err=readCheckpoint(h,slots[target],check);
  if(err==ESP_OK&&memcmp(&next,&check,sizeof next))err=ESP_ERR_INVALID_STATE;
  nvs_close(h);
 }
 if(err==ESP_OK){journal[target]=next;journalSlot=target;}
 Serial.printf("[BOOT] journal %s: %s\n",slots[target],esp_err_to_name(err));
 journalError=err;return err==ESP_OK;
}
inline bool checkpoint(){return checkpoint(retained);}
inline void incident();
inline void loadIncident();
inline void start(){
 const auto r=esp_reset_reason();
 loadJournal();
 loadIncident();
 const bool saved=journalSlot>=0;
 const Trace flash=saved?journal[journalSlot].trace:Trace{};
 trusted=r!=ESP_RST_POWERON&&r!=ESP_RST_DEEPSLEEP&&r!=ESP_RST_UNKNOWN&&
         valid(retained)&&(!saved||retained.boots>=flash.boots);
 previous=trusted?retained:flash;
 previousAvailable=trusted||saved;
 const bool allowRetry=trusted&&saved&&retrySequence==journal[journalSlot].sequence&&
                       retryAuthorized(previous,flash,r==ESP_RST_SW);
 retrySequence=0;
 retained=transition(previous,previousAvailable,trusted&&fault(r),allowRetry,r);
 if(r==ESP_RST_POWERON||r==ESP_RST_DEEPSLEEP){
   retained.restarts=previous.restarts;seal();
 }
 Serial.printf("[BOOT] previous source=%s stage=%s%s\n",trusted?"RTC":saved?"NVS checkpoint":"none",
               previousAvailable?name(previous.stage):"--",trusted?"":" (not interruption evidence)");
 const bool interrupted=trusted&&fault(r)&&previous.phase==Starting;
 if(interrupted)incident();
 // Consume the verified token before normal initialization. A fallback or a
 // reset between commit and RTC update must not grant another attempt.
 if(allowRetry&&!checkpoint()){
   retained.phase=Recovering;retained.stage=Recovery;seal();
   Serial.println("[BOOT] retry blocked: token consumption not verified");
 }else if(!allowRetry&&retained.phase!=Recovering&&(!saved||interrupted))checkpoint();
 safe=retained.phase==Recovering;
}
inline void step(Stage s){
 if(!valid(retained)||s>=StageCount||retained.status[retained.stage]==Active||
    retained.phase!=Starting||
    (s==Base ? retained.stage!=Base||retained.status[Base]!=Untested :
       unsigned(s)!=retained.stage+1||retained.status[retained.stage]<Pass)){
   Serial.println("[BOOT] invalid or overlapping stage");return;
 }
 retained.stage=s;retained.status[s]=Active;retained.elapsed[s]=0;began=millis();seal();
 Serial.printf("[BOOT] BEGIN %s\n",name(s));
}
inline void done(Status status=Warning,const char* detail="init returned; function not tested"){
 const unsigned s=retained.stage;
 if(!canFinish(retained,status)){Serial.println("[BOOT] completion without active stage or invalid status");return;}
 retained.status[s]=status;retained.elapsed[s]=status==Skipped?0:millis()-began;seal();
 Serial.printf("[DIAG] %s %s %lu ms: %s\n",name(s),states[status],(unsigned long)retained.elapsed[s],detail?detail:"--");
}
inline bool ready(){
 if(safe||!canReady(retained))return false;
 Trace candidate=retained;
 candidate.stage=Running;candidate.status[Running]=Pass;
 candidate.elapsed[Running]=0;
 candidate.status[Recovery]=Untested;candidate.elapsed[Recovery]=0;candidate.failures=0;candidate.phase=Ready;candidate.seal=checksum(candidate);
 if(!checkpoint(candidate)){
   step(Running);done(Fail,"Ready checkpoint not verified");return false;
 }
 retained=candidate;report();return true;
}
inline void enterRecovery(){
 safe=true;
 for(auto& s:retained.status){if(s==Untested)s=Skipped;else if(s==Active)s=Fail;}
 const bool spent=retrySpent(retained)||retained.phase==Retry;
 retained.phase=Recovering;retained.stage=Recovery;
 retained.status[Recovery]=spent?Fail:Warning;retained.elapsed[Recovery]=0;seal();
 Serial.println(spent?"[BOOT] Recovery: retry budget exhausted":"[BOOT] Recovery: normal startup withheld");
 if(!checkpoint())Serial.println("[BOOT] Recovery active in RAM; journal not verified");
}
inline bool retry(){
 if(!safe||!valid(retained)||retained.phase!=Recovering||retained.status[Recovery]!=Warning)return false;
 Trace candidate=retained;candidate.phase=Retry;candidate.seal=checksum(candidate);
 if(!checkpoint(candidate)){Serial.println("[BOOT] retry refused: journal not verified");return false;}
 retrySequence=journal[journalSlot].sequence;
 retained=candidate;Serial.println("[BOOT] one normal retry requested");ESP.restart();return true;
}
// One latest incident snapshot. No writes during stage transitions or frames.
inline void loadIncident(){
 history={};
 ::Preferences p;
 if(p.begin("bioma-boot",true)){
   if(p.getBytesLength("incident1")==sizeof history)p.getBytes("incident1",&history,sizeof history);
   p.end();if(!valid(history))history={};
 }
}
inline void incident(){
 ::Preferences p;
 if(!trusted||!valid(previous)||previous.phase!=Starting||!fault(esp_reset_reason()))return;
 Trace event=previous;
 // Record the reset reason that exposed this incident, not the earlier reset.
 event.reset=retained.reset;event.seal=checksum(event);
 if(!memcmp(&event,&history,sizeof event))return;
 if(!p.begin("bioma-boot",false)){Serial.println("[BOOT] incident NVS unavailable");return;}
 Trace check{};
 const bool ok=p.putBytes("incident1",&event,sizeof event)==sizeof event&&p.getBytes("incident1",&check,sizeof check)==sizeof check&&valid(check)&&!memcmp(&event,&check,sizeof event);
 p.end();if(ok)history=check;
 Serial.println(ok?"[BOOT] incident verified":"[BOOT] incident save not verified");
}
}
