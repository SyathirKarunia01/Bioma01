#pragma once
bool bootPolicyRuntimeTests();
namespace BootRecovery {
int item=0, view=0, logStage=0;
unsigned test=0,seen=0;
constexpr unsigned buttonCount=sizeof ::Buttons::physical/sizeof *::Buttons::physical;
bool observed[buttonCount]{};
uint32_t testAt=0,buttonAt=0;
bool retryError=false;
constexpr unsigned memoryBytes=512;
const BootHealth::Trace* verifiedLog(){
 using namespace BootHealth;
 if(valid(history))return &history;
 const int slot=newest(journal[0],journal[1]);
 return slot<0?nullptr:&journal[slot].trace;
}
esp_err_t storageTest(){
 constexpr char space[]="bioma-diag", key[]="probe";
 constexpr uint32_t pattern=0xa55a13e7;
 nvs_handle_t h{};
 auto err=nvs_open(space,NVS_READWRITE,&h);
 if(err!=ESP_OK)return err;
 uint32_t actual=0;
 err=nvs_get_u32(h,key,&actual);
 // A value of any type already here is not ours to remove.
 if(err!=ESP_ERR_NVS_NOT_FOUND){
  nvs_close(h);
  return err==ESP_OK?ESP_ERR_INVALID_STATE:err;
 }
 err=nvs_set_u32(h,key,pattern);
 if(err==ESP_OK)err=nvs_commit(h);
 nvs_close(h);
 if(err==ESP_OK){
  err=nvs_open(space,NVS_READONLY,&h);
  if(err==ESP_OK){
   err=nvs_get_u32(h,key,&actual);
   if(err==ESP_OK&&actual!=pattern)err=ESP_FAIL;
   nvs_close(h);
  }
 }
 auto cleanup=nvs_open(space,NVS_READWRITE,&h);
 if(cleanup==ESP_OK){
  cleanup=nvs_erase_key(h,key);
  if(cleanup==ESP_OK||cleanup==ESP_ERR_NVS_NOT_FOUND)cleanup=nvs_commit(h);
  nvs_close(h);
 }
 if(cleanup==ESP_OK){
  cleanup=nvs_open(space,NVS_READONLY,&h);
  if(cleanup==ESP_OK){
   const auto read=nvs_get_u32(h,key,&actual);
   cleanup=read==ESP_ERR_NVS_NOT_FOUND?ESP_OK:read==ESP_OK?ESP_FAIL:read;
   nvs_close(h);
  }
 }
 Serial.printf("[SELF-TEST] NVS probe=%s cleanup=%s\n",esp_err_to_name(err),esp_err_to_name(cleanup));
 return err==ESP_OK?cleanup:err;
}
BootHealth::Status results[8]{};
uint32_t adcStartSequence=0;
bool adcOwned=false;
bool dirty=true;
const char* tr(const char* id,const char* en){return Layout::tr(id,en);}
const char* label(unsigned i){
 const char* a[]={tr("Info sistem","System information"),tr("Uji perangkat","Hardware self-test"),tr("Catatan boot","View boot log"),tr("Coba boot normal","Retry normal boot"),tr("Reset pabrik","Factory reset")};return i<sizeof a/sizeof *a?a[i]:"--";
}
const char* status(unsigned s){
 const char* a[]={tr("BELUM DIUJI","NOT TESTED"),tr("BERJALAN","RUNNING"),tr("LULUS","PASS"),tr("PERINGATAN","WARNING"),tr("GAGAL","FAIL"),tr("DILEWATI","SKIPPED")};return s<sizeof a/sizeof *a?a[s]:"--";
}
BootHealth::Status memory(uint32_t caps){
 using namespace BootHealth;
 if(!heap_caps_get_total_size(caps))return Skipped;
 auto* p=static_cast<volatile uint8_t*>(heap_caps_malloc(memoryBytes,caps));
 if(!p){Serial.println("[SELF-TEST] memory allocation failed");return Warning;}
 bool ok=true;
 for(unsigned pass=0;pass<4;++pass){
  for(unsigned i=0;i<memoryBytes;++i)p[i]=uint8_t(i^(i>>8)^(pass==0?0x55:pass==1?0xaa:pass==2?0x00:0xff));
  for(unsigned i=0;i<memoryBytes;++i)if(p[i]!=uint8_t(i^(i>>8)^(pass==0?0x55:pass==1?0xaa:pass==2?0x00:0xff)))ok=false;
 }
 heap_caps_free(const_cast<uint8_t*>(p));
 if(!ok)Serial.println("[SELF-TEST] memory pattern mismatch");
 return ok?Pass:Fail;
}
void begin(){

 BootHealth::report();
 Serial.println("[RECOVERY] D report, T self-test, R retry, V saved incident, P policy tests");
 ::Buttons::fence(millis());
}
void draw(){
 using namespace BootHealth;
 static uint32_t lastDrawAt=0;
 const uint32_t now=millis();
 if(!oledAddr||!dirty||now-lastDrawAt<70)return;
 lastDrawAt=now;
 dirty=false;oled.clearDisplay();oled.setTextSize(1);oled.setTextColor(SSD1306_WHITE);oled.setTextWrap(false);oled.setCursor(0,0);
 oled.println(Identity::firmwareName);
 
 if(!view){oled.println(tr("PEMULIHAN BOOT","BOOT RECOVERY"));oled.printf("%s: %lu\n",tr("Gagal","Failures"),(unsigned long)retained.failures);oled.println(reasonName(esp_reset_reason(),Layout::english));oled.print("> ");oled.println(label(item));oled.println(tr("Atas/Bawah lalu OK","Up/Down then OK"));if(retryError)oled.println(tr("Jurnal: gagal","Journal: failed"));}
 else if(view==1){
   auto m=SystemHealth::read(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
   oled.printf("Boot: %lu\n",(unsigned long)retained.boots);
   oled.println(reasonName(esp_reset_reason(),Layout::english));oled.printf("%s: %lu\n",tr("Gagal","Failures"),(unsigned long)retained.failures);
   oled.printf("%s: %s\n",tr("Tahap","Stage"),trusted?name(previous.stage):"--");
   oled.printf("RAM %u/%u KiB\n",unsigned(m.free/1024),unsigned(m.total/1024));
   auto ps=SystemHealth::read(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
   oled.printf("PSRAM %u/%u KiB\n",unsigned(ps.free/1024),unsigned(ps.total/1024));
   oled.printf("NVS: %s\n",journalError==ESP_OK?"OK":esp_err_to_name(journalError));

 }else if(view==2){
   const char* labels[]={"RAM","PSRAM","OLED","AHT20","BMP280","NVS",tr("Tombol","Buttons"),"SOIL ADC"};
   // Two result pages, switched with Right.
   int from=logStage?4:0;
   for(int i=from;i<(from?8:4);++i){oled.print(labels[i]);oled.print(' ');oled.println(status(results[i]));}
   if(results[6]!=Active)oled.println(tr("Kanan: halaman","Right: page"));
   if(results[6]==Active)oled.println(tr("Tekan semua tombol","Press every button"));
   else if(from&&results[7]!=Untested)oled.println(HardwareDiag::adcStatus());
 }else{
   const auto* saved=verifiedLog();
   oled.println(tr("CATATAN BOOT","BOOT LOG"));
   if(saved){const auto& t=*saved;oled.printf("Boot %lu  %s\n",(unsigned long)t.boots,reasonName(static_cast<esp_reset_reason_t>(t.reset),Layout::english));oled.printf("%d/%d %s\n",logStage+1,StageCount,name(logStage));oled.println(status(t.status[logStage]));oled.printf("%lu ms\n",(unsigned long)t.elapsed[logStage]);}
   else oled.println(tr("Tidak tersedia","Unavailable"));
 }
 if(view&&FactoryReset::phase==FactoryReset::Phase::Idle)oled.println("BACK = HOLD OK");
 if(!sendOLEDFrame())dirty=true;
}
void releaseADC(){if(adcOwned){SoilADC::enabled=false;SoilADC::window={};adcOwned=false;}}
void cancelTests(){
 releaseADC();dirty=true;
 WeatherSampling::endDiagnostic();test=0;
 for(auto& result:results)if(result==BootHealth::Active)result=BootHealth::Warning;
}
void cStart(uint32_t now){
 cancelTests();test=1;seen=0;buttonAt=now;
 for(auto& b:observed)b=false;
 for(auto& result:results)result=BootHealth::Untested;
 dirty=true;::Buttons::fence(now);
}
void requestRetry(){cancelTests();retryError=!BootHealth::retry();dirty=true;}
void tick(int c){
 using namespace BootHealth;
 using B=::Buttons::Action;
 const uint32_t now=millis();
 auto& s=::Buttons::state;
 if(c=='p'||c=='P')Serial.println(bootPolicyRuntimeTests()?"[POLICY TEST] PASS":"[POLICY TEST] FAIL");
 if(c=='d'||c=='D')report();
 if(c=='v'||c=='V'){
   const auto* saved=verifiedLog();
   if(!saved)Serial.println("[BOOT] no verified saved log");
   else{
    Serial.printf("[BOOT] %s boot=%lu reset=%s stage=%s failures=%lu phase=%lu\n",saved==&history?"incident":"checkpoint",(unsigned long)saved->boots,reasonName(static_cast<esp_reset_reason_t>(saved->reset)),name(saved->stage),(unsigned long)saved->failures,(unsigned long)saved->phase);
    for(unsigned i=0;i<StageCount;++i)Serial.printf("[DIAG] %s %s %lu ms\n",name(i),states[saved->status[i]],(unsigned long)saved->elapsed[i]);
   }
 }
 if((c=='r'||c=='R')){requestRetry();draw();return;}
 if(view){
  const int action=s[B::Ok].held?B::Back:-1;
  if(action==B::Back){cancelTests();view=0;dirty=true;::Buttons::fence(now);}
  else if(view==2&&results[6]!=Active&&s[B::Right].pressed){logStage^=1;dirty=true;}
  else if(view==3&&(s[B::Up].pressed||s[B::Down].pressed)){logStage=(logStage+(s[B::Down].pressed?1:StageCount-1))%StageCount;dirty=true;}
 }else{
  if(s[B::Up].pressed||s[B::Down].pressed){item=(item+(s[B::Down].pressed?1:4))%5;dirty=true;}
  if(::Buttons::shortAction(B::Ok,s[B::Ok])){
    if(item==3){requestRetry();draw();return;}
    if(item==4){if(oledAddr)FactoryReset::open();}else view=item+1;
    logStage=0;dirty=true;::Buttons::fence(now);
    if(view==1)report();
    if(view==2)cStart(now);
  }
 }
 if(c=='t'||c=='T'){if(test==0&&results[6]!=Active){view=2;logStage=0;cStart(now);}}
 if(test&&test<=sizeof results/sizeof *results){
  const unsigned i=test-1;
  if(results[i]!=Active){
   results[i]=Active;testAt=now;dirty=true;
   static_assert(SOIL_PIN==1,"Recovery soil ADC mapping");
   if(i==6){buttonAt=now;logStage=1;::Buttons::fence(now);}
   if(i==7){adcOwned=!SoilADC::enabled;SoilADC::init();SoilADC::window={};adcStartSequence=SoilADC::sequence;}
   if(wireReady&&(i==3||i==4))WeatherSampling::beginDiagnostic(i-3,now);
  }else{
   auto result=Active;
   switch(i){
   case 0:result=memory(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);break;
   case 1:result=memory(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);break;
   case 2:result=!wireReady?Skipped:oledCommandOK(oledAddr)?Warning:Fail;break;
   case 3:case 4:{
    if(!wireReady){result=Skipped;break;}
    if(i==3)WeatherSampling::aht(now);else WeatherSampling::barometer(now);
    const int code=WeatherSampling::diagnosticResult[i-3];
    if(code>=0||now-testAt>=1000){
     WeatherSampling::endDiagnostic();
     result=code==0?Pass:code==2?Skipped:Fail;
     Serial.printf("[SELF-TEST] sensor %s (%d)\n",code<0?"TIMEOUT":SensorHealth::fault(code),code);
    }
    break;
   }
   case 6:
    for(unsigned j=0;j<buttonCount;++j){
     const unsigned k=::Buttons::physical[j];
     if(k<sizeof s/sizeof *s&&!observed[j]&&s[k].pressed){observed[j]=true;++seen;}
    }
    if(seen==buttonCount)result=Pass;
    else if(now-buttonAt>=30000)result=Warning;
    break;
   case 7:{
    if(now-testAt>=1000){result=Fail;Serial.println("[SOIL ADC] capture timeout");break;}
    if(uint32_t(SoilADC::sequence-adcStartSequence)<2)break;
    const auto& b=SoilADC::latest;int d=0,w=0;
    const bool cal=Advanced::loadSoilProfile(d,w)&&DiagnosticMath::profile(d,w);
    result=b.invalid?Fail:SoilADC::good(b)&&cal?Pass:Warning;
    Serial.printf("[SOIL ADC] %s avg=%d min=%d max=%d profile=%s last stable uptime ms=%lu\n",HardwareDiag::adcStatus(),b.mean(),b.lo,b.hi,cal?"verified":"unavailable",(unsigned long)SoilADC::lastSuccess);
    break;
   }
   case 5:{const auto err=storageTest();Serial.printf("[SELF-TEST] NVS write/read/delete: %s\n",esp_err_to_name(err));result=err==ESP_OK?Pass:Fail;break;}
   }
   if(result!=Active){
    if(i==7)releaseADC();
    results[i]=result;test=i+1<sizeof results/sizeof *results?test+1:0;dirty=true;
    Serial.printf("[SELF-TEST %u] %s; %lu ms (0/1: 512 B, 2: command only, 3/4: sample, 5: temporary NVS key)\n",i,states[result],(unsigned long)(millis()-testAt));
   }
  }
 }
 draw();
}
}
