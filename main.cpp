#include <Arduino.h>
#include <esp_system.h>
#include <Wire.h>
#include <type_traits>
#include <array>
#include <cstring>
#include <cstddef>
#include <Preferences.h>
#include <nvs.h>
#include <Adafruit_SSD1306.h>
#include "environment.h"
#include "air_metrics_tests.h"
#include "factory_reset.h"
static bool ownsConfigStorage();
#include "storage_health.h"
#include "calculator.h"
#include "serial_line.h"
#include "startup_checks.h"
#include "calibration_journal.h"

// BMP SDI joins GPIO8 through the shared AHT SDA net.
constexpr int SDA_PIN=8, SCL_PIN=9, SOIL_PIN=1;
#include "buttons.h"
constexpr uint8_t AHT=0x38;
constexpr uint32_t LOG_MS=5000;
constexpr int oledWidth=128, oledHeight=64;
constexpr size_t oledFrameBytes=oledWidth*((oledHeight+7)/8);
static_assert(oledFrameBytes==1024,"SSD1306 frame size");
Adafruit_SSD1306 oled(oledWidth,oledHeight,&Wire,-1,100000,100000);
// env-monitor is retained for upgrades. Blob layout versions live in their
// keys; scalar keys retain their original types and meanings.
Preferences prefs;
static TaskHandle_t configOwner=nullptr;
static bool ownsConfigStorage(){
  return configOwner&&xTaskGetCurrentTaskHandle()==configOwner;
}
uint8_t bmpAddr=0, oledAddr=0;
bool bOK=false,aOK=false,sOK=false, nvs=false;
float air=NAN, rh=NAN, bt=NAN, pressure=NAN;
uint32_t logAt;
int adc, page;

template<class T> bool loadConfig(const char* key,T& out){
  // Startup and UI loads are serialized on the Arduino loop task.
  static_assert(std::is_trivially_copyable<T>::value,"NVS blob must be trivially copyable");
  static T candidate;
  if(!ownsConfigStorage()||!nvs||prefs.getType(key)!=PT_BLOB||prefs.getBytesLength(key)!=sizeof(T)||
      prefs.getBytes(key,&candidate,sizeof(T))!=sizeof(T))return false;
  memcpy(&out,&candidate,sizeof(T));
  return true;
}
#include "advanced_tools_port.h"
template<class T> Advanced::SaveStatus saveConfigChecked(const char* key,const T& value){
  static_assert(std::is_trivially_copyable<T>::value,"NVS blob must be trivially copyable");
  // Verify the exact serialized legacy payload, not two C++ objects.
  // Keep the existing key and layout for older firmware. These buffers,
  // like the Preferences handle, are owned exclusively by the loop task.
  static std::array<uint8_t,sizeof(T)> payload, readback;
  if(!ownsConfigStorage()||!nvs||FactoryReset::phase!=FactoryReset::Phase::Idle)return Advanced::SaveStatus::WriteFailed;
  std::memcpy(payload.data(),&value,payload.size());
  using Advanced::SaveStatus;
  if(!StorageHealth::write(FactoryReset::environment,key,payload.data(),payload.size()))return SaveStatus::WriteFailed;
  if(prefs.getType(key)!=PT_BLOB||prefs.getBytesLength(key)!=readback.size()||
     prefs.getBytes(key,readback.data(),readback.size())!=readback.size())return SaveStatus::ReadbackFailed;
  return payload==readback?SaveStatus::Verified:SaveStatus::Mismatch;
}

template<class T> bool saveConfig(const char* key,const T& value){
  return saveConfigChecked(key,value)==Advanced::SaveStatus::Verified;
}
namespace Advanced {
// Keep deployed blob layouts. Compare decoded fields, not object padding.
template<class T, class Decode, class Equal>
static SaveStatus persistRecord(const char* key,const T& payload,Decode decode,Equal equal){
 if(!ownsConfigStorage()||!nvs||FactoryReset::phase!=FactoryReset::Phase::Idle)return SaveStatus::WriteFailed;
 if(!StorageHealth::write(FactoryReset::environment,key,&payload,sizeof payload))return SaveStatus::WriteFailed;
 std::array<uint8_t,sizeof(T)> image{};
 if(prefs.getType(key)!=PT_BLOB||prefs.getBytesLength(key)!=image.size()||
    prefs.getBytes(key,image.data(),image.size())!=image.size())return SaveStatus::ReadbackFailed;
 return equal(decode(image))
  ?SaveStatus::Verified:SaveStatus::Mismatch;
}
// A verified journal is authoritative until both legacy keys are verified.
struct CalibrationResetRecord {
 uint32_t version;
 ConfigRecord advanced;
 std::array<uint8_t,sizeof(Weather::Config)> weather;
};
static_assert(std::is_trivially_copyable_v<CalibrationResetRecord> &&
              sizeof(CalibrationResetRecord)==200 && alignof(CalibrationResetRecord)==4);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(CalibrationResetRecord,version)==0 &&
              offsetof(CalibrationResetRecord,advanced)==4 &&
              offsetof(CalibrationResetRecord,weather)==100);
#pragma GCC diagnostic pop
static constexpr char resetKey[]="advCalReset1";
static bool decodeWeather(const std::array<uint8_t,sizeof(Weather::Config)>&,Weather::Config&);
static CalibrationJournal::Presence resetPresence(){
 using namespace CalibrationJournal;
 if(!ownsConfigStorage()||!nvs)return Presence::Fault;
 nvs_handle_t handle;
 if(nvs_open(FactoryReset::environment,NVS_READONLY,&handle)!=ESP_OK)return Presence::Fault;
 size_t size=0;
 const auto status=nvs_get_blob(handle,resetKey,nullptr,&size);
 nvs_close(handle);
 return classifyPresence(status==ESP_ERR_NVS_NOT_FOUND,status==ESP_OK,
                         size==sizeof(CalibrationResetRecord));
}
// An unreadable journal is not equivalent to an absent journal.
static bool resetPending(){return !CalibrationJournal::allowsLegacy(resetPresence());}
static constexpr bool clearedWeatherCalibration(const Weather::Config& w){
 for(const auto& cal:w.cal)
  if(cal.two||cal.offset!=0||cal.x1!=0||cal.x2!=0||cal.y1!=0||cal.y2!=0)return false;
 return true;
}
static_assert(clearedWeatherCalibration(Weather::Config{}));
static_assert([]{Weather::Config w{};w.cal[2].offset=1;return !clearedWeatherCalibration(w);}());
bool calibrationResetBlocksLegacy(){return resetPending();}
static bool readReset(CalibrationResetRecord& r,Config& a,Weather::Config& w){
 Config candidate{};
 Weather::Config weather{};
 if(!loadConfig(resetKey,r)||r.version!=1||!checkedRecord(r.advanced,candidate)||
    candidate.dry||candidate.wet||!decodeWeather(r.weather,weather)||!clearedWeatherCalibration(weather))return false;
 a=candidate;w=weather;return true;
}
bool loadResetAdvanced(Config& out){
 if(resetPresence()!=CalibrationJournal::Presence::Present)return false;
 CalibrationResetRecord r{};Weather::Config w{};return readReset(r,out,w);
}
bool hasCalibrationReset(){Config validated{};return loadResetAdvanced(validated);}
bool loadCurrentConfig(Config& out){
 const auto presence=resetPresence();
 if(presence==CalibrationJournal::Presence::Present){
  CalibrationResetRecord r{};Weather::Config w{};return readReset(r,out,w);
 }
 if(!CalibrationJournal::allowsLegacy(presence))return false;
 ConfigRecord r{};return loadConfig(configKey,r)&&checkedRecord(r,out);
}
static bool finishReset();
SaveStatus saveAdvancedRecord(const ConfigRecord& record){
 Config expected{};
 if(!checkedRecord(record,expected))return SaveStatus::InvalidRecord;
 if(!finishReset())return SaveStatus::WriteFailed;
 ConfigRecord payload{};
 payload.version=record.version;payload.settings=record.settings;payload.soil=record.soil;
 return persistRecord(configKey,payload,[](const auto& image){
  ConfigRecord r{};std::memcpy(&r,image.data(),sizeof r);return r;
 },[&](const ConfigRecord& r){Config actual{};return checkedRecord(r,actual)&&sameConfig(expected,actual);});
}
static bool decodeWeather(const Weather::ConfigImage& image,Weather::Config& out){
 using Weather::Config;
 if(!Weather::validBoolBytes(image))return false;
 Config candidate{};std::memcpy(&candidate,image.data(),sizeof candidate);
 if(!Weather::validConfig(candidate))return false;
 out=candidate;return true;
}
bool loadWeatherRecord(Weather::Config& out){
 const auto presence=resetPresence();
 if(presence==CalibrationJournal::Presence::Present){CalibrationResetRecord r{};Config a{};return readReset(r,a,out);}
 if(!CalibrationJournal::allowsLegacy(presence))return false;
 std::array<uint8_t,sizeof(Weather::Config)> image{};
 return loadConfig(weatherKey,image)&&decodeWeather(image,out);
}
SaveStatus saveWeatherRecord(const Weather::Config& record){
 if(!Weather::validConfig(record))return SaveStatus::InvalidRecord;
 if(!finishReset())return SaveStatus::WriteFailed;
 Weather::Config payload{};payload=record;
 return persistRecord(weatherKey,payload,[](const auto& image){return image;},[&](const auto& image){
  Weather::Config actual{};return decodeWeather(image,actual)&&Weather::sameConfig(record,actual);
 });
}
static bool finishReset(){
 if(!ownsConfigStorage()||!nvs)return false;
 const auto presence=resetPresence();
 if(presence==CalibrationJournal::Presence::Absent)return true;
 if(presence!=CalibrationJournal::Presence::Present)return false;
 if(FactoryReset::phase!=FactoryReset::Phase::Idle)return false;
 CalibrationResetRecord r{};Config a{};Weather::Config w{};
 return CalibrationJournal::replay(
  [&]{return readReset(r,a,w);},
  [&]{
   ConfigRecord current{};Config decoded{};
   return (loadConfig(configKey,current)&&checkedRecord(current,decoded)&&sameConfig(a,decoded))||
          saveConfig(configKey,r.advanced);
  },
  [&]{
   decltype(r.weather) weather{};Weather::Config actual{};
   return (loadConfig(weatherKey,weather)&&decodeWeather(weather,actual)&&Weather::sameConfig(w,actual))||
          saveConfig(weatherKey,r.weather);
  },
  [&]{return prefs.remove(resetKey)&&resetPresence()==CalibrationJournal::Presence::Absent;});
}
SaveStatus saveCalibrationReset(const Config& a,const Weather::Config& w){
 if(a.dry||a.wet||!validConfig(a)||!Weather::validConfig(w)||!clearedWeatherCalibration(w))return SaveStatus::InvalidRecord;
 if(!finishReset())return SaveStatus::WriteFailed;
 CalibrationResetRecord r{1,{1,a,encode(0,0)}, {}};
 Config decoded{};
 if(!checkedRecord(r.advanced,decoded)||!sameConfig(a,decoded))return SaveStatus::InvalidRecord;
 std::memcpy(r.weather.data(),&w,sizeof w);
 // Commit point: both configurations become authoritative in one NVS key.
 return saveConfigChecked(resetKey,r);
}

}

#include "buzzer.h"
#include "soil_adc.h"
#include "hardware_diag.h"
#include "rfid.h"
constexpr int usedPins[]={SOIL_PIN,RFID::RST_PIN,RFID::SS_PIN,BTN4_PIN,BTN6_PIN,SDA_PIN,SCL_PIN,BTN1_PIN,BTN2_PIN,BTN3_PIN,RFID::MOSI_PIN,RFID::SCK_PIN,RFID::MISO_PIN,BUZZER_PIN};
constexpr bool uniquePins(unsigned i=0,unsigned j=1){
  return i>=sizeof(usedPins)/sizeof(*usedPins)?true:
    j>=sizeof(usedPins)/sizeof(*usedPins)?uniquePins(i+1,i+2):
    usedPins[i]!=usedPins[j]&&uniquePins(i,j+1);
}
static_assert(uniquePins(),"GPIO allocation conflict");
constexpr bool avoidsGPIO6(unsigned i=0){
  return i==sizeof(usedPins)/sizeof(*usedPins)||
    (usedPins[i]!=6&&avoidsGPIO6(i+1));
}
static_assert(avoidsGPIO6(),"GPIO 6 must not be used");
constexpr bool usableExternalPin(int pin){
  // DevKitC-1 v1.1 N16R8: GPIO38 drives RGB; the 22–38 block
  // conservatively excludes unavailable and flash/PSRAM pins as well.
  return pin>=1&&pin<=48&&!(pin>=19&&pin<=20)&&!(pin>=22&&pin<=38)&&
         pin!=3&&!(pin>=43&&pin<=46);
}
static_assert(!usableExternalPin(38)&&!usableExternalPin(35)&&
              !usableExternalPin(19)&&!usableExternalPin(20)&&
              !usableExternalPin(43)&&!usableExternalPin(44)&&
              !usableExternalPin(0)&&!usableExternalPin(3)&&
              !usableExternalPin(45)&&!usableExternalPin(46),
              "Board-reserved GPIO must remain excluded");
constexpr bool usableExternalPins(){
  for(int pin:usedPins)if(!usableExternalPin(pin))return false;
  return true;
}
static_assert(usableExternalPins(),"Unsafe board GPIO assignment");
static_assert(SOIL_PIN>=1&&SOIL_PIN<=10,"Soil requires ADC1");
#include "sensor_health.h"
static bool i2cLinesReleased();
static bool sendOLEDFrame();
static uint32_t oledSentSequence=0;
static bool oledPacket(uint8_t control,const uint8_t* bytes,size_t count);
int probeI2C(uint8_t addr);
#include "ui.h"
#include "weather_sampling.h"
bool wireReady=false;
static bool i2cLinesReleased(){
  return wireReady&&digitalRead(SDA_PIN)==HIGH&&digitalRead(SCL_PIN)==HIGH;
}
// ACK and frame transmission are independent evidence, reset together
// only when the controller has been initialized again.
static StartupChecks::OledProbe oledFrameHealth, oledProbe;
static uint32_t oledProbeAt=0;
static bool oledAwaitingFirstFrame=true;
static void markOLEDOffline(){
  oledAddr=0;
  oledFrameDirty=true;
  oledAwaitingFirstFrame=true;
  oledProbeAt=millis();
}
static constexpr size_t oledPacketBytes=32; // Includes the control byte.
#ifdef I2C_BUFFER_LENGTH
static_assert(oledPacketBytes<=I2C_BUFFER_LENGTH,"OLED packet exceeds Wire default buffer");
#endif
// Check each transaction so an interrupted frame is never cached as sent.
static bool oledPacket(uint8_t control,const uint8_t* bytes,size_t count){
  if(!bytes||!count||count>=oledPacketBytes)return false;
  if((oledAddr!=0x3C&&oledAddr!=0x3D)||!i2cLinesReleased())return false;
  Wire.beginTransmission(oledAddr);
  const bool header=Wire.write(control)==1;
  const bool payload=Wire.write(bytes,count)==count;
  return Wire.endTransmission()==0&&header&&payload;
}
static bool sendOLEDFrame(){
  if(!oledAddr)return false;
  const uint8_t* const frame=oled.getBuffer();
  const uint8_t window[]={0x20,0x00,0x21,0,oledWidth-1,0x22,0,(oledHeight-1)/8};
  bool sent=frame&&oledPacket(0x00,window,sizeof window);
  constexpr size_t chunk=oledPacketBytes-1;
  for(size_t offset=0;sent&&offset<oledFrameBytes;offset+=chunk){
    const size_t remaining=oledFrameBytes-offset;
    sent=oledPacket(0x40,frame+offset,remaining<chunk?remaining:chunk);
  }
  oledFrameDirty=!sent;
  if(sent)++oledSentSequence;
  if(sent&&oledAwaitingFirstFrame){
    oledAwaitingFirstFrame=false;
    Serial.println("[OLED] First full frame transmitted; visible output unverified");
  }
  if(oledFrameHealth.record(sent)){
    markOLEDOffline();
    Serial.println("[OLED] Repeated frame transfer failures; driver retry scheduled");
  }
  return sent; // Transport confirmed, not physical output.
}
int probeI2C(uint8_t addr){
  if(!i2cLinesReleased())return -1;
  Wire.beginTransmission(addr);
  return Wire.endTransmission();
}
bool ping(uint8_t addr){return wireReady&&probeI2C(addr)==0;}
// Send SSD1306 NOP as a command transaction with a checked Wire result.
bool oledCommandOK(uint8_t addr){
  if(!i2cLinesReleased()||(addr!=0x3C&&addr!=0x3D))return false;
  Wire.beginTransmission(addr);
  const bool controlQueued=Wire.write(uint8_t(0x00))==1;
  const bool nopQueued=Wire.write(uint8_t(0xe3))==1;
  const int result=Wire.endTransmission();
  return controlQueued&&nopQueued&&result==0;
}
void initOLED(){
  oledAddr=0;
  oledAwaitingFirstFrame=true;
  oledFrameDirty=true;
  for(uint8_t addr:{0x3C,0x3D})if(ping(addr)&&oled.begin(SSD1306_SWITCHCAPVCC,addr,false,false)&&oledCommandOK(addr)){oledAddr=addr;oledProbe.record(true);oledFrameHealth.record(true);oledFrameDirty=true;break;}
}
void readSoil(uint32_t now){
  using Result=Soil::SampleResult;
  const auto sample=Soil::sample(SoilADC::latest,now);
  const auto result=sample.result;
  sOK=false;
  switch(result){
    case Result::Accepted:
      adc=sample.raw;
      Weather::soilADC=sample.raw;Weather::soilIndex=sample.moisture;
      sOK=true;SensorHealth::record(2,now,0);return;
    case Result::Invalid:SensorHealth::record(2,now,SensorHealth::BadData);return;
    case Result::Rail:SensorHealth::record(2,now,SensorHealth::Rail);return;
    case Result::Unstable:SensorHealth::record(2,now,SensorHealth::UnstableADC);return;
    case Result::Jump:SensorHealth::record(2,now,SensorHealth::Spike);return;
  }
}
float altitude(){return bOK?Weather::height:NAN;}
const char* status(bool ok){return ok?"OK":"ERR";}
void applyOLEDContrast(){Settings::setDisplayBrightness(Settings::activeContrast());}
void updateSerial(){
  if(aOK)Serial.printf("AHT20: %.2f C %.2f %%RH\n",air,rh);
  if(bOK)Serial.printf("BMP280: %.2f hPa %.2f m\n",pressure,altitude());
  if(calc.error)Serial.printf("Error kalkulator: %s\n",calc.error);
  Serial.printf("Status AHT20=%s BMP280=%s OLED=%s ADC=%s\n",SensorHealth::labels[SensorHealth::sensors[0].display(millis())],SensorHealth::labels[SensorHealth::sensors[1].display(millis())],!oledAddr?"OFFLINE":oledProbe.failures?"PROBE FAILED":oledFrameDirty?"FRAME PENDING":"FRAME SENT / PIXELS UNVERIFIED",SensorHealth::labels[SensorHealth::sensors[2].display(millis())]);
}
#include "boot_health.h"
constexpr uint32_t BOOT_SCREEN_MS=2000;
enum class Startup { SystemInit, BootScreen, MainMenu };
Startup startup=Startup::SystemInit;
uint32_t bootAt=0;
#include "boot_recovery.h"
void setup(){
  configOwner=xTaskGetCurrentTaskHandle();
  using namespace BootHealth;
  Buzzer::buzzerInit();
  Serial.begin(115200);
  start();
  if(bootPolicyRuntimeTests())Serial.println("[BOOT] runtime policy vectors PASS");
  else{Serial.println("[BOOT] runtime policy vectors FAIL");safe=true;}
  step(Base);done(Pass,"reset reason captured");
  step(BootHealth::Buttons);
  ::Buttons::buttonsInit();done(Warning,"GPIO configured; physical events not tested");
  // A repeated failure in the display path must not trap recovery itself.
  const bool bypassBus=safe&&trusted&&(previous.stage==Bus||previous.stage==Display||previous.stage==Menu||previous.phase==Recovering);
  if(!bypassBus){
    for(unsigned attempt=0;attempt<=mandatoryRetries;++attempt){
      if(!wireReady){
        step(Bus);wireReady=Wire.begin(SDA_PIN,SCL_PIN,100000);
        if(wireReady)Wire.setTimeOut(20);
        done(wireReady?Pass:Fail,wireReady?"controller configured; device checked separately":"Wire.begin failed");
      }
      if(!wireReady)continue;
      step(Display);initOLED();
      done(oledAddr?Warning:Fail,oledAddr?"begin succeeded and NOP acknowledged; visual output unverified":"no ACK or begin failed");
      if(oledAddr)break;
    }
  }
  if(safe||!wireReady||!oledAddr){
    BootHealth::enterRecovery();
    // Read only the UI language; do not open normal settings for writing.
    ::Preferences language;
    if(language.begin(FactoryReset::environment,true)){
      Layout::english=language.getUChar("uiEnglish",0)==1;language.end();
    }
    BootRecovery::begin();return;
  }
  bootAt=millis();
  ::Buttons::discardStartupPresses(bootAt);
  BootSplash::begin(bootAt);
}
// One line-oriented Serial reader for every operating mode.
int serialCommand(){
  static SerialLine reader;
  for(unsigned budget=0;budget<32&&Serial.available();++budget){
    const int command=reader.feed(Serial.read());
    if(command>=0)return command;
  }
  return -1;
}
// All target-namespace transactions are synchronous on this loop; the
// calculator task computes only. Drain its result before entering erase.
namespace FactoryReset { bool storageReady(){return ownsConfigStorage()&&!calc.busy();} }

// Shared transport maintenance; never restores settings in Recovery or reset.
static bool serviceOLED(uint32_t displayNow,bool restoreContrast){
  const bool wasOffline=!oledAddr;
  // Probe occasionally; an ACK is not proof that the panel draws pixels.
  const uint32_t probePeriod=oledProbe.failures&&oledAddr?500:LOG_MS;
  if(wireReady&&displayNow-oledProbeAt>=probePeriod){
    oledProbeAt=displayNow;
    // At idle both open-drain lines should be high. Defer display retries
    // on a held bus rather than resetting Wire underneath the sensors.
    const bool linesReleased=i2cLinesReleased();
    if(oledAddr){
      const int error=linesReleased?probeI2C(oledAddr):-1;
      if(error)Serial.printf("[OLED] Probe failed (%d; -1 = bus held low)\n",error);
      if(oledProbe.record(error==0))markOLEDOffline();
    }else if(linesReleased){
      initOLED();
      if(oledAddr){if(restoreContrast)applyOLEDContrast();Serial.println("[OLED] Driver restarted; NOP acknowledged; visual output unverified");}
    }
  }
  return wasOffline&&oledAddr; // Driver initialized only; caller must redraw.
}

void loop(){
  SystemHealth::LoopProbe loopProbe(!BootHealth::safe&&startup==Startup::MainMenu&&
                                   FactoryReset::phase==FactoryReset::Phase::Idle);
  Buzzer::buzzerUpdate(millis());
  const int command=serialCommand();
  Buttons::buttonsUpdate(millis());
  if(FactoryReset::phase!=FactoryReset::Phase::Idle){
    if(command>=0)Serial.println("[SERIAL] Unavailable during Factory Reset");
    using namespace FactoryReset;
    const uint32_t now=millis();
    const auto& keys=Buttons::state;
    Buzzer::buzzerOff();
    static StartupChecks::ResetViewStamp resetView;
    const bool ok=Buttons::shortAction(Buttons::Ok,keys[Buttons::Ok]);
    if((Buttons::shortAction(Buttons::Left,keys[Buttons::Left])||keys[Buttons::Ok].held||(phase==Phase::Armed&&ok&&!Settings::resetEraseSelected))&&cancel()){
      resetView.valid=false;
      oledFrameDirty=true;
      Settings::screen=-1;
      BootRecovery::dirty=true;
      Buttons::fence(now);return;
    }
    const bool restarted=serviceOLED(now,false);
    const bool erase=Settings::resetEraseSelected;
    const auto inputPhase=phase;
    const bool currentView=resetView.matches(session(),oledSentSequence,unsigned(phase),erase);
    if(!currentView||restarted)resetView.valid=false;
    if(StartupChecks::resetDisplayReady(oledAddr,oledProbe.failures,oledFrameDirty,resetView.valid)){
      if(phase==Phase::Selected&&ok){Settings::resetEraseSelected=false;arm(now);Buttons::fence(now);}
      else if(phase==Phase::Armed){
        if(keys[Buttons::Up].pressed)Settings::resetEraseSelected=false;
        if(keys[Buttons::Down].pressed)Settings::resetEraseSelected=true;
        if(ok&&erase&&Settings::resetEraseSelected)request();
      }
      else if(phase==Phase::Failed&&ok)retry();
    }
    Advanced::cancelTests();
    Advanced::resetCalibrationSession();
    if(phase==Phase::WaitingForWorkers){calc.update();}
    update(now);
    if(phase!=inputPhase||erase!=Settings::resetEraseSelected)resetView.valid=false;
    static uint32_t resetFrameAt=0;
    const uint32_t frameNow=millis();
    if(restarted||phase!=inputPhase||erase!=Settings::resetEraseSelected||frameNow-resetFrameAt>=70){
      resetFrameAt=frameNow;
      updateOLED(frameNow);
      resetView={bool(oledAddr&&!oledProbe.failures&&!oledFrameDirty),
                 session(),oledSentSequence,unsigned(phase),Settings::resetEraseSelected};
    }
    yield();return;
  }
  const uint32_t soilNow=millis();
  // Recovery explicitly enables ADC only when its diagnostic requests it.
  if(SoilADC::enabled)SoilADC::tick(soilNow);
  if(BootHealth::safe){
    Buzzer::setSilent(true);
    if(serviceOLED(millis(),false))BootRecovery::dirty=true;
    BootRecovery::tick(command);yield();return;
  }
  if(command=='b'||command=='B')Buttons::toggleLogging();
  const bool ready=startup==Startup::MainMenu;
  if(ready)HardwareDiag::tick(soilNow);
  if(command=='H'||command=='h'){
    if(!ready)Serial.println("[HARDWARE DIAG] NOT TESTED: startup in progress");
    else Serial.println(HardwareDiag::diagnosticTests()?"[HARDWARE DIAG FIXTURES] PASS (no physical test)":"[HARDWARE DIAG FIXTURES] FAIL");
  }
  if(command=='J'||command=='j'){
    if(menu&&startup==Startup::MainMenu)Chess::engineTests();
    else Serial.println("[CHESS] Run J from the main menu only");
  }
  if(command=='V'||command=='v')Serial.println(Advanced::numericTests()?"[ENVIRONMENT MATH] PASS":"[ENVIRONMENT MATH] FAIL");
  if(command=='V'||command=='v')Serial.println(airMetricsTests()?"[AIR METRICS] PASS":"[AIR METRICS] FAIL");
  if(command=='K'||command=='k'){
    if(startup!=Startup::MainMenu||!menu||!oledAddr)
      Serial.println("[GAME GFX] NOT TESTED: launcher and OLED required");
    else Serial.println(GameGfx::framebufferTests()?"[GAME GFX] PASS":"[GAME GFX] FAIL");
  }
  if((command=='M'||command=='m')&&startup!=Startup::MainMenu)
    Serial.println("[CALC] NOT TESTED: startup in progress");
  if(command=='G'||command=='g'){
    if(!ready)Serial.println("[ENGINEERING] NOT TESTED: startup in progress");
    else Serial.println(Engineering::runtimeTests()?"[ENGINEERING] PASS":"[ENGINEERING] FAIL");
  }
  if(command=='E'||command=='e'){
    volatile double zero=0;
    const auto nan=ElectronicsMath::ohm(0,NAN,1);
    const auto inf=ElectronicsMath::led(INFINITY,2,.01,1);
    const bool passed=ElectronicsMath::fixtures()&&nan.status==ElectronicsMath::Status::InvalidInput&&
      inf.status==ElectronicsMath::Status::InvalidInput&&ElectronicsMath::ohm(0,5,zero).status==ElectronicsMath::Status::DivisionByZero;
    Serial.println(passed?"[ELECTRONICS] PASS":"[ELECTRONICS] FAIL");
  }
  if(command>=0&&command!='B'&&command!='b'&&command!='V'&&command!='v'&&command!='G'&&command!='g'&&command!='E'&&command!='e'&&command!='M'&&command!='m'&&command!='J'&&command!='j'&&command!='H'&&command!='h'&&command!='K'&&command!='k')Serial.println("[SERIAL] Recovery commands require Recovery Mode");
  if(!ready)BootSplash::tick(millis());
  if(startup==Startup::SystemInit){
    using namespace BootHealth;
    static unsigned i=0;
    struct Job {Stage stage;void(*run)();};
    static const Job jobs[]={
      {BootHealth::Preferences,[]{nvs=prefs.begin(FactoryReset::environment,false);Serial.println(nvs?"[NVS] READY":"[NVS] UNAVAILABLE");}},
      {ADC, SoilADC::init},
      {BootHealth::Weather,::Weather::weatherStationInit},{BootHealth::Soil,::Soil::init},{Archive,Advanced::init},
      {Advisor,PlantIntel::init},{Plant,PlantEngine::init},{Comfort,[]{Wellbeing::init();Intelligence::init();Management::init();}},
      {BootHealth::Settings,::Settings::settingsInit},{BootHealth::Calculator,[]{calc.init();}},
      {Storage,[]{RFID::rfidDataInit();
        RFID::rfidHardwareInit();
        if(RFID::version)RFID::reader.PCD_AntennaOff();
        StorageHealth::refresh(millis());}}
    };
    if(!StartupChecks::jobIndexValid(i,sizeof jobs/sizeof *jobs)){
      Serial.printf("[BOOT] Invalid startup job index: %u\n",i);
      BootHealth::enterRecovery();BootRecovery::begin();return;
    }
    const auto& job=jobs[i];
    static bool started=false;
    static uint32_t startedAt=0;
    static uint32_t adcBaseline=0;
    if(!started){if(job.stage==ADC)adcBaseline=SoilADC::sequence;started=true;startedAt=millis();step(job.stage);job.run();}
    const bool newADC=job.stage==ADC&&SoilADC::complete&&StartupChecks::adcBatchInTime(
      adcBaseline,SoilADC::sequence,startedAt,SoilADC::latest.startedAt,SoilADC::at);
    if(job.stage==ADC&&!newADC&&millis()-startedAt<1000){yield();return;}
    started=false;++i;
    if(job.stage==BootHealth::Preferences){
      if(!nvs){
        done(Fail,"configuration unavailable; calibration journal cannot be checked");
        BootHealth::enterRecovery();BootRecovery::begin();return;
      }
      if(!Advanced::finishReset()){
        done(Fail,"calibration journal unavailable, invalid or replay incomplete; normal startup blocked");
        BootHealth::enterRecovery();BootRecovery::begin();return;
      }
      ::Settings::restore();
      applyOLEDContrast();
      done(Warning,"namespace opened; calibration journal checked");
    }
    else if(job.stage==ADC)done(!newADC||SoilADC::latest.invalid?Fail:Warning,newADC?SoilADC::quality(SoilADC::latest,SoilADC::tolerance):"ADC capture timed out");
    else if(job.stage==Plant)done(PlantEngine::ready?Pass:Warning,PlantEngine::ready?"plant store committed and verified":"plant storage not ready");
    else if(job.stage==Storage){
      Serial.printf("[BOOT] RC522 %s (SPI version only, no card access)\n",RFID::version==0x90||RFID::version==0x91||RFID::version==0x92||RFID::version==0x88?"recognized ID":RFID::version?"unrecognized ID":"no valid reply; absent or SPI fault");
      done(StorageHealth::status==ESP_OK?Warning:Fail,"NVS statistics; optional RC522 result on Serial");
    }
    else done();
    if(i==sizeof jobs/sizeof *jobs){
      bootAt=millis();WeatherSampling::aNext=WeatherSampling::bNext=bootAt;
      startup=Startup::BootScreen;
    }
    yield();return;
  }
  if(startup==Startup::BootScreen){
    const uint32_t sampleAt=millis();
    if(sampleAt-bootAt<BOOT_SCREEN_MS){
      WeatherSampling::aht(sampleAt);WeatherSampling::barometer(millis());yield();return;
    }
    const bool a=SensorHealth::sensors[0].fresh(), b=SensorHealth::sensors[1].fresh();
    Serial.printf("[BOOT] AHT20=%s BMP280=%s\n",a?"fresh validated sample":SensorHealth::fault(SensorHealth::sensors[0].error),b?"fresh validated sample":SensorHealth::fault(SensorHealth::sensors[1].error));
    menu=true;
    page=mode=0;
    const uint32_t now=millis();
    TimeTools::timerInit(now);
    WeatherSampling::aNext=now+100;
    WeatherSampling::bNext=now+650;
    logAt=now;
    BootHealth::step(BootHealth::Menu);
    oledFrameDirty=true; // The splash is not evidence of a transmitted menu.
    updateOLED(now);
    const bool displayResponds=oledCommandOK(oledAddr);
    BootHealth::done(displayResponds&&!oledFrameDirty?BootHealth::Warning:BootHealth::Fail,displayResponds?(oledFrameDirty?"NOP acknowledged; frame transfer unconfirmed":"frame transmitted and NOP acknowledged; visible output unverified"):"OLED stopped responding");
    Buttons::discardStartupPresses(millis());
    startup=Startup::MainMenu;
    if(!BootHealth::ready()){
      if(!displayResponds)markOLEDOffline();
      BootHealth::enterRecovery();BootRecovery::begin();return;
    }
    Serial.println("[BOOT] MAIN_MENU");
    return;
  }
  calc.update();
  if(command=='M'||command=='m'){
    if(calc.busy())Serial.println("[CALC] NOT TESTED: worker busy");
    else calc.run(true);
  }
  uint32_t now=millis();TimeTools::timerUpdate(now);TimeTools::stopwatchUpdate(now);
  const bool wasRFID=!menu&&page==11;
  handleButtons(now);
  const bool reset=FactoryReset::phase!=FactoryReset::Phase::Idle;
  const bool onRFID=!menu&&page==11;
  if(wasRFID&&(!onRFID||reset))RFID::leave();
  if(reset){Buzzer::buzzerOff();Buttons::fence(millis());return;}
  Settings::settingsUpdate(now);
  if(onRFID)RFID::rfidUpdate(now);
  static SoilADC::Consumer soilConsumer;
  if(SoilADC::enabled){
    const uint32_t sampledNow=millis();
    const auto delivery=soilConsumer.poll(sampledNow,SoilADC::enabledAt,SoilADC::complete,
      SoilADC::sequence,SoilADC::latest.startedAt,SoilADC::at);
    if(delivery==SoilADC::Delivery::Fresh)readSoil(SoilADC::at);
    else if(delivery==SoilADC::Delivery::Stale||delivery==SoilADC::Delivery::Timeout){
      sOK=false;Soil::suspect=-1;
      SensorHealth::record(2,sampledNow,delivery==SoilADC::Delivery::Stale?
        SensorHealth::ADCStale:SensorHealth::ADCTimeout);
    }
  }
  if(wireReady){WeatherSampling::aht(millis());WeatherSampling::barometer(millis());}
  tickNavigationGame();
  StorageMonitor::tick(millis());
  StorageHealth::tick(millis());
  tickNavigationStorage(millis());
  Advanced::tick(millis());
  PlantIntel::tick(millis());
  PlantEngine::tick(millis());
  SystemHealth::tick(millis());
  Wellbeing::tick(millis());
  Intelligence::tick(millis());
  Management::tick();
  EngineeringUpgrade::tick();
  Advanced::capture(millis());
  Advanced::testTick(millis());
  Advanced::validateCalibrationUI();
  Weather::weatherHistoryUpdate(millis());
  const uint32_t logNow=millis();
  if(logNow-logAt>=LOG_MS){logAt=logNow;updateSerial();}
  const uint32_t displayNow=millis();
  static uint32_t frameAt=0;
  const uint32_t framePeriod=!menu&&page==TimeTools::stopwatchPage?100:70;
  const bool restarted=serviceOLED(displayNow,true);
  const uint32_t frameNow=millis();
  if(restarted||frameNow-frameAt>=framePeriod){
    frameAt=frameNow;
    updateOLED(frameNow);
  }
  yield();
}