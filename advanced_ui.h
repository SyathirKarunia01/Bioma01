#pragma once
#include "env_advanced.h"
#include "Advanced.h"
namespace Advanced {
inline int app=-1,choice=0,view=-1,cursor=0;
inline bool editing=false, offsetConfirm=false;
inline float draft=NAN, draftOriginal=NAN;
inline int draftField=-1, draftApp=-1, draftView=-1;
enum class ResetStage : uint8_t { Ready, Confirm, Saved };
inline ResetStage resetStage=ResetStage::Ready;
inline constexpr const char* titles[]={"ENV ANALYTICS","PLANT ANALYZER","SMART ALERT SYSTEM","CALIBRATION WIZARD","SYSTEM SELF-TEST"};
inline constexpr const char* labels[5][10]={
 {"ANALYTICS OVERVIEW","TEMPERATURE GRAPH","HUMIDITY GRAPH","PRESSURE GRAPH","SOIL GRAPH","STATISTICS","TREND ANALYSIS","ARCHIVE INTERVAL"},
 {"ENVIRONMENT STATUS","VPD MONITOR","TEMPERATURE","HUMIDITY","SOIL STATUS","TARGET CONFIG","RECOMMENDATIONS"},
 {"ALERT OVERVIEW","ALERT THRESHOLDS","ALERT STATUS","ALERT HISTORY","ALERT CONFIG"},
 {"SOIL CALIBRATION","PRESSURE CAL","TEMPERATURE CAL","HUMIDITY CAL","CALIBRATION REVIEW","RESTORE DEFAULTS"},
 {"RUN FULL TEST","OLED TEST","I2C DIAGNOSTICS","SENSOR TEST","GPIO TEST","BUZZER TEST","MEMORY TEST","TEST REPORT","STORAGE TEST"}};
inline constexpr int counts[]={8,7,5,6,9};
inline constexpr const char* targets[]={"TEMP MIN","TEMP MAX","RH MIN","RH MAX","VPD MIN","VPD MAX","SOIL MIN","SOIL MAX"};
inline constexpr const char* limits[]={"TEMP LOW","TEMP HIGH","RH LOW","RH HIGH","SOIL DRY","SOIL WET","PRESSURE LOW hPa","PRESSURE HIGH hPa"};
inline constexpr int appCount=sizeof counts/sizeof *counts;
static_assert(appCount==sizeof labels/sizeof *labels && appCount==sizeof titles/sizeof *titles);
constexpr bool validMenus(){
 for(int a=0;a<appCount;++a){
  if(counts[a]<1||counts[a]>int(sizeof labels[a]/sizeof *labels[a]))return false;
  for(int i=0;i<counts[a];++i)if(!labels[a][i])return false;
 }
 return true;
}
static_assert(validMenus());
inline bool validPage(){return app>=0&&app<appCount&&view>=-1&&view<counts[app];}
inline void resetEditor(){editing=false;draft=draftOriginal=NAN;draftField=draftApp=draftView=-1;feedback="";}
inline void leaveCalibration(){offsetConfirm=false;resetCalibrationSession();resetStage=ResetStage::Ready;}
inline void open(int a){if(a<0||a>=appCount)return;if(app==4&&diagnosticsBusy())cancelTests();leaveCalibration();app=a;choice=0;view=-1;cursor=0;resetEditor();}
inline bool configuring(){return (app==0&&view==7)||(app==1&&view==5)||(app==2&&(view==1||view==4));}
inline int configCount(){return !configuring()?0:app==0?1:app==1?int(sizeof targets/sizeof *targets):view==1?int(sizeof limits/sizeof *limits):2;}
inline const char* configName(int cursor=Advanced::cursor){if(cursor<0||cursor>=configCount())return "";return app==0?"INTERVAL (SECONDS)":app==1?targets[cursor]:view==1?limits[cursor]:cursor?"TIMEOUT (SECONDS)":"HYSTERESIS";}
inline float* bound(Config& c,int cursor=Advanced::cursor){if(cursor<0||cursor>=configCount()||app==0||(app==2&&view!=1))return nullptr;if(app==2)return alertEndpoint(c,cursor);Range& r=c.target[cursor/2];return cursor%2?&r.high:&r.low;}
inline float configValue(int cursor=Advanced::cursor){if(cursor<0||cursor>=configCount())return NAN;if(app==0)return cfg.interval;if(app==2&&view==4)return cursor?cfg.timeout:cfg.hysteresis;const auto* v=bound(cfg,cursor);return v?*v:NAN;}
static_assert(sizeof targets/sizeof *targets==2*sizeof targetBounds/sizeof(Range));
static_assert(sizeof limits/sizeof *limits==alertFieldCount);
inline Range editBounds(){
 if(cursor<0||cursor>=configCount())return {NAN,NAN};
 if(app==0)return secondsBounds;
 if(app==2&&view==4)return cursor?secondsBounds:hysteresisBounds;
 return app==1?targetBounds[cursor/2]:alertEditBounds(cursor);
}
constexpr bool optionalConfigField(int application,int page,int field,int count){
 if(field<0||field>=count)return false;
 return application==1&&page==5?optionalTargetEndpoint(field/2):
        application==2&&page==1&&optionalLimitEndpoint(field/2);
}
static_assert(optionalConfigField(1,5,7,8)&&optionalConfigField(2,1,7,8)&&
 !optionalConfigField(0,7,0,1)&&!optionalConfigField(2,4,1,2)&&
 !optionalConfigField(2,4,0,2)&&!optionalConfigField(2,1,-1,8)&&!optionalConfigField(2,1,8,8));
inline bool optionalField(int field=Advanced::cursor){return optionalConfigField(app,view,field,configCount());}
inline bool draftMatchesContext(){
 return editing&&configuring()&&draftApp==app&&draftView==view&&
        draftField==cursor&&cursor>=0&&cursor<configCount();
}
constexpr bool sameDraftValue(float a,float b){return a==b||(a!=a&&b!=b);}
static_assert(sameDraftValue(NAN,NAN)&&!sameDraftValue(NAN,0.f)&&
 sameDraftValue(300.f,300.f)&&!sameDraftValue(300.f,301.f));
inline bool draftValueCurrent(){return draftMatchesContext()&&sameDraftValue(draftOriginal,configValue());}
inline void commit(float v){
 if(!draftMatchesContext()){feedback="FIELD CHANGED; CANCEL";return;}
 if(cursor<0||cursor>=configCount()||(!isfinite(v)&&(!isnan(v)||!optionalField()))){feedback="INVALID VALUE";return;}
 const auto bounds=editBounds();
 if(!validBounds(bounds)||(isfinite(v)&&!within(v,bounds))){feedback="VALUE OUT OF RANGE";return;}
 if(app==0||(app==2&&view==4&&cursor==1)){
  if(!fitsInt(v)){feedback="INTEGER OUT OF RANGE";return;}
  if(std::trunc(v)!=v){feedback="USE WHOLE SECONDS";return;}
 }
 const float original=configValue();
 if(!draftValueCurrent()){feedback="CHANGED; CANCEL EDIT";return;}
 if(sameDraftValue(v,original)){resetEditor();feedback="NO CHANGE";return;}
 Config c=cfg;
 if(app==0)c.interval=int(v);
 else if(app==2&&view==4){if(cursor)c.timeout=int(v);else c.hysteresis=v;}
 else if(auto* field=bound(c))*field=v;
 else {feedback="INVALID FIELD";return;}
 if(!validConfig(c)){feedback="INVALID RANGE";return;}
 if(!store(c))return; // store supplies the specific error; keep the draft.
 resetEditor();feedback="SAVE VERIFIED";
}
static_assert(sizeof params/sizeof *params==4 && sizeof units/sizeof *units==4);
static_assert(sizeof Weather::cfg.cal/sizeof *Weather::cfg.cal==3);
static_assert(sizeof events/sizeof *events==eventSlots);
static_assert(sizeof modules/sizeof *modules==moduleCount && sizeof report/sizeof *report==moduleCount && sizeof detail/sizeof *detail==moduleCount);
inline constexpr int alarmSlots=sizeof alarms/sizeof *alarms;

static_assert(alarmSlots==sizeof slotTypes/sizeof *slotTypes);
constexpr int moveCursor(int current,int count,int direction){
 if(count<=0||current<0||current>=count)return 0;
 if(direction<0)return current==0?count-1:current-1;
 return current==count-1?0:current+1;
}
static_assert(moveCursor(0,0,1)==0&&moveCursor(-1,4,1)==0&&
 moveCursor(0,4,-1)==3&&moveCursor(3,4,1)==0&&moveCursor(0,1,-1)==0);
inline int cursorCount(){return configuring()?configCount():app==4?moduleCount:
 app==2&&view==3?int(historyCount()):app==2&&view==2?alarmSlots:4;}

inline constexpr unsigned sensorTests=moduleBit(AhtTest)|moduleBit(BmpTest)|moduleBit(SoilTest);
constexpr unsigned diagnosticMask(int page){
 constexpr int map[]={-1,OledTest,I2cTest,-1,GpioTest,BuzzerTest,MemoryTest,-1,StorageTest};
 static_assert(sizeof map/sizeof *map==counts[4]);
 if(page<0||page>=counts[4])return 0;
 if(page==0)return allTests;
 if(page==3)return sensorTests;
 const int module=map[page];
 return module>=0&&module<moduleCount?moduleBit(module):0u;
}
static_assert(diagnosticMask(-1)==0 && diagnosticMask(counts[4])==0 &&
 diagnosticMask(std::numeric_limits<int>::min())==0 && diagnosticMask(std::numeric_limits<int>::max())==0);
static_assert(diagnosticMask(0)==allTests && diagnosticMask(1)==moduleBit(OledTest) &&
 diagnosticMask(2)==moduleBit(I2cTest) && diagnosticMask(3)==sensorTests &&
 diagnosticMask(4)==moduleBit(GpioTest) && diagnosticMask(5)==moduleBit(BuzzerTest) &&
 diagnosticMask(6)==moduleBit(MemoryTest) && diagnosticMask(7)==0 &&
 diagnosticMask(8)==moduleBit(StorageTest) && (sensorTests & ~allTests)==0);
inline void requestDiagnostics(){
 const unsigned mask=app==4?diagnosticMask(view):0u;
 if(!mask)return;
 if(!queueTests(mask)){feedback="TEST NOT STARTED";return;}
 feedback="";
 for(int j=0;j<moduleCount;++j)if(mask&moduleBit(j)){cursor=j;break;}
}
inline constexpr int calibrationChannel(int page){return page==1?2:page==2?0:page==3?1:-1;}
static_assert(calibrationChannel(1)==2&&calibrationChannel(2)==0&&calibrationChannel(3)==1&&calibrationChannel(0)==-1);
inline void validateCalibrationUI(){
 if(!offsetConfirm)return;
 const int channel=app==3?calibrationChannel(view):-1;
 if(channel<0||!calibrationSnapshotValid(channel)||!Weather::valid(channel,reference)){
  offsetConfirm=false;
  feedback="REVIEW INVALID";
 }
}
inline void input(int i){
 switch(i){case Buttons::Up:case Buttons::Down:case Buttons::Left:case Buttons::Right:
 case Buttons::Ok:case Buttons::Back:break;default:return;}
 // Back must reach the scheduler before manual and automatic input gates.
 if(i==Buttons::Back&&app==4&&diagnosticsBusy()){
  cancelTests();feedback="SESSION CANCELED";return;
 }
 if(!validPage()){if(i==Buttons::Back){leaveCalibration();resetEditor();app=view=-1;cursor=choice=0;}return;}
 const bool wasConfirming=offsetConfirm;
 validateCalibrationUI();
 if(wasConfirming&&!offsetConfirm&&i!=Buttons::Back)return;
 if(app==4&&diagnosticsBusy()){
  // Actions here are physical enum values, the same keys used by buttons.cpp.
  if(i==Buttons::Up||i==Buttons::Ok||i==Buttons::Left){
   const auto& key=Buttons::state[i];
   const bool freshEvent=Buttons::shortAction(i,key);
   if(freshEvent)answerManual(i==Buttons::Up?Fail:i==Buttons::Ok?Pass:Skipped,
                              millis(),key.started);
  }
  return;
 }
 const bool vertical=i==Buttons::Up||i==Buttons::Down, lateral=i==Buttons::Left||i==Buttons::Right;
 int step=i==Buttons::Up||i==Buttons::Left?-1:1;
 if(i==Buttons::Back){if(app==3&&view==0&&capturing){capturing=false;n=0;feedback="CAPTURE CANCELED";return;}if(offsetConfirm){offsetConfirm=false;feedback="APPLY CANCELED";return;}if(editing){resetEditor();return;}if(app==3&&view==5&&resetStage==ResetStage::Confirm){resetStage=ResetStage::Ready;feedback="RESET CANCELED";return;}if(app==3)leaveCalibration();resetEditor();if(view>=0){view=-1;cursor=0;}else app=-1;return;}
 if(view<0){if(choice<0||choice>=counts[app])choice=0;if(vertical)choice=moveCursor(choice,counts[app],step);if(i!=Buttons::Ok)return;
 view=choice;cursor=0;resetEditor();
 if(app==3&&view>=1&&view<=3){snapshotCalibration(calibrationChannel(view));}

 return;}
 if(editing&&!draftMatchesContext()){
  feedback="FIELD CHANGED; CANCEL";return;
 }
 if(cursor<0||cursor>=cursorCount())cursor=0;
 if(configuring()){
 if(editing&&!draftValueCurrent()){feedback="CHANGED; CANCEL EDIT";return;}
 if(!editing){if(vertical){cursor=moveCursor(cursor,configCount(),step);feedback="";}if(i==Buttons::Ok&&configCount()>0){draft=draftOriginal=configValue();draftField=cursor;draftApp=app;draftView=view;editing=true;feedback="";}}
 else if(i==Buttons::Ok)commit(draft);else if(vertical&&optionalField()){draft=NAN;feedback="";}else if(lateral){const auto r=editBounds();const float delta=app==0||(app==2&&view==4&&cursor==1)?1.f:app==1&&cursor/2==2?.05f:app==2&&view==1&&cursor>=pressureLowField?5.f:.5f;if(!validBounds(r)){feedback="INVALID EDIT BOUNDS";return;}if(isnan(draft)&&optionalField())draft=step>0?r.low:r.high;else if(isfinite(draft))draft=constrain(draft+step*delta,r.low,r.high);feedback="";}
 return;}
 if(app==3){if(view==0){if(i==Buttons::Ok&&!capturing){if(soilStage==SoilStage::Review){if(!DiagnosticMath::profile(dryPoint,wetPoint)){feedback="INVALID ADC PROFILE";return;} Config c=cfg;c.dry=dryPoint;c.wet=wetPoint;if(!store(c))return;soilStage=SoilStage::Saved;}else if((soilStage==SoilStage::Dry||soilStage==SoilStage::Wet))startCapture(millis());}}
 else if(const int channel=calibrationChannel(view);channel>=0){if(!offsetConfirm&&(lateral||vertical)&&!isfinite(reference)&&isfinite(origin))reference=origin; if(!offsetConfirm&&(lateral||vertical)&&isfinite(reference)){
 const Range range=channel==2?pressureBounds:channel==0?Range{-40,85}:Range{0,100};
 reference=constrain(reference+step*(lateral?.1f:1.f),range.low,range.high);
 } if(i==Buttons::Ok){if(offsetConfirm){if(applyOffset(channel))offsetConfirm=false;}else if(calibrationSnapshotValid(channel)&&Weather::valid(channel,reference)){offsetConfirm=true;feedback="CANCEL: HOLD OK";}else feedback=calibrationSnapshotValid(channel)?"ENTER REFERENCE":"RAW STALE; REOPEN";}}
 else if(view==4&&vertical)cursor=moveCursor(cursor,4,step);
 else if(view==5&&i==Buttons::Ok){switch(resetStage){
 case ResetStage::Ready:resetStage=ResetStage::Confirm;feedback="OK AGAIN TO RESET";break;
 case ResetStage::Confirm:resetStage=restoreCalibrationDefaults()?ResetStage::Saved:ResetStage::Ready;break;
 case ResetStage::Saved:break;
 }}
 return;}
 if(app==4){
 if(i==Buttons::Ok)requestDiagnostics();
 if(vertical)cursor=moveCursor(cursor,moduleCount,step);return;}

 if(app==2&&view==3){if(vertical){const int count=cursorCount();cursor=moveCursor(cursor,count,step);}return;}
 if(app==2&&view==2){if(vertical)cursor=moveCursor(cursor,alarmSlots,step);return;}
 if(vertical)cursor=moveCursor(cursor,4,step);
}
inline void line(int y,const char* label,float x,const char* unit=""){char b[80];label=label?label:"";unit=unit?unit:"";if(isfinite(x))snprintf(b,sizeof b,"%s %.2f %s",label,x,unit);else snprintf(b,sizeof b,"%s --",label);textAt(3,y,b);}
// Back is a logical action generated by holding the physical OK key.
inline constexpr char backHint[]="BACK = HOLD OK";
inline constexpr char cancelHint[]="CANCEL: HOLD OK";
inline void draw(){
 int displayIndex=Advanced::cursor;
 if(!validPage()){drawStatusBar("ADVANCED","");textAt(3,20,"INVALID PAGE");drawMenuFooter(backHint);return;}
 if(view>=0){
  const int count=cursorCount();
  if(count<=0){
   drawStatusBar(labels[app][view],"");
   textAt(3,20,app==4?"NO MODULE AVAILABLE":configuring()?"NO EDITABLE FIELDS":view==3?"NO HISTORY AVAILABLE":"NO ALARM AVAILABLE");
   drawMenuFooter(backHint);return;
  }
  if(displayIndex<0||displayIndex>=count)displayIndex=0;
 }
 if(view<0){const int choice=Advanced::choice>=0&&Advanced::choice<counts[app]?Advanced::choice:0;drawStatusBar(titles[app],"");drawMenuList(choice,counts[app],[](int i){return labels[app][i];});drawMenuFooter("U/D OK  HOLD OK:BACK");return;}
 drawStatusBar(labels[app][view],"");const char* foot="U/D | HOLD OK:BACK";
 if(configuring()){drawPanel();
 if(editing&&(!draftMatchesContext()||draftField!=displayIndex)){textAt(4,24,"FIELD CHANGED");drawMenuFooter(cancelHint);return;}textAt(4,13,configName(displayIndex));
 if(editing&&!draftValueCurrent()){textAt(4,33,"VALUE CHANGED");drawMenuFooter(cancelHint);return;}
 const float value=editing?draft:configValue(displayIndex);
 if(optionalField(displayIndex)&&isnan(value))textAt(4,24,"VALUE: UNSET");else line(24,"VALUE",value);
 textAt(4,44,(feedback&&*feedback)?feedback:configCorrected?"CHECK LOADED CONFIG":"");
 if(editing){textAt(4,33,optionalField(displayIndex)?"L/R +/-  U/D UNSET":"L/R +/-");foot="OK SAVE / HOLD CANCEL";}
 else foot="U/D OK | HOLD OK:BACK";}
 else if(app==0){const int p=view>=1&&view<=4?view-1:displayIndex;
 if(p<0||p>=int(sizeof params/sizeof *params)){textAt(3,20,"INVALID PARAMETER");drawMenuFooter(backHint);return;}
 auto s=stats(p);char b[23];
 snprintf(b,sizeof b,"%s N:%d",params[p],s.n);textAt(1,11,b);
 if(view>=1&&view<=4){oled.drawRect(1,21,126,23,1);bool connected=false;Sample previous{};int lx=0,ly=0;
 const unsigned count=archiveCount();
 const uint32_t horizon=archiveHorizon(cfg.interval);
 if(!s.n)textAt(8,28,"NO VALID SAMPLES");
 for(unsigned j=0;j<count;++j){const unsigned age=count-1-j;const auto& sample=get(age);float x=sample.x[p];if(!validReading(p,x)){connected=false;continue;}
 const int px=count==1?124:3+121*j/(count-1);
 const float ratio=s.hi>s.lo?constrain((x-s.lo)/(s.hi-s.lo),0.f,1.f):.5f;
 const int py=41-lround(18*ratio);
 if(connected&&graphAdjacent(previous,sample,horizon))oled.drawLine(lx,ly,px,py,1);else oled.drawPixel(px,py,1);lx=px;ly=py;previous=sample;connected=true;}
 line(45,"LIVE",reading(p),units[p]);foot=backHint;}
 else if(view==5){line(21,"MIN",s.lo,units[p]);line(31,"MAX",s.hi,units[p]);line(41,"AVG",s.average,units[p]);}
 else if(view==6){textAt(2,22,s.trend);line(33,"DIFF",s.delta,units[p]);line(43,"PREV",isfinite(s.delta)?s.prev:NAN,units[p]);}
 else{line(21,"LIVE",reading(p),units[p]);line(31,"LATEST",s.latest,units[p]);textAt(2,43,storageError?"ARCHIVE ERROR":dirty?"ARCHIVE UNSAVED":savedOnce?"ARCHIVE SAVED":"SEQUENCE HISTORY");}}
 else if(app==1){int p=view>=1&&view<=4?(view==1?2:view==2?0:view==3?1:3):displayIndex;
 if(p<0||p>=int(sizeof cfg.target/sizeof *cfg.target)){textAt(3,20,"INVALID PARAMETER");drawMenuFooter(backHint);return;}
 float x=p==2?vpd():p==3&&!calibrated()?NAN:reading(p);auto r=cfg.target[p];
 textAt(2,12,p==2?"AIR VPD ESTIMATE":params[p]);line(22,"VALUE",x,p==2?"kPa":units[p]);
 textAt(2,33,!isfinite(x)?"INSUFFICIENT DATA":!isfinite(r.low)||!isfinite(r.high)?"SET TARGET RANGE":x<r.low?"BELOW TARGET":x>r.high?"ABOVE TARGET":"WITHIN TARGET");
 if(view==6&&isfinite(x)&&isfinite(r.low)&&isfinite(r.high)){const char* low[]={"CHECK COLD EXPOSURE","CHECK AIR DRYNESS","CHECK AIR CIRCULATION","CHECK SOIL FIRST"};const char* high[]={"CHECK HEAT / AIRFLOW","CHECK AIR CIRCULATION","CHECK HEAT AND RH","CHECK DRAINAGE"};textAt(2,43,x<r.low?low[p]:x>r.high?high[p]:"NO ACTION INDICATED");}else textAt(2,43,p==3&&!calibrated()?"CALIBRATION REQUIRED":!isfinite(x)?"SENSOR DATA UNKNOWN":"LIVE SENSOR DATA");if(view>=1&&view<=4)foot=backHint;}
 else if(app==2){if(view==3){Event e{};if(historyEvent(unsigned(displayIndex),e)&&validAlertType(e.type)){char b[24];textAt(2,12,alerts[e.type]);line(22,e.active?"ACTIVE":"RECOVERED",e.value);line(32,"LIMIT",e.limit);snprintf(b,sizeof b,"UPTIME %lu s",(unsigned long)e.at/1000);textAt(2,43,b);}else textAt(3,14,"NO EVENTS");}
 else{int active=0,unknown=0;for(const auto& a:alarms){active+=a.active;unknown+=a.unknown;}
 if(view==0){line(13,"LATCHED",active);line(24,"UNKNOWN",unknown);line(35,"RAM EVENTS",historyCount());foot=backHint;}
 else{const auto& a=alarms[displayIndex];const int type=slotTypes[displayIndex];textAt(2,13,validAlertType(type)?alerts[type]:"INVALID ALARM");textAt(2,26,a.suspended?"DISABLED":a.unknown?(a.active?"UNKNOWN / LATCHED":"UNKNOWN"):a.votes?(a.active?"RECOVERING":"PENDING"):a.active?"ACTIVE":"NORMAL");line(38,"SLOT",displayIndex+1);}}}

 else if(app==3){drawPanel();if(view==0){textAt(3,12,soilStage==SoilStage::Dry?"PLACE IN DRY MEDIA":soilStage==SoilStage::Wet?"PLACE IN WET MEDIA":soilStage==SoilStage::Saved?"PROFILE SAVED":"RELATIVE PROFILE");
 if(capturing){oled.drawRect(3,26,121,8,1);oled.fillRect(4,27,119*constrain(n,0,16)/16,6,1);}
 else{line(23,"DRY",soilStage!=SoilStage::Dry?dryPoint:NAN);line(33,"WET",(soilStage==SoilStage::Review||soilStage==SoilStage::Saved)?wetPoint:NAN);}
 foot=capturing?cancelHint:(soilStage==SoilStage::Dry||soilStage==SoilStage::Wet)?"OK CAP / HOLD:BACK":soilStage==SoilStage::Review?"OK SAVE / HOLD:BACK":backHint;}
 else if(view<=3){
 const bool fresh=calibrationSnapshotValid(calibrationChannel(view));
 line(12,"RAW",fresh?origin:NAN);line(22,view==1?"STATION REF":"REFERENCE",reference);
 line(32,"RAW DELTA",fresh?reference-origin:NAN);
 foot=!fresh?backHint:offsetConfirm?"OK APPLY / HOLD:CAN":"+/- REF  OK REVIEW";
 }
 else if(view==4){if(displayIndex<3){textAt(3,13,params[displayIndex]);line(26,"OFFSET",Weather::cfg.cal[displayIndex].offset);textAt(3,36,Weather::cfg.cal[displayIndex].two?"TWO POINT":"OFFSET PROFILE");}else {line(13,"DRY ADC",calibrated()?cfg.dry:NAN);line(27,"WET ADC",calibrated()?cfg.wet:NAN);}}
 else if(resetStage==ResetStage::Saved){textAt(3,20,"RESET VERIFIED");foot=backHint;}
 else{textAt(3,15,"RESET SENSOR OFFSETS");textAt(3,27,"AND SOIL PROFILE?");if(resetStage==ResetStage::Confirm)textAt(3,36,cancelHint);foot=resetStage==ResetStage::Confirm?"OK RESET":"OK ARM  HOLD OK:BACK";}
 textAt(3,44,(view>=1&&view<=3&&offsetConfirm&&!calibrationSnapshotValid(calibrationChannel(view)))?"RAW STALE; REOPEN":(feedback&&*feedback)?feedback:offsetConfirm?cancelHint:view==0&&profileError?"SOIL PROFILE INVALID":"");}
 else if(app==4){
 const int manual=manualModule();
 if(DiagnosticMath::module(manual)&&report[manual]==Active)displayIndex=manual;
 else if(diagnosticsBusy()){for(int m=0;m<moduleCount;++m)if(report[m]==Active){displayIndex=m;break;}}
 if(!DiagnosticMath::module(displayIndex)){textAt(2,24,"INVALID MODULE");drawMenuFooter(backHint);return;}
 if(manual==OledTest){drawPanel();for(int x=4;x<124;x+=8)for(int y=13;y<44;y+=8)if(((x-4)/8+(y-13)/8)%2==0)oled.fillRect(x,y,6,6,1);textAt(2,46,cancelHint);foot="U:FAIL OK PASS L SKIP";}
 else{char b[24];unsigned total[resultCount]{};for(auto r:report)if(validResult(r))++total[r];
 snprintf(b,sizeof b,"P:%u F:%u W:%u",total[Pass],total[Fail],total[Warning]);textAt(2,12,b);
 snprintf(b,sizeof b,"N:%u A:%u S:%u",total[NotTested],total[Active],total[Skipped]);textAt(2,22,b);
 if(manual!=BuzzerTest){snprintf(b,sizeof b,"%s: %s",modules[displayIndex],validResult(report[displayIndex])?results[report[displayIndex]]:"INVALID");textAt(2,32,b);}
 if(manual==BuzzerTest)textAt(2,32,cancelHint);
 textAt(2,43,manual==BuzzerTest?"BUZZER: HEAR TONE?":feedback&&*feedback?feedback:detail[displayIndex]);
 foot=manual==BuzzerTest?"U:FAIL OK PASS L SKIP":diagnosticsBusy()?cancelHint:diagnosticMask(view)?"OK TEST | HOLD OK":"U/D | HOLD OK:BACK";}}

 drawMenuFooter(foot);
}
inline void overlay(uint32_t now){if(app>=0||!banner||!bannerFresh(now,noticeAt))return;Event e{};if(!historyEvent(0,e)||e.at!=noticeAt||!validAlertType(e.type))return;oled.fillRect(0,54,128,10,0);drawMenuFooter(e.active?alerts[e.type]:"SENSOR/ALERT RECOVERED");}
}
