#pragma once
#include "text_layout.h"
void textAt(int x,int y,const char* text,int limit=21){Layout::line(x,y,text,limit);}
void centered(int y,const char* text){Layout::line(1,y,text,21,true);}
const char* rfStatus(){return !strcmp(RFID::health,"OK")?"OK":"ERR";}
void drawStatusBar(const char* title,const char* right){
  const int edge=Buzzer::isSilent()?mutedStatusEdge:127;
  const int cells=min(10,int(strlen(Layout::translate(right))));
  textAt(2,0,title,(edge-4-6*cells)/6);
  textAt(edge-6*cells,0,right,cells);
  drawMutedStatusIcon();oled.drawFastHLine(0,8,128,1);
}
void drawMenuFooter(const char* label){oled.drawFastHLine(0,54,128,1);centered(56,label);}
// A 128px row at size 1 fits 21 ASCII cells. Arrows name the
// physical direction keys; OK is the label shared by both languages.
namespace NavHint {
const char* back(){return "BACK = HOLD OK";}
const char* select(){return Layout::tr("^v Pilih  OK Buka","^v Move  OK Open");}
void menu(){drawMenuFooter("BACK = HOLD OK");}
void pause(){drawMenuFooter(Layout::tr("^v OK Tahan OK:Keluar","^v OK Hold OK:Exit"));}
}
void drawPanel(){oled.drawRect(0,10,128,43,1);}
void drawNavigationArrow(int x,int y,int dir){oled.drawLine(x,y,x-dir*4,y-4,1);oled.drawLine(x,y,x-dir*4,y+4,1);}
void drawSelectionBox(int x,int y,int w,int h,bool selected){if(selected)oled.fillRect(x,y,w,h,1);else oled.drawRect(x,y,w,h,1);}
void drawMenuRow(int y,const char* text,bool selected,int x=2,int w=124,bool marker=true){
  if(selected){oled.fillRect(x,y-1,w,10,1);oled.setTextColor(SSD1306_BLACK);}
  if(marker){if(selected)textAt(x+2,y,">");textAt(x+10,y,text,(w-12)/6);}
  else centered(y,text);
  oled.setTextColor(SSD1306_WHITE);
}
void drawInstrument(int y,const char* value){
  oled.setTextSize(2);if(Layout::width(value)>122)oled.setTextSize(1);
  centered(y,value);oled.setTextSize(1);
}
#include "ui_icons.h"

// Shared four-row viewport: content y=10..52, footer begins at 54.
constexpr int listRows=4;
int listStart(int selected,int count){return constrain(selected-listRows+1,0,max(0,count-listRows));}
void drawScrollTrack(int start,int count){
  if(count<=listRows)return;
  constexpr int top=11, height=41;
  const int thumb=height*listRows/count;
  oled.drawFastVLine(126,top,height,1);
  oled.fillRect(124,top+start*(height-thumb)/(count-listRows),4,thumb,1);
}
void drawListRow(int row,const char* label,bool selected,const uint8_t* icon=nullptr){
  const int y=12+10*row;
  if(!icon){drawMenuRow(y,label,selected,1,121);return;}
  if(selected)oled.fillRect(1,y-1,121,10,1);
  const auto ink=selected?SSD1306_BLACK:SSD1306_WHITE;
  oled.drawBitmap(4,y,icon,8,8,ink);
  oled.setTextColor(ink);textAt(16,y,label,17);oled.setTextColor(SSD1306_WHITE);
}
void drawDialogPanel(){oled.drawRect(0,10,128,44,1);}

template<class Label, class Icon>
void drawMenuList(int selected,int count,Label label,Icon icon){
  const int start=listStart(selected,count);
  for(int row=0;row<listRows&&row+start<count;++row){
    const int index=row+start;
    drawListRow(row,label(index),index==selected,icon(index));
  }
  drawScrollTrack(start,count);
}
template<class Label>
void drawMenuList(int selected,int count,Label label){
  drawMenuList(selected,count,label,[](int)->const uint8_t*{return nullptr;});
}
