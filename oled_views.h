#pragma once
#include "identity.h"
#include "ui_chrome.h"
constexpr const char* mainMenuNames[]={"ENVIRONMENT",RFID::displayName,"CALCULATOR","TIMER","STOPWATCH","SYSTEM SETTINGS","GAME CENTER"};
constexpr int mainMenuCount=sizeof mainMenuNames/sizeof *mainMenuNames;
// Original 8x8 launcher glyphs: weather, card, calculator, timer, watch, settings.
static const uint8_t launcherIcons[][8] PROGMEM={
  {0x18,0x24,0x24,0x2c,0x34,0x42,0x5a,0x3c},
  {0,0x7e,0x81,0xff,0x81,0x9d,0x81,0x7e},
  {0x7e,0x42,0x5a,0x42,0x5a,0x42,0x5a,0x7e},
  {0x7e,0x42,0x24,0x18,0x18,0x24,0x42,0x7e},
  {0x18,0x18,0x3c,0x52,0x52,0x4a,0x42,0x3c},
  {0,0xfe,0x20,0,0xfe,0x08,0,0xfe},
  {0x18,0x3c,0x18,0x3c,0x18,0x3c,0x7e,0x00},
};
static_assert(sizeof launcherIcons/sizeof *launcherIcons==mainMenuCount,"Launcher icon count");
void drawMainMenu(uint32_t){
  char position[12];snprintf(position,sizeof position,"%d/%d",mode+1,mainMenuCount);
  const bool alarm=TimeTools::timer==TimeTools::Done;
  drawStatusBar("MAIN MENU",alarm?"TIME UP!":position);
  drawMenuList(mode,mainMenuCount,[](int index){return mainMenuNames[index];},
               [](int index){return launcherIcons[index];});
  NavHint::menu();
}
namespace BootSplash {
constexpr char title[]="Bioma01", version[]="v0.1";
constexpr int width=128, height=64;
constexpr int titleScale=3, titleHeight=7*titleScale;
// Classic GFX glyphs: five ink columns, six columns per advance.
constexpr int titleWidth=((sizeof title-2)*6+5)*titleScale+1;
constexpr int versionWidth=(sizeof version-2)*6+5;
constexpr int titleY=16, versionY=height-8-3;
static_assert(titleWidth<=width && versionWidth<=width && versionY+8<=height);
constexpr uint8_t stageAt(uint32_t elapsed){return elapsed>=140?1:0;}
static_assert(stageAt(0)==0 && stageAt(139)==0 && stageAt(140)==1);
uint32_t startedAt=0, attemptAt=0;
uint8_t shown=0xff;
void tick(uint32_t now){
  const uint8_t stage=stageAt(now-startedAt);
  if(!oledAddr||stage==shown)return;
  if(now-attemptAt<70)return;
  attemptAt=now;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);
  oled.setTextSize(titleScale);
  for(int offset=0;offset<2;++offset){
    oled.setCursor((width-titleWidth)/2+offset,titleY);
    oled.print(title);
  }
  oled.setTextSize(1);
  if(stage>=1){
    oled.setCursor((width-versionWidth)/2,versionY);
    oled.print(version);
  }
  if(sendOLEDFrame())shown=stage;
}
void begin(uint32_t now){startedAt=now;attemptAt=now-70;shown=0xff;tick(now);}
}
#include "weather_views.h"
void drawExpressionArea(const char* expression,size_t cursor,bool active,bool compact){
  char line[22];size_t n=strlen(expression),width=compact?20:40;
  size_t start=cursor>=width?cursor-width+1:0;
  snprintf(line,sizeof line,"%.20s",expression+start);textAt(2,10,line);
  if(!compact&&n>start+20){snprintf(line,sizeof line,"%.20s",expression+start+20);textAt(2,19,line);}
  if(active){size_t c=cursor-start;oled.drawFastHLine(2+(c%20)*6,c>=20?27:18,5,1);}
}
// Classic GFX font: 5x7 ink in a 6x8 character cell.
void drawKey(int x,int y,int width,int height,const char* label,bool selected){
  oled.setTextSize(1);
  int16_t bx,by;
  uint16_t w,h;
  oled.getTextBounds(label,0,0,&bx,&by,&w,&h);
  if(height>8||selected)drawSelectionBox(x,y,width,height,selected);
  if(w>width-2||h>height)return;
  oled.setTextColor(selected?SSD1306_BLACK:SSD1306_WHITE);
  textAt(x+(width-int(w)+1)/2-bx,y+(height-int(h)+1)/2-by,label);
  oled.setTextColor(SSD1306_WHITE);
}
void drawKeyboardGrid(const KeyPage& keys,int selected){
  constexpr int top=30,gap=0,width=32;
  const int rows=(keys.count+keyColumns-1)/keyColumns;
  const int height=(64-top-(rows-1)*gap)/rows;
  for(int i=0;i<keys.count;++i){
    drawKey((i%keyColumns)*(width+gap),top+(i/keyColumns)*(height+gap),
            width,height,!strcmp(keys.keys[i],".")&&!calc.cfg.format?",":keys.keys[i],i==selected);
  }
}
void drawCalculatorUI(){
  char status[22];snprintf(status,sizeof status,"%s %s P:%u%s",calc.radians?"RAD":"DEG",calc.cfg.format?"INT":"ID",calc.cfg.places(),calc.ready?(calc.approx?(calc.rounded?" ~*":" ~"):calc.rounded?" *":""):"");
  if(calc.settings){
    static const char* labels[]={"Number Format","Decimal Precision","Rounding Mode","Max Input Digits","Max Result Digits","Thousands Separator","Reset Settings"};
    static const char* modes[]={"ROUND HALF UP","ROUND HALF EVEN","ROUND DOWN (-INF)","ROUND UP (+INF)","TRUNCATE"};
    drawStatusBar("CALC SETTINGS","");char line[48];snprintf(line,sizeof line,"%d/7 %s",calc.setting+1,labels[calc.setting]);textAt(0,15,line);
    switch(calc.setting){case 0:textAt(0,30,calc.cfg.format?"INT: decimal point":"ID: decimal comma");break;
    case 1:snprintf(line,sizeof line,"%u decimal places",calc.cfg.places());textAt(0,30,line);break;
    case 2:textAt(0,30,modes[calc.cfg.rounding]);break;
    case 3:case 4:snprintf(line,sizeof line,"%u digits",calc.cfg.capacity(calc.setting==3?calc.cfg.input:calc.cfg.output));textAt(0,30,line);break;
    case 5:textAt(0,30,calc.cfg.grouping?(calc.cfg.format?"Comma":"Point"):"Off");break;
    default:textAt(0,30,"B3 apply");break;}
    if(calc.error)textAt(0,43,calc.error);drawMenuFooter("BACK = HOLD OK");return;
  }
  if(calc.busy()){drawStatusBar("CALCULATOR",status);centered(28,"CALCULATING...");drawMenuFooter(NavHint::back());return;}
  if(calc.details){
    drawStatusBar("RESULT",status);
    if(calc.error){textAt(2,16,"ERROR:");textAt(2,28,calc.error);}
    else if(calc.ready){
      auto s=NumberFormatter::format(calc.result,calc.cfg.format,calc.cfg.grouping);
      snprintf(status,sizeof status,"%u/%u",unsigned(calc.scroll+1),unsigned(s.size()));
      textAt(74,11,status,8);
      for(unsigned j=0;j<3;++j){size_t offset=calc.scroll+j*20;if(offset<s.size())textAt(2,22+j*10,s.c_str()+offset,20);}
    }else centered(28,"NO RESULT");
    drawMenuFooter(Layout::tr("^v Gulir; OK Tutup","^v Scroll; OK Close"));return;
  }
  if(calc.editingCursor){drawStatusBar("EDIT",status);drawExpressionArea(calc.text,calc.cursor,true,false);drawMenuFooter(Layout::tr("^v Geser OK Selesai","^v Move OK Done"));return;}
  const char* detail=status;
  if(calc.error){Layout::remember(Layout::translate(calc.error));detail="ERROR";}
  drawStatusBar(keyboard[calc.group].name,detail);
  drawExpressionArea(calc.text,calc.cursor,true,true);
  if(calc.error)textAt(2,21,calc.error,20);
  else if(calc.ready){
    auto result=NumberFormatter::format(calc.result,calc.cfg.format,calc.cfg.grouping);
    textAt(2,21,result.c_str(),20);
  }else textAt(2,21,Layout::tr("^v Tombol; OK Pilih","^v Key; OK Select"));
  drawKeyboardGrid(keyboard[calc.group],calc.token);
}
