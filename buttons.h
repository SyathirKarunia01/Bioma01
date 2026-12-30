#pragma once
#include <stdint.h>
#define BTN1_PIN 10
#define BTN2_PIN 11
#define BTN3_PIN 12
#define BTN4_PIN 5
#define BTN6_PIN 7
namespace Buttons {
// Logical BACK has no GPIO: the active input router generates it.
enum Action { Up, Down, Ok, Back, Left, Right };
constexpr Action physical[]={Up,Down,Ok,Left,Right};
constexpr uint8_t pins[]={BTN1_PIN,BTN2_PIN,BTN3_PIN,0,BTN4_PIN,BTN6_PIN};
constexpr uint32_t debounce=35, hold=700, okHold=1500;
constexpr const char* labels[]={"UP","DOWN","OK","BACK","LEFT","RIGHT"};
struct State {
  bool raw=false, down=false, pressed=false, released=false, held=false, sent=false;
  uint32_t changed=0, started=0;
};
// Directional keys dispatch on press; OK and side keys on short release.
constexpr bool shortAction(int key,const State& s){
 switch(key){
 case Up:case Down:return s.pressed;
 case Ok:case Left:case Right:return s.released&&!s.sent;
 default:return false;
 }
}
// event is the last recorded event for this key, not a per-frame flag.
struct Diagnostic { uint32_t shortCount=0,longCount=0; const char* event="NONE"; };
extern Diagnostic diagnostic[6];
extern State state[6];
extern bool startupPress[6];
extern bool logging;
extern int last;
extern const char* event;
constexpr Action logicalAction(Action key,bool held){return key==Ok&&held?Back:key;}
constexpr bool multiKey(unsigned mask){return mask&&(mask&(mask-1));}
constexpr bool fenceBlocks(bool raw,bool route,bool blocked,bool down,uint32_t age){
  return raw||(route&&(blocked||down)&&age<debounce);
}
// held is a one-frame event; sent stays set through the debounced release.
constexpr void advance(State& s, bool& blocked, Action key, bool raw,
                       uint32_t edgeAt, uint32_t now) {
  s.pressed=s.released=s.held=false;
  s.raw=raw;
  s.changed=edgeAt;
  if(blocked){
    if(!raw&&now-edgeAt>=debounce)blocked=false;
    return;
  }
  const bool stable=now-edgeAt>=debounce;
  const uint32_t limit=key==Ok?okHold:hold;
  if(!s.down&&raw&&stable){
    s.down=s.pressed=true;
    s.started=edgeAt;
    s.sent=false;
  }
  if(key!=Up&&key!=Down&&s.down&&!s.sent&&
     stable&&(raw?now:edgeAt)-s.started>=limit)s.held=s.sent=true;
  if(s.down&&!raw&&stable){s.down=false;s.released=true;}
}
// If raw presses overlap in a sampled frame, cancel all pending gestures.
// Quarantine the chord until every physical key is stably released. An
// action dispatched in a prior frame cannot be taken back.
constexpr bool rejectChord(bool& quarantined,unsigned rawMask,bool allReleased){
  if(multiKey(rawMask))quarantined=true;
  if(!quarantined)return false;
  if(allReleased)quarantined=false;
  return true;
}
// A fence captures keys already observed by the router, not a fresh edge
// arriving while the router handles an unrelated action.
constexpr bool routeFenceBlocks(bool raw,bool wasRaw,bool blocked,bool down,uint32_t age){
  return raw?(wasRaw||blocked||down):fenceBlocks(false,true,blocked,down,age);
}
// Foreground APIs and exposed state belong to the Arduino setup/loop task.
// Timestamps are recent samples of the same millis() clock as the ISR.
void buttonsInit();
void buttonsUpdate(uint32_t now);
void discardStartupPresses(uint32_t now);
void fence(uint32_t now);
void toggleLogging();
void logDispatch(Action key, Action action, bool held, const char* route);
struct NavRecord { uint32_t at; int fromPage,toPage,fromView,toView; int key; const char* event; const char* cause; int game,ai; };
extern NavRecord navLog[24];
extern uint8_t navHead;
void recordNav(const NavRecord& r);
// Loop task only (including direct navLog/navHead access). Oldest first.
// Returned strings remain valid until their slot is reused.
bool readNav(unsigned index, NavRecord& out);
}
