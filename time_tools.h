#pragma once
#include "buzzer.h"
namespace TimeTools {
enum State { Ready, Running, Paused, Done };
constexpr int timerPage=12, stopwatchPage=13;
constexpr uint8_t capacity=12;
constexpr uint32_t presets[]={10,30,60,300,600,1800,3600};
constexpr int presetCount=sizeof(presets)/sizeof(presets[0]);
constexpr uint32_t maxDuration=359999000;
State timer=Ready, watch=Ready;
uint32_t duration=10000, remaining=10000, timerAt, tickAt, finishedAt;
bool durationSavePending=false;
uint64_t elapsed, lastLap;
uint32_t lapNumber;
struct Lap { uint32_t number; uint64_t split,total; };
Lap laps[capacity];
uint8_t count, next;
enum Panel { Normal, Presets, Edit, Confirm, Laps };
Panel timerPanel=Normal, watchPanel=Normal;
int preset=0, field=0, values[3], choice=0, older=0;

void timerInit(uint32_t now){
  timerAt=tickAt=now;
  if(nvs){const uint32_t saved=prefs.getUInt("timer-ms",duration);
    if(saved>=1000 && saved<=maxDuration && saved%1000==0) duration=remaining=saved;}
  for(preset=0;preset<presetCount && presets[preset]*1000!=duration;++preset){}
}
void saveDuration(uint32_t ms){
  if(ms==duration&&!durationSavePending)return;
  duration=ms;
  durationSavePending=!nvs||prefs.putUInt("timer-ms",ms)!=sizeof(ms);
  if(durationSavePending)Serial.println("[SETTINGS] Timer duration not saved");
}
void timerReset(){ Buzzer::buzzerAlarmStop(); timer=Ready; remaining=duration; choice=0; }
void timerStart(uint32_t now){ timerReset(); timerAt=now; timer=Running; }
void timerUpdate(uint32_t now){
  if(timer!=Running)return;
  const uint32_t delta=now-timerAt;
  timerAt=now;
  if(delta>=remaining){remaining=0;timer=Done;Buzzer::buzzerAlarmStart(now);finishedAt=now;choice=0;timerPanel=Normal;}
  else remaining-=delta;
}
void timerPause(uint32_t now){timerUpdate(now);if(timer==Running)timer=Paused;}
void timerResume(uint32_t now){timerAt=now;timer=Running;}
void stopwatchUpdate(uint32_t now){if(watch==Running)elapsed+=uint32_t(now-tickAt);tickAt=now;}
void stopwatchResume(uint32_t now){tickAt=now;watch=Running;}
void stopwatchReset(){watch=Ready;elapsed=lastLap=0;lapNumber=0;count=next=0;}
void stopwatchStart(uint32_t now){stopwatchReset();stopwatchResume(now);}
void stopwatchPause(uint32_t now){stopwatchUpdate(now);watch=Paused;}
void stopwatchLap(uint32_t now){
  if(watch!=Running)return;
  stopwatchUpdate(now);laps[next]={++lapNumber,elapsed-lastLap,elapsed};lastLap=elapsed;
  next=(next+1)%capacity;if(count<capacity)++count;
}
const char* label(State s){switch(s){case Running:return "RUNNING";case Paused:return "PAUSED";case Done:return "TIME UP";default:return "READY";}}
const char* action(State s){return s==Running?"PAUSE":s==Paused?"RESUME":"START";}

// Returns true only when navigating back to the main carousel.
bool timerInput(int i,bool held,uint32_t now){
  if(held){timerPanel=Normal;return i==3;}
  if(timer==Done){
    if(i==0||i==1)choice=(choice+(i==0?2:1))%3;
    if(i==3)return true;
    if(i==2){if(choice==2)return true;if(choice==1)timerStart(now);else timerReset();}
    return false;
  }
  if(timerPanel==Confirm){
    if(i==0||i==1)choice=1-choice;
    if(i==3)timerPanel=Normal;
    if(i==2){timerPanel=Normal;const bool cancel=choice==1;timerReset();return cancel;}
    return false;
  }
  if(timerPanel==Presets){
    if(i==3)timerPanel=Normal;
    if(i==0||i==1||i>=4)preset=(preset+((i==0||i==4)?presetCount:1))%(presetCount+1);
    if(i==2){if(preset<presetCount){saveDuration(presets[preset]*1000);timerReset();timerPanel=Normal;}
      else {values[0]=duration/3600000;values[1]=duration/60000%60;values[2]=duration/1000%60;field=0;timerPanel=Edit;}}
    return false;
  }
  if(timerPanel==Edit){
    if(i==0||i==1)field=(field+(i==0?4:1))%5;
    if(i>=4 && field<3)values[field]=constrain(values[field]+(i==4?-1:1),0,field==0?99:59);
    if(i==3 || (i==2 && field==4))timerPanel=Presets;
    if(i==2){
      if(field<3)++field;
      else if(field==3){
        const uint32_t seconds=values[0]*3600UL+values[1]*60UL+values[2];
        if(seconds){saveDuration(seconds*1000);timerPanel=Normal;timerStart(now);}
      }
    }
    return false;
  }
  if(i==2){if(timer==Running)timerPause(now);else if(timer==Paused)timerResume(now);else timerStart(now);}
  if(i==3)return true;
  if(i==0&&timer!=Ready){timerPanel=Confirm;choice=0;}
  if(i>=4&&timer==Ready)timerPanel=Presets;
  return false;
}
bool stopwatchInput(int i,bool held,uint32_t now){
  if(held){watchPanel=Normal;return i==3;}
  if(watchPanel==Laps){if(i==2||i==3)watchPanel=Normal;
    if(count&&(i==0||i==1))older=constrain(older+(i==0?1:-1),0,int(count)-1);
    return false;}
  if(watchPanel==Confirm){if(i==2)stopwatchReset();if(i==2||i==3)watchPanel=Normal;return false;}
  if(i==3)return true;
  if(i==2){if(watch==Running)stopwatchPause(now);else if(watch==Paused)stopwatchResume(now);else stopwatchStart(now);}
  if(i==4)stopwatchLap(now);
  if(i==5){older=0;watchPanel=Laps;}
  if(i==0)watchPanel=Confirm;
  return false;
}
}
