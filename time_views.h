#pragma once
namespace TimeTools {
void drawTimeValue(int y,const char* text){
  drawInstrument(y,text);
}
void formatTimer(char (&out)[12],uint32_t s){snprintf(out,sizeof out,"%02u:%02u:%02u",unsigned(s/3600),unsigned(s/60%60),unsigned(s%60));}
void formatWatch(char (&out)[24],uint64_t ms,bool precise){
  snprintf(out,sizeof out,precise?"%02llu:%02u.%03u":"%02llu:%02u.%02u",
      (unsigned long long)(ms/60000),unsigned(ms/1000%60),unsigned(precise?ms%1000:ms/10%100));
}
void timerDrawNotification(uint32_t now){
  char value[12];formatTimer(value,duration/1000);
  drawStatusBar("TIMER","DONE");bool flash=(now-finishedAt)<2400&&((now-finishedAt)/300)%2;
  drawSelectionBox(2,11,124,18,flash);oled.setTextColor(flash?SSD1306_BLACK:SSD1306_WHITE);
  drawTimeValue(12,"TIME UP!");oled.setTextColor(SSD1306_WHITE);centered(32,value);
  const char* labels[]={"STOP","RESTART","BACK"};
  for(int j=0;j<3;++j)drawKey((j==0?1:j==1?42:89),42,(j==1?44:38),11,labels[j],choice==j);
  NavHint::menu();
}
void timerDrawPage(uint32_t now){
  if(timer==Done){timerDrawNotification(now);return;}
  drawStatusBar("TIMER",label(timer));char value[12];
  if(timerPanel==Presets){
    centered(13,"SELECT PRESET");
    if(preset<presetCount){formatTimer(value,presets[preset]);drawTimeValue(25,value);}else drawTimeValue(25,"CUSTOM");
    char position[8];snprintf(position,sizeof position,"%d/%d",preset+1,presetCount+1);centered(44,position);
    NavHint::menu();return;
  }
  if(timerPanel==Edit){
    oled.fillRect(0,0,128,10,SSD1306_BLACK);
    drawStatusBar("TIMER SETTINGS","");
    const char* fields[]={"HOURS","MIN","SEC"};
    for(int j=0;j<3;++j){
      const int x=1+43*j;
      textAt(x,12,fields[j]);
      char number[4];snprintf(number,sizeof number,"%02u",unsigned(values[j]));
      drawKey(x,21,40,14,number,j==field);
    }
    bool valid=values[0]||values[1]||values[2];
    drawKey(8,38,53,14,valid?"START":"SET >0",field==3);
    drawKey(67,38,53,14,"BACK",field==4);
    drawMenuFooter(Layout::tr("BACK = HOLD OK","BACK = HOLD OK"));return;
  }
  if(timerPanel==Confirm){
    centered(14,"RESET OR CANCEL?");drawKey(8,28,53,16,"RESET",choice==0);drawKey(67,28,53,16,"CANCEL",choice==1);
    NavHint::menu();return;
  }
  drawPanel();formatTimer(value,(remaining+999)/1000);drawTimeValue(15,value);
  char total[12],cmd[22];formatTimer(total,duration/1000);snprintf(cmd,sizeof cmd,"OK %s / %s",Layout::translate(action(timer)),total);centered(35,cmd);
  oled.drawRect(8,46,112,5,1);
  const int completed=(uint64_t(duration-remaining)*110)/duration;
  if(completed)oled.fillRect(9,47,completed,3,1);
  drawMenuFooter("BACK = HOLD OK");
}
void stopwatchDrawPage(){
  drawStatusBar("STOPWATCH",label(watch));char value[24];
  if(watchPanel==Laps){
    if(!count)centered(25,"NO LAPS YET");
    else {older=min(older,int(count)-1);const Lap& lap=laps[(next+capacity-1-older)%capacity];
      char line[22];snprintf(line,sizeof line,"LAP #%lu %d/%u",(unsigned long)lap.number,older+1,unsigned(count));centered(13,line);
      formatWatch(value,lap.split,true);textAt(3,26,"LAP");textAt(38,26,value,15);
      formatWatch(value,lap.total,true);textAt(3,39,"TOTAL");textAt(38,39,value,15);}
    drawMenuFooter(Layout::tr("^v Putaran; OK Tutup","^v Laps; OK Close"));return;
  }
  if(watchPanel==Confirm){centered(19,"CLEAR TIME AND LAPS?");drawKey(37,32,54,16,"RESET",true);drawMenuFooter("BACK = HOLD OK");return;}
  drawPanel();formatWatch(value,elapsed,true);drawTimeValue(15,value);
  char cmd[22];snprintf(cmd,sizeof cmd,"OK %s%s",Layout::translate(action(watch)),watch==Running?Layout::tr("; <:Lap","; <:Lap"):"");centered(38,cmd);
  drawMenuFooter("BACK = HOLD OK");
}
}
