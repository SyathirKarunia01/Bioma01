#include <Arduino.h>
#include <soc/gpio_reg.h>
#include <stdio.h>
#include <string.h>
#include "buttons.h"

namespace Buttons {
State state[6];
bool startupPress[6]{};
bool logging=false;
int last=-1;
const char* event="";
Diagnostic diagnostic[6]{};
namespace {
struct Sample { bool raw; uint32_t at; };
DRAM_ATTR Sample samples[6]{};
DRAM_ATTR portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
bool initialized=false;
bool chordQuarantined=false;
// Mutable DRAM arguments: the ISR never dereferences a flash lookup table.
struct Input { Action key; uint32_t mask; };
DRAM_ATTR Input inputs[sizeof physical/sizeof *physical]{};
constexpr bool validInputPins(){
  for(auto i:physical)if(pins[i]>=32)return false;
  return true;
}
static_assert(validInputPins(),"Buttons must use the low GPIO input register");
void ARDUINO_ISR_ATTR edge(void* arg){
  const auto& input=*static_cast<const Input*>(arg);
  portENTER_CRITICAL_ISR(&lock);
  samples[input.key]={(REG_READ(GPIO_IN_REG)&input.mask)==0,millis()};
  portEXIT_CRITICAL_ISR(&lock);
}
uint32_t snapshot(Sample (&frame)[6]){
  portENTER_CRITICAL(&lock);
  const uint32_t captured=millis();
  const uint32_t levels=REG_READ(GPIO_IN_REG);
  for(auto i:physical){
    const bool raw=(levels&(uint32_t{1}<<pins[i]))==0;
    if(raw!=samples[i].raw)samples[i]={raw,captured};
    frame[i]=samples[i];
  }
  portEXIT_CRITICAL(&lock);
  return captured;
}
// A GPIO edge can arrive between the caller's millis() and snapshot().
// Defer its debounce rather than treating unsigned underflow as stable time.
constexpr uint32_t frameEdge(uint32_t at,uint32_t now,uint32_t captured){
  return captured-at<captured-now?now:at;
}
static_assert(frameEdge(0,UINT32_MAX,1)==UINT32_MAX);
static_assert(frameEdge(UINT32_MAX-35,0,1)==UINT32_MAX-35);
void resetInput(uint32_t now,bool route){
  Sample frame[6]{};
  const auto captured=snapshot(frame);
  for(auto i:physical){
    const auto at=frameEdge(frame[i].at,now,captured);
    startupPress[i]=route
      ?routeFenceBlocks(frame[i].raw,state[i].raw,startupPress[i],state[i].down,now-at)
      :fenceBlocks(frame[i].raw,true,startupPress[i],state[i].down,now-at);
    state[i]=State{};
    state[i].raw=startupPress[i]&&frame[i].raw;
    state[i].changed=at;
  }
  state[Back]=State{};
  last=-1;event="";
}
constexpr unsigned capacity=24;
uint8_t count=0;
char navEvents[capacity][24]{},navCauses[capacity][64]{};
constexpr unsigned navIndex(unsigned head,unsigned size,unsigned index){
  return (head+capacity-size+index)%capacity;
}
constexpr bool ringRegression(){
  unsigned ring[capacity]{},head=0,size=0;
  for(unsigned i=0;i<capacity*3+5;++i){
    ring[head]=i;head=(head+1)%capacity;
    if(size<capacity)++size;
    for(unsigned n=0;n<size;++n)
      if(ring[navIndex(head,size,n)]!=i+1-size+n)return false;
  }
  return true;
}
static_assert(ringRegression());
// Best effort: don't wait for serial space on the input path.
void tryLine(const char* line,int size){
  if(size>0&&Serial.availableForWrite()>=size)
    Serial.write(reinterpret_cast<const uint8_t*>(line),size);
}
}
void discardStartupPresses(uint32_t now){resetInput(now,false);}
void fence(uint32_t now){resetInput(now,true);}
void buttonsInit(){
  if(initialized)return;
  initialized=true;
  unsigned slot=0;
  for(auto i:physical){
    pinMode(pins[i],INPUT_PULLUP);
    auto& input=inputs[slot++];
    input={i,uint32_t{1}<<pins[i]};
    attachInterruptArg(pins[i],edge,&input,CHANGE);
  }
  discardStartupPresses(millis());
  Serial.println("[BUTTON] B + Enter toggles diagnostics");
}
void toggleLogging(){
  logging=!logging;
  const char* line=logging?"[BUTTON] diagnostics ON\n":"[BUTTON] diagnostics OFF\n";
  tryLine(line,strlen(line));
}
void buttonsUpdate(uint32_t now){
  Sample frame[6]{};
  const auto captured=snapshot(frame);
  last=-1;event="";
  unsigned rawMask=0;
  bool allReleased=true;
  for(auto i:physical){
    frame[i].at=frameEdge(frame[i].at,now,captured);
    if(frame[i].raw)rawMask|=1u<<i;
    if(frame[i].raw||now-frame[i].at<debounce)allReleased=false;
  }
  if(rejectChord(chordQuarantined,rawMask,allReleased)){
    for(auto i:physical){
      state[i]=State{};
      state[i].raw=frame[i].raw;
      state[i].changed=frame[i].at;
      startupPress[i]=!allReleased;
    }
    return;
  }
  for(auto i:physical){
    auto& s=state[i];
    advance(s,startupPress[i],i,frame[i].raw,frame[i].at,now);
    auto emit=[&](const char* type){
      last=i;event=type;diagnostic[i].event=type;
      if(logging){
        char line[160];
        const int n=snprintf(line,sizeof line,"[BUTTON] %s GPIO%u raw=%s stable=%s t=%lu start=%lu %s\n",
        labels[i],pins[i],s.raw?"LOW":"HIGH",s.down?"LOW":"HIGH",
        (unsigned long)now,(unsigned long)s.started,type);
        if(n<int(sizeof line))tryLine(line,n);
      }
    };
    if(s.pressed)emit("PRESSED");
    if(s.held){++diagnostic[i].longCount;emit("LONG PRESS");}
    if(s.released)emit("RELEASED");
    if(shortAction(i,s)){++diagnostic[i].shortCount;emit("SHORT PRESS");}
  }
}
void logDispatch(Action key, Action action, bool held, const char* route){
  if(!logging||unsigned(key)>=6||unsigned(action)>=6)return;
  char line[128];
  const int n=snprintf(line,sizeof line,"[BUTTON] %s CONSUMED %s -> %s route=%s\n",
    labels[key],held?"LONG":"SHORT",labels[action],route?route:"");
  if(n<int(sizeof line))tryLine(line,n);
}
NavRecord navLog[capacity]{};
uint8_t navHead=0;
void recordNav(const NavRecord& r){
  // Format into temporaries first: r may refer to the slot being overwritten.
  char text[sizeof *navEvents],cause[sizeof *navCauses];
  snprintf(text,sizeof text,"%s",r.event?r.event:"");
  snprintf(cause,sizeof cause,"%s",r.cause?r.cause:"");
  auto& stored=navLog[navHead];
  stored=r;
  memcpy(navEvents[navHead],text,strlen(text)+1);
  memcpy(navCauses[navHead],cause,strlen(cause)+1);
  stored.event=navEvents[navHead];stored.cause=navCauses[navHead];
  navHead=(navHead+1)%capacity;
  if(count<capacity)++count;
  char line[224];
  const int n=snprintf(line,sizeof line,"[NAV] %lu %d/%d -> %d/%d key=%s event=%s reason=%s game=%d ai=%d\n",
    (unsigned long)stored.at,stored.fromPage,stored.fromView,stored.toPage,stored.toView,
    unsigned(stored.key)<sizeof labels/sizeof *labels?labels[stored.key]:"NONE",
    stored.event,stored.cause,stored.game,stored.ai);
  if(n<int(sizeof line))tryLine(line,n);
}
bool readNav(unsigned index,NavRecord& out){
  if(index>=count)return false;
  out=navLog[navIndex(navHead,count,index)];return true;
}
}
