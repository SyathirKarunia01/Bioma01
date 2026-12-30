namespace SystemHealth {void draw();void input(int);}
#pragma once
#include <esp_heap_caps.h>
#include <esp_partition.h>
#if __has_include(<driver/temperature_sensor.h>)
#include <driver/temperature_sensor.h>
#else
#include <driver/temp_sensor.h>
#endif
constexpr int settingsPage=14;
namespace Settings {
const char* const labels[]={"CHIP TEMPERATURE","MEMORY INFO","DISPLAY SETTINGS","SYSTEM INFORMATION","INPUT DIAGNOSTICS","LANGUAGE","SILENT MODE","FACTORY RESET","SENSOR CONFIGURATION","CALIBRATION","SIGNAL PROCESSING","DATA HISTORY","SENSOR DIAGNOSTICS","SYSTEM SELF-TEST","STORAGE MANAGER","SYSTEM HEALTH MONITOR"};
const char* const modes[]={"DIM","LOW","MEDIUM","HIGH","CUSTOM"};
constexpr uint8_t presets[]={16,64,128,255};
int item=0, screen=-1, memory=0, aboutPage=0;
constexpr int silentItem=6;
unsigned inputDetail=0;
const char* silentMessage=nullptr;
uint32_t silentMessageAt=0;
bool selectsSilentMode(int i){return i==2&&screen<0&&item==silentItem;}
void toggleSilentMode(){
  const bool enabled=!Buzzer::isSilent();
  // Muting takes effect immediately; unmuting requires verified persistence.
  if(enabled)Buzzer::setSilent(true);
  const bool saved=nvs&&prefs.putBool("silentMode",enabled)==1&&
    prefs.getUChar("silentMode",255)==uint8_t(enabled);
  if(saved&&!enabled)Buzzer::setSilent(false);
  silentMessage=saved?(enabled?"SILENT MODE ON":"SILENT MODE OFF"):"NOT SAVED";
  silentMessageAt=millis();
}
const char* languageMessage="";
bool detail=false, initialized=false, sampled=false;
float temperature=NAN;
// Monitoring thresholds in Celsius, not chip operating limits.
constexpr float elevatedAt=60, highAt=80;
uint32_t sampleAt;
uint8_t oledContrast=128, brightnessMode=2, preview=128, previewMode=2;
const char* brightnessMessage="";
size_t total,freeBytes,largest,minimum,psTotal,psFree,flash,nvsSize;
void setDisplayBrightness(uint8_t value){
  const uint8_t commands[]={SSD1306_SETCONTRAST,value};
  if(oledAddr&&!oledPacket(0x00,commands,sizeof commands))
    Serial.println("[OLED] Contrast transfer failed");
}
uint8_t activeContrast(){return !menu&&page==settingsPage&&screen==2?preview:oledContrast;}
// Schema v1 keeps the two-byte legacy layout; read the old key only until
// the first successful save using the versioned key. No boot-time writes.
constexpr char oledSettingsKey[]="oledSettings-v1";
void loadDisplayBrightness(){
  // Store both named fields together, avoiding a split save on power loss.
  struct Record {uint8_t oledContrast,brightnessMode;};
  Record r{};
  if(!nvs)return;
  const char* key=prefs.isKey(oledSettingsKey)?oledSettingsKey:"oledSettings";
  if(loadConfig(key,r)&&
      r.brightnessMode<5&&(r.brightnessMode==4||r.oledContrast==presets[r.brightnessMode])){
    oledContrast=r.oledContrast;brightnessMode=r.brightnessMode;
  }
}
void saveDisplayBrightness(){
  const uint8_t r[]={preview,previewMode};
  if((preview!=oledContrast||previewMode!=brightnessMode)&&!saveConfig(oledSettingsKey,r)){
    brightnessMessage="STORAGE ERROR";return;
  }
  oledContrast=preview;brightnessMode=previewMode;brightnessMessage="SAVED";
}
#if __has_include(<driver/temperature_sensor.h>)
temperature_sensor_handle_t sensor=nullptr;
void chipTemperatureInit(){
  temperature_sensor_config_t cfg=TEMPERATURE_SENSOR_CONFIG_DEFAULT(20,100);
  if(temperature_sensor_install(&cfg,&sensor)!=ESP_OK)return;
  initialized=temperature_sensor_enable(sensor)==ESP_OK;
  if(!initialized){temperature_sensor_uninstall(sensor);sensor=nullptr;}
}
float chipTemperatureUpdate(){
  float t=NAN;
  if(!initialized||temperature_sensor_get_celsius(sensor,&t)!=ESP_OK)return NAN;
  return t;
}
#else
void chipTemperatureInit(){
  temp_sensor_config_t cfg=TSENS_CONFIG_DEFAULT();
  initialized=temp_sensor_set_config(cfg)==ESP_OK&&temp_sensor_start()==ESP_OK;
}
float chipTemperatureUpdate(){
  float t=NAN;
  if(!initialized||temp_sensor_read_celsius(&t)!=ESP_OK)return NAN;
  return t;
}
#endif
float getChipTemperature(){return temperature;}
void memoryInfoUpdate(){
  constexpr uint32_t caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
  total=heap_caps_get_total_size(caps);freeBytes=heap_caps_get_free_size(caps);
  largest=heap_caps_get_largest_free_block(caps);minimum=heap_caps_get_minimum_free_size(caps);
  psTotal=ESP.getPsramSize();psFree=ESP.getFreePsram();flash=ESP.getFlashChipSize();
  const auto* p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,"nvs");
  nvsSize=p?p->size:0;
}
bool readFlag(const char* key){return nvs&&prefs.isKey(key)&&prefs.getUChar(key,0)==1;}
void restore(){
  Buzzer::setSilent(!nvs || prefs.getUChar("silentMode",255)!=0);
  loadDisplayBrightness();
  Layout::english=readFlag("uiEnglish");
}
void settingsInit(){chipTemperatureInit();}
void settingsUpdate(uint32_t now){
  if(silentMessage&&int32_t(now-silentMessageAt)>=1500)silentMessage=nullptr;
  if(menu||page!=settingsPage||(screen!=0&&screen!=1))return;
  auto &health=SensorHealth::sensors[3];
  if(sampled&&now-sampleAt<(screen==0&&health.failures?150u:1000u))return;
  sampled=true;sampleAt=now;
  if(screen==0){
    if(!initialized)chipTemperatureInit();
    const float t=chipTemperatureUpdate();
    if(isfinite(t))temperature=t;
    SensorHealth::record(3,now,isfinite(t)?0:SensorHealth::DriverFailure);
  }else memoryInfoUpdate();
}
bool button(int i){
  int step=i==0?-1:1;
  if(screen==FactoryReset::item)return false; // Reset owns its modal input.
  if(screen<0){
    if(i==3)return true;
    constexpr int count=sizeof labels/sizeof *labels;
    if(i<2)item=(item+step+count)%count;
    if(selectsSilentMode(i)){toggleSilentMode();return false;}
    if(i==2){screen=item;if(screen==FactoryReset::item)FactoryReset::open();languageMessage="";sampled=false;detail=false;aboutPage=0;inputDetail=0;
      if(screen==2){preview=oledContrast;previewMode=brightnessMode;brightnessMessage="";}}
  }else if(i==3){
    if(screen==1&&detail){detail=false;return false;}
    if(screen==2&&preview!=oledContrast)setDisplayBrightness(oledContrast);
    screen=-1;
  }else if(screen==4){
    if(i==Buttons::Ok||i==Buttons::Right||i==Buttons::Down)inputDetail=(inputDetail+1)%6;
    if(i==Buttons::Up)inputDetail=(inputDetail+5)%6;
  }else if(screen==5&&i==2){
    const bool next=!Layout::english;
    const bool saved=nvs&&prefs.putUChar("uiEnglish",next?1:0)==1
        &&prefs.getUChar("uiEnglish",255)==(next?1:0);
    if(saved)Layout::english=next;
    languageMessage=saved?"":"NOT SAVED";
  }else if(screen==15){SystemHealth::input(i);
  }else if(screen==3){
    if(i<2)aboutPage=(aboutPage+step+3)%3;
  }else if(screen==1){
    if(i<2)memory=(memory+step+3)%3;
    if(i==2)detail=true;
  }else if(screen==2){
    if(i==2)saveDisplayBrightness();
    else {
      if(i<2){previewMode=previewMode==4?(i==0?3:0):(previewMode+step+4)%4;preview=presets[previewMode];}
      else {preview=constrain(int(preview)+(i==4?-5:5),0,255);previewMode=4;}
      setDisplayBrightness(preview);brightnessMessage="PREVIEW";
    }
  }
  return false;
}
void highlight(int y,const char* s){
  drawMenuRow(y,s,true);
}
void drawSettingsMenu(){
  char position[12];snprintf(position,sizeof position,"%d/%d",item+1,int(sizeof labels/sizeof *labels));
  drawStatusBar("SYSTEM SETTINGS","");
  constexpr int count=sizeof labels/sizeof *labels;
  drawMenuList(item,count,[](int k){return k==silentItem?(Buzzer::isSilent()?"SILENT MODE: ON":"SILENT MODE: OFF"):
      k==5?Layout::tr("BAHASA","LANGUAGE"):labels[k];});
  if(item==silentItem&&silentMessage)drawMenuFooter(silentMessage);else NavHint::menu();
}
void drawChipTemperaturePage(){
  float t=getChipTemperature();char s[16];
  if(isfinite(t)){snprintf(s,sizeof s,"%.1f C",t);oled.setTextSize(2);centered(13,s);oled.setTextSize(1);}
  else centered(17,"--");
  textAt(3,32,"ESP32-S3 CHIP TEMP");
  const auto &health=SensorHealth::sensors[3];
  if(!health.fresh()){char b[22];snprintf(b,sizeof b,"%s%s",health.state==SensorHealth::ERROR?"SENSOR ERROR":health.status(millis()),isfinite(t)&&strcmp(health.status(millis()),"LAST")?" / LAST":"");textAt(3,43,b);}
  else textAt(3,43,t>=highAt?"HIGH":t>=elevatedAt?"ELEVATED":"NORMAL");
  drawMenuFooter(NavHint::back());
}
void stat(int y,const char* label,size_t v){
  char s[22];
  if(v>=1048576)snprintf(s,sizeof s,"%s %.2f MB",label,v/1048576.);
  else if(v>=1024)snprintf(s,sizeof s,"%s %.1f KB",label,v/1024.);
  else snprintf(s,sizeof s,"%s %lu B",label,(unsigned long)v);
  textAt(3,y,s);
}
void bar(int y,unsigned value,unsigned maxValue){
  oled.drawRect(4,y,120,7,1);
  if(maxValue)oled.fillRect(6,y+2,116*min(value,maxValue)/maxValue,3,1);
}
size_t used(size_t capacity,size_t available){return capacity-min(capacity,available);}
unsigned percent(size_t capacity,size_t available){return capacity?100ULL*used(capacity,available)/capacity:0;}
void drawInternalHeapInfo(){
  if(!total){centered(27,"UNAVAILABLE");return;}
  stat(11,"Total",total);stat(19,"Free",freeBytes);stat(27,"Used",used(total,freeBytes));
  stat(35,"Max block",largest);stat(43,"Min free",minimum);
  oled.drawFastHLine(4,51,120,1);
  oled.fillRect(4,52,120*percent(total,freeBytes)/100,2,1);
}
void drawPsramInfo(){
  if(!psTotal){centered(27,"PSRAM NOT FOUND");return;}
  stat(11,"Total",psTotal);stat(19,"Free",psFree);stat(27,"Used",used(psTotal,psFree));
  char s[20];snprintf(s,sizeof s,"DETECTED | %u%%",percent(psTotal,psFree));textAt(3,35,s);bar(45,percent(psTotal,psFree),100);
}
void drawFlashInfo(){
  if(flash)stat(13,"Chip",flash);else textAt(3,13,"CHIP UNAVAILABLE");
  if(nvsSize)stat(24,"NVS partition",nvsSize);else textAt(3,24,"NVS UNAVAILABLE");
  textAt(3,36,"LittleFS: STATUS");
}
void drawMemoryInfoPage(){
  const char* names[]={"INTERNAL HEAP","PSRAM INFO","FLASH INFO"};
  drawStatusBar(detail?names[memory]:"MEMORY INFO","");
  if(!detail){
    for(int j=0;j<3;j++){int y=12+10*j;if(j==memory)highlight(y,names[j]);else textAt(5,y,names[j]);}
    if(total)bar(44,percent(total,freeBytes),100);
    drawMenuFooter(Layout::tr("^v Pilih OK Info; <>","^v Move OK Info; <>"));return;
  }
  if(memory==0)drawInternalHeapInfo();else if(memory==1)drawPsramInfo();else drawFlashInfo();
  drawMenuFooter("BACK = HOLD OK");
}
void drawBrightnessPage(){
  char s[22];snprintf(s,sizeof s,"%s  %u / 255",modes[previewMode],preview);
  centered(13,s);bar(24,preview,255);centered(34,Layout::tr("^v Preset Tahan <:Red","^v Preset Hold <:Dim"));centered(44,brightnessMessage);
  drawMenuFooter("BACK = HOLD OK");
}
void drawAboutPage(){
  char info[12];snprintf(info,sizeof info,"%d/3",aboutPage+1);
  drawStatusBar(Identity::deviceName,info);
  if(aboutPage==0){
    centered(17,Identity::firmwareName);
    centered(32,Identity::board);
    char version[16];snprintf(version,sizeof version,"Firmware %s",Identity::version);centered(43,version);
  }else if(aboutPage==1){
    centered(11,"Weather Station");
    centered(27,"Scientific Calculator");centered(35,"Countdown Timer");centered(43,"Stopwatch");
  }else {centered(23,"Made by Syathir");centered(33,"Karunia");}
  drawMenuFooter("BACK = HOLD OK");
}
bool resetEraseSelected=false;
void drawFactoryReset(){
  using namespace FactoryReset;
  using Layout::tr;
  drawStatusBar("FACTORY RESET?","");
  if(phase==Phase::Selected||phase==Phase::Armed){
    centered(13,"Permanent user erase");centered(23,"Env / Calc / RFID");
    centered(33,"Chess / Arcade");centered(43,"Restarts on success");
    if(phase==Phase::Armed){
      oled.fillRect(1,30,126,23,SSD1306_BLACK);
      drawMenuRow(31,"CANCEL",!resetEraseSelected);
      drawMenuRow(42,"ERASE (OK)",resetEraseSelected);
    }
    drawMenuFooter(NavHint::back());return;
  }
  if(phase==Phase::Complete||phase==Phase::RestartPending){
    centered(19,"ALL 5 VERIFIED EMPTY");centered(37,"Restarting...");return;
  }
  if(phase==Phase::Failed){
    centered(12,partial()?"PARTIAL RESET":"RESET FAILED");
    for(unsigned i=0;i<targetCount;++i){const auto& r=result(i);char row[22];
      snprintf(row,sizeof row,"%s %s",r.name,r.error!=ESP_OK?(r.erased?"ERR*":"ERR"):r.verified?"OK":r.erased?"DEL":"--");
      textAt(1,21+i*7,row);
    }
    char footer[24];snprintf(footer,sizeof footer,"%04X OK Retry%s",unsigned(error()),partial()?"":"");drawMenuFooter(footer);return;
  }
  if(phase==Phase::Preparing||phase==Phase::WaitingForWorkers){
    centered(23,"Waiting for storage");if(!partial())drawMenuFooter(NavHint::back());return;
  }
  centered(20,phase==Phase::Verifying?"Verifying":"Erasing");
  centered(36,result(current()).name);

}
void draw(){
  if(screen==FactoryReset::item){drawFactoryReset();return;}
  if(screen<0){drawSettingsMenu();return;}
  if(screen==15){SystemHealth::draw();return;}
  if(screen==1){drawMemoryInfoPage();return;}
  if(screen==3){drawAboutPage();return;}
  if(screen==5){
    drawStatusBar(Identity::deviceName,Layout::tr("BHS","LANG"));
    centered(16,Layout::tr("Bahasa Indonesia","English"));
    centered(29,Layout::tr("OK: Ganti bahasa","OK: Change language"));
    centered(43,Layout::tr("Tahan kanan: teks","Hold RIGHT: text"));
    drawMenuFooter(*languageMessage?languageMessage:NavHint::back());return;
  }
  drawStatusBar(labels[screen],"");
  if(screen==4){
    char line[22];
    oled.fillRect(0,0,128,8,0); textAt(0,0,"BUTTON DIAGNOSTICS");
    constexpr unsigned numbers[]={1,2,3,4,6};
    if(!inputDetail){
      unsigned row=0;
      for(auto i:Buttons::physical){
        snprintf(line,sizeof line,"BTN%u GPIO%02u %s",numbers[row],Buttons::pins[i],Buttons::state[i].down?"PRESSED":"RELEASED");
        textAt(0,10+8*row++,line);
      }
    }else{
      const auto i=Buttons::physical[inputDetail-1];
      const auto& b=Buttons::state[i];const auto& d=Buttons::diagnostic[i];
      snprintf(line,sizeof line,"BTN%u GPIO%02u %s",numbers[inputDetail-1],Buttons::pins[i],Buttons::labels[i]);textAt(0,10,line);
      snprintf(line,sizeof line,"RAW %s  DB %s",b.raw?"LOW":"HIGH",b.down?"DOWN":"UP");textAt(0,18,line);
      snprintf(line,sizeof line,"LAST: %s",d.event);textAt(0,26,line);
      snprintf(line,sizeof line,"SHORT %lu",(unsigned long)d.shortCount);textAt(0,34,line);
      snprintf(line,sizeof line,"LONG %lu %s",(unsigned long)d.longCount,d.shortCount||d.longCount?"SEEN":"");textAt(0,42,line);
    }
    drawMenuFooter("OK Detail  LEFT Back");return;
  }
  if(screen==0)drawChipTemperaturePage();else if(screen==2)drawBrightnessPage();
}
}
