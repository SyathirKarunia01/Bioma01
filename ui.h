#pragma once
#include "time_tools.h"
Calculator calc;
bool menu=true;
bool home=false;
int mode=0;

inline bool freshAir(){return aOK&&SensorHealth::sensors[0].fresh();}
inline AirMetrics liveAirMetrics(){return deriveAir(freshAir(),air,rh);}
inline const char* liveAirStatus(){
 const auto& sensor=SensorHealth::sensors[0];
 if(sensor.failures)return SensorHealth::fault(sensor.error);
 if(sensor.seen&&!sensor.fresh())return "STALE";
 AirMetrics result;
 switch(tryDeriveAir(freshAir(),air,rh,result)){
 case AirStatus::Success:return "AHT20 FRESH";
 case AirStatus::DryAir:return "0% RH: DEW N/A";
 case AirStatus::OutOfRange:return "OUT OF RANGE";
 case AirStatus::InvalidInput:return "INVALID DATA";
 case AirStatus::NumericalError:return "NUMERIC ERROR";
 default:return "AHT20 NO DATA";
 }
}
constexpr int keyColumns=4;
struct KeyPage { const char* name; int count; const char* keys[16]; };
constexpr KeyPage keyboard[]={
  {"NUM",11,{"7","8","9","4","5","6","1","2","3","0","."}},
  {"OPS",11,{"+","-","*","/","^","(",")","%","=","AC","DEL"}},
  {"FUNC",10,{"sin","cos","tan","sqrt","log","ln","abs","exp","pi","e"}},
  {"CTRL",10,{"EDIT","DEL","DEG","RAD","EVAL","VIEW","AC","FMT","PREC","SET"}},
};
void handleKeyboardNavigation(int i){
  const int count=keyboard[calc.group].count;
  if(i==0||i==1){
    calc.token=(calc.token+count+(i==0?-1:1))%count;
  }else if(i==4||i==5){
    constexpr int pages=sizeof keyboard/sizeof *keyboard;
    calc.group=(calc.group+(i==5?1:pages-1))%pages;
    calc.token=min(calc.token,keyboard[calc.group].count-1);
  }
}
void handleKeyboardSelection(){
  const auto& k=keyboard[calc.group];
  const char* key=k.keys[calc.token];
  if(calc.group==3){switch(calc.token){
    case 0:calc.editingCursor=true;break;case 1:calc.deleteCharacter();break;case 2:case 3:if(calc.radians!=(calc.token==3)){calc.radians=calc.token==3;calc.changed();calc.save();}break;
    case 4:calc.run();break;case 5:calc.details=true;calc.scroll=0;break;case 6:calc.clearExpression();break;
    case 7:calc.changeFormat(!calc.cfg.format);calc.save();break;case 8:calc.setting=1;calc.settings=true;break;case 9:calc.setting=0;calc.settings=true;break;
  }}else if(!strcmp(key,"="))calc.run();
  else if(!strcmp(key,"DEL"))calc.deleteCharacter();
  else if(!strcmp(key,"AC"))calc.clearExpression();
  else if(calc.group==2&&calc.token<8){char fn[8];snprintf(fn,sizeof fn,"%s()",key);if(calc.insertCharacter(fn))--calc.cursor;}
  else calc.insertCharacter(!strcmp(key,".")&&!calc.cfg.format?",":key);
}void handleKeyboardInput(int i,bool held){
  if(held){if(i==3){menu=true;calc.editingCursor=calc.details=calc.settings=false;}return;}
  if(calc.busy()){if(i==3)menu=true;return;}
  if(calc.settings){if(i==3)calc.settings=false;else if(i==0||i==1)calc.setting=(calc.setting+(i==0?6:1))%7;else if(i==2)calc.adjust(1);return;}
  if(calc.details){if(i==3||i==2)calc.details=false;else if(i==0||i==1||i==4||i==5){
    size_t total=NumberFormatter::format(calc.result,calc.cfg.format,calc.cfg.grouping).size();
    int delta=i==0?-1:i==1?1:i==4?-60:60;calc.scroll=constrain(int(calc.scroll)+delta,0,std::max(0,int(total)-60));}return;}
  if(calc.editingCursor){
    const size_t len=std::min(calc.expressionLength(),Calculator::limit);
    if(i==0&&calc.cursor)--calc.cursor;
    if(i==1&&calc.cursor<len)++calc.cursor;
    if(i==3)calc.editingCursor=false;
    if(i==2)calc.editingCursor=false;
    return;
  }
  if(i==3)menu=true;
  else if(i==2)handleKeyboardSelection();
  else handleKeyboardNavigation(i);
}

#include "smart_soil.h"
#include "weather.h"
#include "oled_views.h"
#include "settings.h"
#include "advanced_ui.h"
#include "plant_intelligence.h"
#include "plant_engine.h"
#include "plant_wellbeing.h"
#include "advanced_intelligence.h"
#include "plant_management.h"
#include "system_health.h"
#include "ui_navigation.h"
#include "storage_ui.h"
#include "temperature_ui.h"
#include "resistor_ui.h"
#include "electronics_ui.h"
namespace CalcNav {
int choice=0;
bool directory=true;
constexpr const char* labels[]={"STANDARD CALC","TEMPERATURE CALC","ELECTRONICS TOOLKIT"};
constexpr int count=sizeof labels/sizeof *labels;
void input(int i,bool held){
  if(directory){
    if(held)return;
    if(i<2)choice=(choice+(i==0?count-1:1))%count;
    if(i==3)menu=true;
    if(i==2||i==Buttons::Right){
      directory=false;
      if(choice==1)TempUI::screen=TempUI::Form;
    }
    return;
  }
  if(choice==2){if(!held&&ElectronicsUI::input(i))directory=true;return;}
  if(choice==1){if(!held&&TempUI::input(i))directory=true;return;}
  handleKeyboardInput(i,held);
  if(menu){menu=false;directory=true;}
}
void draw(){
  if(directory){
    drawStatusBar("CALCULATOR","");
    const int start=listStart(choice,count);
    for(int row=0;row<listRows&&row+start<count;++row){
      const int index=row+start;
      if(index>=2)drawMenuRow(12+10*row,labels[index],index==choice,1,121,false);
      else drawListRow(row,labels[index],index==choice);
    }
    drawScrollTrack(start,count);
    NavHint::menu();
  }else if(choice==1)TempUI::draw();
  else if(choice==2)ElectronicsUI::draw();
  else drawCalculatorUI();
}
}
#include "game_graphics.h"
#include "chess.h"
#include "arcade.h"
void keyEvent(int i,bool held,bool physicalHold){
  // Global alarm acknowledgement without leaving the current page.
  if(i==Buttons::Left && held && TimeTools::timer==TimeTools::Done && (menu||page!=TimeTools::timerPage)){TimeTools::timerReset();return;}
  // A modal diagnostic owns its inputs even if a storage notice is pending.
  if(!menu&&(page==1||page==settingsPage)&&Advanced::app==4&&Advanced::diagnosticsBusy()){
    Advanced::input(i);return;
  }
  // Left is contextual elsewhere (RFID, editing, games).
  if(i==Buttons::Left&&!held&&(menu||StorageUI::notice||StorageUI::view!=-2||
     (!menu&&page==settingsPage&&Advanced::app<0&&(Settings::screen<0||Settings::screen==4))||
     (!menu&&page==1&&Navigation::directory&&Advanced::app<0&&PlantEngine::screen< -1&&PlantIntel::screen< -1)))
    i=Buttons::Back;
  if(StorageUI::input(i,held))return;
  if(Layout::reading){
    if(!held&&i==3)Layout::reading=false;
    if(!held&&i==0&&Layout::top)--Layout::top;
    if(!held&&i==1&&Layout::top+5<Layout::count)++Layout::top;
    return;
  }
  // Game input is dispatched only by handleButtons, never through an overlay.
  if(!menu&&page==Chess::gamePage)return;
  if(held&&i==5&&Layout::count&&(menu||(page!=11))){Layout::top=0;Layout::reading=true;return;}
  if(menu){
    if(held)return;
    if(home){if(i==2||i==5)home=false;return;}
    if(i==3){home=true;return;}
    if(i==0||i==1){mode=(mode+(i==0?mainMenuCount-1:1))%mainMenuCount;}
    if(i==2||i==5){constexpr int pages[]={1,11,8,TimeTools::timerPage,TimeTools::stopwatchPage,settingsPage,Chess::gamePage};
      static_assert(sizeof pages/sizeof *pages==mainMenuCount,"Main menu labels and pages must match");
      if(mode<0||mode>=mainMenuCount)return;
      page=pages[mode];menu=false;
      if(page==Chess::gamePage)Arcade::open();
      if(page==11)RFID::enter();
      if(page==1)Navigation::enter();}
    return;
  }
  if(page==TimeTools::timerPage){if(TimeTools::timerInput(i,false,millis()))menu=true;return;}
  if(page==TimeTools::stopwatchPage){if(TimeTools::stopwatchInput(i,false,millis()))menu=true;return;}
  if(page==11){
    if(RFID::button(i,held))menu=true;
    return;
  }
  if(page==settingsPage){if(Advanced::app>=0){if(!held||i==Buttons::Back)Advanced::input(i);return;}
  if(!held&&(i==2||i==Buttons::Right)&&Settings::screen<0&&Settings::item==StorageUI::item){StorageUI::open();return;}
  if(!held&&(i==2||i==Buttons::Right)&&Settings::screen<0&&Settings::item==13){Advanced::open(4);return;}
  if(!held&&(i==2||i==Buttons::Right)&&Settings::screen<0&&Settings::item>=8&&Settings::item<=12){
    constexpr int targets[]={15,-2,12,13,14};
    page=1;Navigation::enter(true,targets[Settings::item-8]);return;
  }if(Settings::screen==4&&i==3){Settings::screen=-1;return;}if(!held&&Settings::button(i==Buttons::Right&&Settings::screen<0?Buttons::Ok:i))menu=true;return;}
  if(page==8){CalcNav::input(i,held);return;}
  if(page==1&&!held)Navigation::input(i);
}
struct NavLocation {
  int page,view,overlay,sub;
  bool operator!=(const NavLocation& r) const {
    return page!=r.page||view!=r.view||overlay!=r.overlay||sub!=r.sub;
  }
};
NavLocation navLocation(){
  int overlay=StorageUI::notice?3:StorageUI::confirm?2:Layout::reading?1:0;
  if(StorageUI::view!=-2||StorageUI::notice)return {-3,StorageUI::view,overlay,0};
  if(menu)return {-1,home?0:1,overlay,0};
  if(page==Chess::gamePage)return {page,Arcade::screen,overlay,
    Arcade::screen==Arcade::ChessGame?int(Chess::screen):0};
  if(page==settingsPage)return {page,Settings::screen,overlay,Advanced::app};
  if(page==11)return {page,RFID::screen,overlay,RFID::editor*2+RFID::confirm};
  if(page==8)return {page,CalcNav::directory?-1:CalcNav::choice,overlay,calc.settings*2+calc.details};
  if(page==1)return {page,Navigation::directory?-10-Navigation::group:Weather::view,overlay,
    Advanced::app>=0?100+Advanced::app:Weather::section*2+Weather::confirm};
  return {page,0,overlay,0};
}
void logNav(NavLocation a,NavLocation b,int key,bool held,const char* reason){
  // Encode the child state separately from its parent view in the log.
  Buttons::recordNav({millis(),a.page,b.page,a.view*256+a.sub,b.view*256+b.sub,key,
    key<0?"NONE":held?"LONG PRESS":"SHORT PRESS",reason,
    a.page==Chess::gamePage||b.page==Chess::gamePage?Arcade::selected:-1,
    Arcade::selected==Arcade::tic&&TicTacToe::autoTurn()?3:
    Arcade::screen==Arcade::ChessGame&&Chess::autoTurn()?4:0});
}
void tickNavigationGame(){
  if(!NavigationPolicy::gameTickAllowed(menu,page,Chess::gamePage,
       StorageUI::notice||StorageUI::view!=-2,Layout::reading))return;
  const auto before=navLocation();
  Arcade::tick();
  const auto after=navLocation();
  if(after!=before){
    const char* reason=Arcade::screen==Arcade::PacClear?"ARCADE: LEVEL CLEAR":
      Arcade::screen==Arcade::Result?"ARCADE: GAME FINISHED":
      Arcade::screen==Arcade::ChessGame&&Chess::screen==Chess::Result?"CHESS: GAME FINISHED":
      Arcade::screen==Arcade::ChessGame&&Chess::screen==Chess::Pause?"CHESS: LOG FULL":"GAME TICK: UNEXPECTED ROUTE";
    logNav(before,after,-1,false,reason);
    Arcade::fenceInput();
  }
}
void tickNavigationStorage(uint32_t now){
  const auto before=navLocation();
  if(Advanced::app==4&&Advanced::diagnosticsBusy())return;
  const auto action=StorageUI::tick(now);
  using NavigationPolicy::Notice;
  if(action!=Notice::Keep){
    Buttons::fence(now);
    logNav(before,navLocation(),-1,false,
      action==Notice::Open?"STORAGE HEALTH: WARNING OPEN":"STORAGE HEALTH: WARNING EXPIRED");
  }
}
void handleButtons(uint32_t now){
  const auto before=navLocation();
  if(!menu&&page==Chess::gamePage&&!StorageUI::notice&&StorageUI::view==-2&&!Layout::reading){
    Arcade::routeButtons();
    auto after=navLocation();
    if(after!=before)logNav(before,after,Arcade::routedKey,Arcade::routedLong,
      Arcade::routedKey<0?"UNEXPECTED PAGE TRANSITION":Arcade::routedLong?(Arcade::screen==Arcade::Pause||(Arcade::screen==Arcade::ChessGame&&Chess::screen==Chess::Pause)?"USER_PAUSE":"USER_LONG_PRESS"):"USER_GAME_INPUT");
    return;
  }
  for(auto i:Buttons::physical){
    const auto &s=Buttons::state[i];
    const bool horizontal=i==Buttons::Left||i==Buttons::Right;
    const bool sideHold=horizontal&&s.released&&s.sent;
    const bool back=i==Buttons::Ok&&s.held;
    if(!back&&!sideHold&&!Buttons::shortAction(i,s))continue;
    const bool held=back||sideHold;
    const int action=Buttons::logicalAction(i,back);
    const bool secondary=sideHold;
    if(!held&&!(Advanced::app==4)&& (menu||page!=settingsPage||!Settings::selectsSilentMode(action)))Buzzer::notify(millis(),25);
    Buttons::logDispatch(i,static_cast<Buttons::Action>(action),held,"UI");
    keyEvent(action,secondary,held);
    const auto after=navLocation();
    if(after!=before)logNav(before,after,i,held,held?"USER_LONG_PRESS":action==Buttons::Back?"USER_BACK":"USER_SELECT");
    // SELECT may change a nested editor or dialog not represented in the route snapshot.
    if(after!=before||horizontal||i==Buttons::Ok)Buttons::fence(millis());
    return; // Do not route another event from this frame into a nested view.
  }
}

#include "time_views.h"
// Reinitializing the controller invalidates the cached panel contents.
static bool oledFrameDirty=true;
static void drawOLEDFrame(uint32_t now){

  const uint32_t drawStart=micros();
  bool gameFrame=false;
  oled.clearDisplay();oled.setTextSize(1);oled.setTextColor(SSD1306_WHITE);oled.setTextWrap(false);
  if(FactoryReset::phase!=FactoryReset::Phase::Idle)Settings::drawFactoryReset();
  else if(StorageUI::notice||StorageUI::view!=-2)StorageUI::draw();
  else if(Layout::reading)Layout::reader();
  else {
  Layout::count=0;
  if(menu&&home){drawStatusBar(Identity::deviceName,"");centered(27,Layout::tr("OK BUKA MENU","OK OPEN MENU"));}
  else if(menu)drawMainMenu(now);
  else if(page==settingsPage){if(Advanced::app>=0)Advanced::draw();else Settings::draw();}
  else if(page==1)Navigation::draw();
  else if(page==8)CalcNav::draw();
  else if(page==Chess::gamePage){Arcade::draw();gameFrame=Arcade::screen==Arcade::Play&&Arcade::selected!=Arcade::tic;}
  else if(page==TimeTools::timerPage)TimeTools::timerDrawPage(now);
  else if(page==TimeTools::stopwatchPage)TimeTools::stopwatchDrawPage();
  else if(page==11){
  char lines[6][22]{};
  RFID::render(lines);
  drawStatusBar(lines[0],RFID::screen<0?rfStatus():"");
  if(RFID::screen>=0||RFID::editor)drawPanel();
  if(RFID::screen<0&&!RFID::editor){
    drawMenuList(RFID::option,RFID::menuSize(),RFID::menuLabel,
                 [](int index)->const uint8_t*{return index==0?launcherIcons[1]:nullptr;});
  }else
  for(int i=1;i<5;++i){
    if(RFID::editor>=2&&RFID::editor!=3&&i==3){
      for(int k=0;k<6&&lines[i][3*k];++k){
        bool active=lines[i][3*k]=='[';int x=4+k*20;
        if(active){oled.fillRect(x,32,16,10,SSD1306_WHITE);oled.setTextColor(SSD1306_BLACK);}
        char keyLabel[]={lines[i][3*k+1],0};textAt(x+5,33,keyLabel);oled.setTextColor(SSD1306_WHITE);
      }
    }else textAt(3,3+i*10,lines[i],20);oled.setTextColor(SSD1306_WHITE);
  }
  if(RFID::screen<0&&!RFID::editor)NavHint::menu();
  else if(RFID::editor==1||RFID::editor==3)NavHint::menu();
  else if(RFID::editor==5)drawMenuFooter("BACK = HOLD OK");
  else if(RFID::editor)drawMenuFooter(lines[5]);
  else if(RFID::confirm)drawMenuFooter("BACK = HOLD OK");
  else if(RFID::CardOps::route()||RFID::NFC::route())drawMenuFooter(lines[5]);
  else if(RFID::screen==0)drawMenuFooter("BACK = HOLD OK");
  else if(RFID::screen==16)drawMenuFooter(Layout::tr("^v Info OK Uji; <>","^v Info OK Test; <>"));
  else drawMenuFooter(NavHint::back());
  }
  if(Layout::count)oled.drawFastHLine(118,54,9,SSD1306_BLACK);
  }
  if(FactoryReset::phase==FactoryReset::Phase::Idle&&!StorageUI::notice&&!StorageUI::confirm)Advanced::overlay(now);
  // Passive indicator: no modal input interception during other applications.
  if(FactoryReset::phase==FactoryReset::Phase::Idle&&!StorageUI::notice&&!StorageUI::confirm&&!Layout::reading){
    const auto& m=StorageMonitor::state;
    const char* badge=m.level==StorageMonitor::Full?"FS FULL":m.level>=StorageMonitor::Warning?"FS !":m.ramFree&&m.ramFree<24576?"RAM !":m.psFailed|| (m.chip&&m.psLargest<65536)?"PSRAM !":nullptr;
    if(badge){oled.fillRect(75,0,53,8,SSD1306_BLACK);textAt(76,0,badge,8);}
  }
  // Budget CPU drawing separately: full I2C transfers are not reduced by decorative quality.
  if(gameFrame)GameGfx::budget(uint32_t(micros()-drawStart));
}
void updateOLED(uint32_t now){
  static uint8_t previous[oledFrameBytes]{},lastAddr=0;
  static uint32_t cachedSequence=0;
  if(!oledAddr||!oled.getBuffer()){lastAddr=0;return;}
  drawOLEDFrame(now);
  const bool manualPrompt=FactoryReset::phase==FactoryReset::Phase::Idle&&
    !StorageUI::notice&&StorageUI::view==-2&&!Layout::reading&&!menu&&
    page==settingsPage&&Advanced::app==4&&Advanced::view>=0&&
    Advanced::validPage()&&Advanced::manualModule()>=0;
  if(!oledFrameDirty&&lastAddr==oledAddr&&cachedSequence==oledSentSequence&&!memcmp(previous,oled.getBuffer(),sizeof previous)){
    if(manualPrompt)Advanced::manualPromptSent(millis());
    return;
  }
  if(!sendOLEDFrame()){oledFrameDirty=true;return;}
  if(manualPrompt)Advanced::manualPromptSent(millis());
  memcpy(previous,oled.getBuffer(),sizeof previous);lastAddr=oledAddr;cachedSequence=oledSentSequence;
}
