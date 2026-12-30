#pragma once
#include <cstring>
#include "navigation_policy.h"
namespace StorageUI {
constexpr int item=14;
int view=-2,selected=0,cleanup=0;
unsigned eventOffset=0;
bool confirm=false,removeSelected=false,notice=false;
uint32_t noticeAt=0;
const char* result="";
int freed=0;
const char* const items[]={"STORAGE OVERVIEW","STORAGE USAGE","DATA MANAGEMENT","ENVIRONMENT HISTORY","ALERT HISTORY","SYSTEM LOGS","CALIBRATION PROFILES","STORAGE CLEANUP","STORAGE DIAGNOSTICS","INTERNAL RAM STATUS","PSRAM STATUS","FLASH STORAGE STATUS","LITTLEFS STATUS","STORAGE WARN HISTORY"};
constexpr int itemCount=sizeof items/sizeof *items;
const char* const categories[]={"ANALYTICS ARCHIVE","SENSOR HISTORY (RAM)","ALERT HISTORY (RAM)","SELF-TEST (RAM)"};
void open(){view=-1;selected=0;confirm=removeSelected=notice=false;result="";StorageHealth::refresh(millis());}
size_t archiveBytes(){return nvs?(prefs.getBytesLength(Advanced::archiveKey)?prefs.getBytesLength(Advanced::archiveKey):prefs.getBytesLength("advArchive1")):0;}
bool eraseArchive(){
 if(!nvs)return false;
 nvs_handle_t h;
 if(nvs_open(FactoryReset::environment,NVS_READWRITE,&h)!=ESP_OK)return false;
 esp_err_t e=ESP_OK;
 for(const char* key:{"advArchive1",Advanced::archiveKey}){auto r=nvs_erase_key(h,key);if(r!=ESP_OK&&r!=ESP_ERR_NVS_NOT_FOUND){e=r;break;}}
 if(e==ESP_OK)e=nvs_commit(h);
 nvs_close(h);return e==ESP_OK;
}
void erase(){
 StorageHealth::refresh(millis());const auto before=StorageHealth::stats.free_entries;const bool measured=StorageHealth::status==ESP_OK;
 bool ok=true;
 switch(cleanup){
 case 0:ok=eraseArchive();if(ok){Advanced::archive.head=Advanced::archive.count=0;Advanced::dirty=Advanced::storageError=false;Advanced::savedAt=millis();Advanced::attempted=Advanced::savedOnce=false;}break;
 case 1:Weather::recent.head=Weather::recent.count=Weather::daily.head=Weather::daily.count=0;break;
 case 2:Advanced::eventCount=Advanced::eventHead=0;Advanced::banner=false;break;
 case 3:Advanced::cancelTests();for(unsigned j=0;j<Advanced::moduleCount;++j)Advanced::mark(j,Advanced::NotTested,"");break;
 default:ok=false;
 }
 StorageHealth::refresh(millis(),ok&&cleanup==0);
 freed=measured&&StorageHealth::status==ESP_OK?int(StorageHealth::stats.free_entries)-int(before):0;
 result=ok?cleanup==0?"ARCHIVE CLEARED":"RAM HISTORY CLEARED":"DELETE FAILED";
 confirm=false;
}
bool input(int i,bool held){
 if(notice){if(!held&&i==2){open();}else if(!held&&i==3)notice=false;return true;}
 if(view==-2)return false;
 if(held)return true;
 if(confirm){if(i<2)removeSelected=!removeSelected;if(i==3||(i==2&&!removeSelected))confirm=false;else if(i==2)erase();return true;}
 if(i==3){if(view==-1)view=-2;else view=-1;return true;}
 int step=i==0?-1:i==1?1:0;
 if(view==-1){selected=(selected+step+itemCount)%itemCount;if(i==2){view=selected;result="";eventOffset=0;}return true;}
 if(view==13&&step&&StorageMonitor::eventCount)eventOffset=(eventOffset+step+StorageMonitor::eventCount)%StorageMonitor::eventCount;
 if(view==7){if(step){cleanup=(cleanup+step+4)%4;result="";}if(i==2){confirm=true;removeSelected=false;}}
 return true;
}
NavigationPolicy::Notice tick(uint32_t now){
 using NavigationPolicy::Notice;
 const auto action=NavigationPolicy::storageNotice(notice,now-noticeAt>=6500,
   menu,view!=-2,Layout::reading,oledAddr!=0,StorageHealth::pending);
 if(action==Notice::Open){StorageHealth::pending=false;notice=true;noticeAt=now;}
 else if(action==Notice::Close)notice=false;
 return action;
}
void draw(){
 using namespace StorageHealth;
 char b[24];
 auto row=[&](int y,const char* fmt,unsigned a,unsigned c=0){snprintf(b,sizeof b,fmt,a,c);textAt(3,y,b);};
 if(notice){
  drawStatusBar("STORAGE WARNING","");drawDialogPanel();centered(13,label());
  row(23,"NVS USED: %u%%",percent());row(33,"FREE ENTRIES: %u",stats.free_entries);
  centered(43,level==Full?"CANNOT SAVE DATA":"CLEAR ARCHIVE");drawMenuFooter("3 OPEN   4 CLOSE");return;
 }
 if(confirm){
  drawStatusBar("DELETE SELECTED?","");drawDialogPanel();centered(13,categories[cleanup]);
  if(cleanup==0)row(23,"BLOB: %u B",archiveBytes());else centered(23,"RAM ONLY");
  drawMenuRow(33,"CANCEL",!removeSelected,2,124,false);drawMenuRow(43,"DELETE",removeSelected,2,124,false);
  NavHint::menu();return;
 }
 drawStatusBar(view<0?"STORAGE MANAGER":items[view],"");
 if(level>=Warning&&!Buzzer::isSilent()){oled.drawRect(121,1,6,6,1);oled.drawFastVLine(123,2,3,1);oled.drawPixel(123,6,1);}
 if(view<0){drawMenuList(selected,itemCount,[](int i){return items[i];});NavHint::menu();return;}
 const auto& m=StorageMonitor::state;
 if(view>=9){
  auto kib=[&](int y,const char* name,size_t bytes){snprintf(b,sizeof b,"%s %u KiB",name,unsigned(bytes/1024));textAt(3,y,b);};
  switch(view){
  case 9:kib(12,"FREE",m.ramFree);kib(22,"MIN FREE",m.ramMin);kib(32,"MAXBLOCK",m.ramLargest);
   row(42,"FRAG %u%% STACK %uB",m.ramFree?100-100*m.ramLargest/m.ramFree:0,m.stack);break;
  case 10:kib(12,"TOTAL",m.psTotal);kib(22,"USED",m.psTotal-m.psFree);kib(32,"FREE",m.psFree);centered(42,m.psFailed?"BUFFER ALLOC FAILED":m.psTotal?"PSRAM AVAILABLE":"PSRAM UNAVAILABLE");break;
  case 11:kib(12,"CHIP",m.chip);kib(22,"FS PART",m.partition);kib(32,"NVS PART",m.nvsPartition);row(42,"NVS FREE ENTRIES %u",stats.free_entries);break;
  case 12:if(!m.fs){centered(24,"LITTLEFS UNAVAILABLE");break;}kib(12,"TOTAL",m.total);kib(22,"USED",m.used);kib(32,"FREE",m.total>=m.used?m.total-m.used:0);centered(42,StorageMonitor::label(m.level));break;
  case 13:if(!StorageMonitor::eventCount)centered(22,"NO WARNINGS THIS BOOT");else{const auto e=StorageMonitor::events[(StorageMonitor::eventHead+7-eventOffset)%8];centered(22,e.text);row(42,"UPTIME: %u s",e.at/1000);}break;
  }
  NavHint::menu();return;
 }
 switch(view){
 case 0:case 1:
  centered(12,"NVS PARTITION ENTRIES");
  if(status!=ESP_OK){centered(32,"NVS UNAVAILABLE");break;}
  if(view==0){row(23,"USED: %u%%",percent());oled.drawRect(3,34,122,7,1);oled.fillRect(4,35,120*percent()/100,5,1);centered(44,label());}
  else{row(23,"TOTAL: %u",stats.total_entries);row(33,"USED: %u",stats.used_entries);row(43,"FREE: %u",stats.free_entries);}break;
 case 2:row(22,"ARCHIVE: %u B",archiveBytes());centered(42,"CONFIG PROTECTED");break;
 case 3:row(12,"ANALYTICS: %u",Advanced::archive.count);row(22,"BLOB: %u B",archiveBytes());row(32,"SENSOR RAM: %u/%u",Weather::recent.count,Weather::daily.count);centered(42,Advanced::storageError?"SNAPSHOT NOT SAVED":"RECENT / DAILY");break;
 case 4:row(12,"RAM RECORDS: %u/24",Advanced::eventCount);centered(32,"OLDEST ROTATES");break;
 case 5:centered(12,"NO PERSISTENT LOG");centered(32,"SELF-TEST IN RAM");break;
 case 6:centered(12,"ACTIVE DATA PROTECTED");centered(32,"USE CALIBRATION MENU");break;
 case 7:
  if(*result){centered(13,result);if(cleanup==0&&freed>0)row(23,"NVS FREE +%u ENTRIES",freed);else centered(23,cleanup==0?"NO ENTRY GAIN SHOWN":"NVS NOT CHANGED");centered(43,categories[cleanup]);}
  else drawMenuList(cleanup,4,[](int i){return categories[i];});
  NavHint::menu();return;
 case 8:centered(12,status==ESP_OK?"NVS STATS AVAILABLE":"NVS STATS FAILED");centered(22,StorageMonitor::state.fs?"LITTLEFS MOUNTED":"LITTLEFS UNAVAILABLE");centered(32,lastWrite==ESP_OK?"NO LAST WRITE ERROR":"LAST WRITE FAILED");centered(42,"AUTO CLEANUP OFF");break;
 }
 drawMenuFooter(NavHint::back());
}
}
