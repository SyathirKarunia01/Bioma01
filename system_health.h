#pragma once
#include <esp_heap_caps.h>
#include <esp_timer.h>
namespace SystemHealth {
constexpr double ratio(size_t a,size_t b){return b&&a<=b?100.*a/b:-1;}
constexpr double fragmentation(size_t block,size_t free){return free&&block<=free?100.-ratio(block,free):-1;}
constexpr uint64_t seconds(uint64_t us){return us/1000000;}
static_assert(ratio(75,100)==75&&fragmentation(25,100)==75&&fragmentation(0,0)==-1&&seconds(86400000000ULL)==86400,"resource math");
struct Mem {size_t total,free,block,minimum;size_t used()const{return total>=free?total-free:0;}} ram{},ps{};
Mem read(uint32_t caps){return {heap_caps_get_total_size(caps),heap_caps_get_free_size(caps),heap_caps_get_largest_free_block(caps),heap_caps_get_minimum_free_size(caps)};}
size_t peak=0;uint64_t loopLatest=0,loopPeak=0;uint32_t at=0;int view=0;
void tick(uint32_t now){if(now-at<1000)return;at=now;ram=read(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);ps=read(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);peak=max(peak,ram.used());Wellbeing::pressureOnMemory=ram.total&&(ram.free<24576||ram.block<8192);}
struct LoopProbe {
 bool active;
 int64_t start;
 explicit LoopProbe(bool enabled):active(enabled),start(enabled?esp_timer_get_time():0){}
 ~LoopProbe(){if(active){loopLatest=esp_timer_get_time()-start;loopPeak=max(loopPeak,loopLatest);}}
};
const char* status(){if(!ram.total)return "INSUFFICIENT DATA";if(ram.free<8192&&ram.block<4096)return "CRITICAL";if(Wellbeing::pressureOnMemory||StorageHealth::level>=StorageHealth::Warning)return "WARNING";return ram.free>ram.total/4&&ps.total&&StorageHealth::level==StorageHealth::Normal?"EXCELLENT":"GOOD";}
const char* reset(){switch(esp_reset_reason()){case ESP_RST_POWERON:return "POWER ON";case ESP_RST_SW:return "SOFTWARE RESET";case ESP_RST_PANIC:return "PANIC";case ESP_RST_INT_WDT:return "INTERRUPT WATCHDOG";case ESP_RST_TASK_WDT:return "TASK WATCHDOG";case ESP_RST_WDT:return "WATCHDOG";case ESP_RST_BROWNOUT:return "BROWNOUT";default:return "OTHER / UNKNOWN";}}
void input(int b){if(b<2)view=(view+(b?1:8))%9;}
void draw(){using PlantEngine::line;using PlantEngine::val;using Settings::stat;
 drawStatusBar("SYSTEM HEALTH","");
 if(view==0){line(13,status());if(ram.total)val(24,"Heap used",ratio(ram.used(),ram.total),"%");else line(24,"Heap unavailable");if(ps.total)val(35,"PSRAM used",ratio(ps.used(),ps.total),"%");else line(35,"PSRAM NOT AVAILABLE");line(46,StorageHealth::label());}
 else if(view==1||view==2){auto m=view==1?ram:ps;line(12,view==1?"INTERNAL HEAP":"PSRAM");if(!m.total)line(28,"NOT AVAILABLE");else{stat(21,"Total",m.total);stat(30,"Free",m.free);stat(39,"Used",m.used());stat(48,"Max block",m.block);}}
 else if(view==3){line(13,"EST. FRAGMENTATION");double a=fragmentation(ram.block,ram.free),b=fragmentation(ps.block,ps.free);val(27,"Heap",a<0?NAN:a,"%");val(40,"PSRAM",b<0?NAN:b,"%");}
 else if(view==4){line(13,"CPU % NOT AVAILABLE");val(25,"Loop",loopLatest/1000.,"ms");val(36,"Max loop",loopPeak/1000.,"ms");line(47,"Wall time, not CPU %");}
 else if(view==5){double s=seconds(esp_timer_get_time());val(13,"Uptime",s,"s");val(24,"Uptime",s/60.,"min");val(35,"Hours",s/3600.,"h");val(46,"Days",s/86400.,"d");}
 else if(view==6){line(13,reset());val(24,"Plant session",PlantEngine::db.session);uint64_t errors=0,i2c=0;for(int i=0;i<3;++i){errors+=PlantEngine::quality[i].bad;if(i<2)i2c+=PlantEngine::quality[i].transport;}val(35,"Bad readings",errors);val(46,"Sensor I2C",i2c);}
 else if(view==8){line(13,"HARDWARE DIAGNOSTICS");line(24,HardwareDiag::chipStatus());line(35,HardwareDiag::adcStatus());}
 else{stat(13,"Heap min",ram.minimum);if(ps.total)stat(24,"PSRAM min",ps.minimum);else line(24,"PSRAM NOT AVAILABLE");stat(35,"Peak used",peak);if(StorageHealth::status==ESP_OK)val(46,"NVS used",StorageHealth::percent(),"%");else line(46,"NVS UNAVAILABLE");}
 drawMenuFooter("1/2 PAGE L/R Back");
}
}
