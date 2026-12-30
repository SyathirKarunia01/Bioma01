#include "storage_monitor.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <esp_partition.h>

namespace StorageMonitor {
State state{};
Event events[8]{};
unsigned eventCount=0,eventHead=0;
static uint32_t last=0;
static bool started=false,ramLow=false,psLow=false;
static void event(const char* text){
 events[eventHead]={millis(),text};eventHead=(eventHead+1)%8;
 if(eventCount<8)++eventCount;
}
const char* label(Level level){
 static const char* const labels[]={"STORAGE NORMAL","STORAGE WARNING","STORAGE ALMOST FULL","STORAGE CRITICAL","STORAGE NEARLY FULL","STORAGE FULL"};
 return labels[level];
}
static size_t freeBytes(){return state.used<=state.total?state.total-state.used:0;}
static void measure(){state.total=LittleFS.totalBytes();state.used=LittleFS.usedBytes();}
static void levels(){
 if(!state.total)return;
 state.percent=unsigned(100ULL*min(state.used,state.total)/state.total);
 const Level next=classify(state.percent,state.level,freeBytes()<headroom+startBudget);
 if(next!=state.level&&next>=Warning)event(label(next));
 state.level=next;
}
void psramFailure(bool failed){if(failed&&!state.psFailed)event("PSRAM WARNING");state.psFailed=failed;}
void tick(uint32_t now){
 if(started&&now-last<2000)return;
 if(!started){
  state.fs=LittleFS.begin(false);
  state.chip=ESP.getFlashChipSize();
  const auto* fs=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
  const auto* nvs=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,"nvs");
  state.partition=fs?fs->size:0;state.nvsPartition=nvs?nvs->size:0;

 }
 started=true;last=now;
 constexpr uint32_t ram=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT, ps=MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT;
 state.ramTotal=heap_caps_get_total_size(ram);state.ramFree=heap_caps_get_free_size(ram);
 state.ramMin=heap_caps_get_minimum_free_size(ram);state.ramLargest=heap_caps_get_largest_free_block(ram);
 state.stack=uxTaskGetStackHighWaterMark(nullptr);
 state.psTotal=heap_caps_get_total_size(ps);state.psFree=heap_caps_get_free_size(ps);
 state.psLargest=heap_caps_get_largest_free_block(ps);
 const bool r=state.ramFree<(ramLow?32768:24576)||state.ramLargest<(ramLow?12288:8192);
 const bool p=!state.psTotal||state.psLargest<(psLow?131072:65536);
 if(r&&!ramLow)event("RAM WARNING");
 if(p&&!psLow)event("PSRAM WARNING");
 ramLow=r;psLow=p;
 if(state.fs){measure();levels();}
}
}
