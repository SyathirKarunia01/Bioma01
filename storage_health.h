#pragma once
#include "storage_health_state.h"
#include "storage_monitor.h"
#include "factory_reset.h"
namespace StorageHealth {
constexpr Level classify(size_t used,size_t free,size_t total,bool rejected=false){
 return !total?Unknown:!free||rejected?Full:used*100>=90*total?Critical:used*100>=80*total?Warning:Normal;
}
static_assert(classify(79,21,100)==Normal && classify(80,20,100)==Warning &&
 classify(90,10,100)==Critical && classify(100,0,100)==Full &&
 classify(0,0,0)==Unknown && classify(80,20,100,true)==Full,"Storage policy");
nvs_stats_t stats{};
esp_err_t status=ESP_FAIL,lastWrite=ESP_OK;
bool isFullError(esp_err_t e){return e==ESP_ERR_NVS_NOT_ENOUGH_SPACE||e==ESP_ERR_NVS_PAGE_FULL;}
uint32_t checked=0;
Level level=Unknown;
bool pending=false, rejected=false;
const char* label(){switch(level){case Normal:return "NORMAL";case Warning:return "ALMOST FULL";case Critical:return "CRITICAL";case Full:return "FULL";default:return "UNAVAILABLE";}}
unsigned percent(){return stats.total_entries?100*stats.used_entries/stats.total_entries:0;}
void refresh(uint32_t now,bool cleanup){
 checked=now;if(cleanup)rejected=false;
 nvs_stats_t next{};status=nvs_get_stats(nullptr,&next);stats=next;
 Level nextLevel=status==ESP_OK?classify(stats.used_entries,stats.free_entries,stats.total_entries,rejected):Unknown;
 if(nextLevel>=Warning&&(level<Warning||nextLevel>level))pending=true;
 if(nextLevel<Warning)pending=false;
 level=nextLevel;
}
void tick(uint32_t now){if(now-checked>=15000)refresh(now);}
// Logical guard, not a dedicated partition. NVS can reject earlier than
// entry totals suggest (fragmentation and garbage collection overhead).
bool write(const char* ns,const char* key,const void* data,size_t bytes,bool background=false){
 if(!ownsConfigStorage()||FactoryReset::phase!=FactoryReset::Phase::Idle){
  lastWrite=ESP_ERR_INVALID_STATE;return false;
 }
 nvs_handle_t h;
 refresh(millis());
 if(status!=ESP_OK){lastWrite=status;return false;}
 if(!stats.free_entries){lastWrite=ESP_ERR_NVS_NOT_ENOUGH_SPACE;return false;}
 // Reserve logical headroom only for unattended writes.
 if(background&&(level>=Critical||StorageMonitor::state.level>=StorageMonitor::Critical||stats.free_entries<(bytes+31)/32+34)){lastWrite=ESP_ERR_NVS_NOT_ENOUGH_SPACE;return false;}
 esp_err_t e=nvs_open(ns,NVS_READWRITE,&h);
 if(e==ESP_OK){e=nvs_set_blob(h,key,data,bytes);if(e==ESP_OK)e=nvs_commit(h);nvs_close(h);}
 lastWrite=e;
 if(isFullError(e)){rejected=true;refresh(millis());}
 return e==ESP_OK;
}
}
