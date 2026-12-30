#include "buttons.h"
namespace {
using namespace Buttons;
constexpr bool debounceAndFence(){
  State s{};bool blocked=true;
  advance(s,blocked,Up,true,0,100);
  if(s.pressed||!blocked)return false;
  advance(s,blocked,Up,false,101,120);
  advance(s,blocked,Up,true,121,122);
  advance(s,blocked,Up,false,123,158);
  if(blocked||s.released)return false;
  advance(s,blocked,Up,true,160,194);
  if(s.pressed)return false;
  advance(s,blocked,Up,false,195,230);
  if(s.released)return false;
  advance(s,blocked,Up,true,231,266);
  if(!s.pressed)return false;
  advance(s,blocked,Up,false,270,304);
  if(s.released)return false;
  advance(s,blocked,Up,true,305,307);
  advance(s,blocked,Up,false,309,344);
  return s.released&&!s.held&&!s.sent;
}
constexpr bool gesture(Action key,uint32_t limit){
  for(unsigned longPress=0;longPress<2;++longPress){
    State s{};bool blocked=false;
    const uint32_t downAt=UINT32_MAX-50;
    advance(s,blocked,key,true,downAt,downAt+35);
    if(!s.pressed)return false;
    const uint32_t upAt=downAt+limit-1+longPress;
    // No foreground update during the hold; ISR supplied the release time.
    advance(s,blocked,key,false,upAt,upAt+200);
    if(!s.released||s.held!=bool(longPress)||s.sent!=bool(longPress))return false;
    advance(s,blocked,key,false,upAt,upAt+201);
    if(s.held||s.released)return false;
  }
  State s{};bool blocked=false;
  advance(s,blocked,key,true,0,35);
  advance(s,blocked,key,true,0,limit);
  if(!s.held)return false;
  advance(s,blocked,key,false,limit+1,limit+36);
  return s.released&&s.sent&&!s.held;
}
static_assert(debounceAndFence(),"Button debounce and startup fence");
static_assert(gesture(Ok,okHold)&&gesture(Left,hold)&&gesture(Right,hold),"Button timing and rollover");
}

namespace {
constexpr bool directionDoesNotRepeat(Buttons::Action key){
  using namespace Buttons;
  State s{};bool blocked=false;
  advance(s,blocked,key,true,10,10+debounce);
  if(!s.pressed)return false;
  advance(s,blocked,key,true,10,10+okHold+hold);
  if(s.pressed||s.held||s.sent||s.released)return false;
  advance(s,blocked,key,false,3000,3000+debounce);
  return s.released&&!s.held&&!s.sent&&!shortAction(key,s);
}
static_assert(directionDoesNotRepeat(Buttons::Up)&&directionDoesNotRepeat(Buttons::Down),
              "Directional repeat does not synthesize a new press");
}

namespace {
constexpr Buttons::State press{true,true,true,false,false,false};
constexpr Buttons::State release{false,false,false,true,false,false};
constexpr Buttons::State longRelease{false,false,false,true,false,true};
static_assert(Buttons::shortAction(Buttons::Up,press)&&!Buttons::shortAction(Buttons::Up,release));
static_assert(Buttons::shortAction(Buttons::Ok,release)&&!Buttons::shortAction(Buttons::Ok,longRelease));
static_assert(Buttons::shortAction(Buttons::Left,release)&&!Buttons::shortAction(Buttons::Left,longRelease));
static_assert(!Buttons::shortAction(Buttons::Back,release));
}

static_assert(Buttons::pins[Buttons::Up]==10 && Buttons::pins[Buttons::Down]==11 &&
              Buttons::pins[Buttons::Left]==5 && Buttons::pins[Buttons::Right]==7 &&
              Buttons::pins[Buttons::Ok]==12);
static_assert(Buttons::logicalAction(Buttons::Ok,true)==Buttons::Back &&
              Buttons::logicalAction(Buttons::Ok,false)==Buttons::Ok &&
              Buttons::logicalAction(Buttons::Left,true)==Buttons::Left &&
              Buttons::logicalAction(Buttons::Right,false)==Buttons::Right);
static_assert(!Buttons::multiKey(0)&&!Buttons::multiKey(1u<<Buttons::Ok)&&
              Buttons::multiKey((1u<<Buttons::Ok)|(1u<<Buttons::Down)));

namespace {
constexpr bool independentPresses(){
  using namespace Buttons;
  State up{}, ok{};
  bool upBlocked=false, okBlocked=false;
  const uint32_t t=UINT32_MAX-100;
  advance(up,upBlocked,Up,true,t,t+35);
  advance(ok,okBlocked,Ok,true,t+5,t+40);
  if(!shortAction(Up,up)||!ok.pressed||shortAction(Ok,ok))return false;
  advance(ok,okBlocked,Ok,false,t+60,t+95);
  if(!shortAction(Ok,ok))return false;
  advance(up,upBlocked,Up,true,t,t+2000);
  return !up.held&&!shortAction(Up,up);
}
static_assert(independentPresses(),"Independent gestures across rollover");
constexpr bool holdRejectsUnstableEdge(){
  using namespace Buttons;
  State s{};bool blocked=false;
  advance(s,blocked,Ok,true,0,35);
  advance(s,blocked,Ok,true,okHold-1,okHold);
  if(s.held)return false;
  advance(s,blocked,Ok,false,okHold+1,okHold+1+debounce);
  return s.held&&s.released&&!shortAction(Ok,s);
}
static_assert(holdRejectsUnstableEdge(),"OK hold requires a debounced sample");
}

namespace {
using namespace Buttons;
static_assert(fenceBlocks(true,false,false,false,0));
static_assert(!fenceBlocks(false,true,false,false,0));
static_assert(fenceBlocks(false,true,false,true,debounce-1));
static_assert(!fenceBlocks(false,true,true,true,debounce));
constexpr bool pageFenceAndOneShot(){
  const uint32_t t=UINT32_MAX-20;
  State s{};
  bool blocked=fenceBlocks(true,false,false,false,0);
  advance(s,blocked,Ok,true,t,t+okHold);
  if(s.pressed||s.held||!blocked)return false;
  const auto release=t+okHold+1;
  advance(s,blocked,Ok,false,release,release+debounce);
  if(blocked||s.released||s.held)return false;
  const auto press=release+debounce+1;
  advance(s,blocked,Ok,true,press,press+debounce);
  if(!s.pressed)return false;
  unsigned longEvents=0;
  for(unsigned i=0;i<8;++i){
    advance(s,blocked,Ok,true,press,press+okHold+i);
    longEvents+=s.held;
  }
  if(longEvents!=1)return false;
  blocked=fenceBlocks(s.raw,true,blocked,s.down,okHold+7);
  s=State{};
  const auto up=press+okHold+8;
  advance(s,blocked,Ok,false,up,up+debounce-1);
  if(!blocked||s.released)return false;
  advance(s,blocked,Ok,true,up+debounce,up+debounce+1);
  if(!blocked||s.pressed)return false;
  const auto stableUp=up+debounce+2;
  advance(s,blocked,Ok,false,stableUp,stableUp+debounce);
  return !blocked&&!s.released&&!s.held&&!shortAction(Ok,s);
}
static_assert(pageFenceAndOneShot());
}

namespace {
using namespace Buttons;
constexpr bool shortActionsAtBoundaries(){
  for(auto key:physical){
    State s{};bool blocked=false;
    const uint32_t t=UINT32_MAX-10;
    advance(s,blocked,key,true,t,t+debounce-1);
    if(s.pressed||shortAction(key,s))return false;
    advance(s,blocked,key,true,t,t+debounce);
    const bool direction=key==Up||key==Down;
    if(!s.pressed||shortAction(key,s)!=direction)return false;
    const auto up=t+debounce+1;
    advance(s,blocked,key,false,up,up+debounce-1);
    if(s.released||shortAction(key,s))return false;
    advance(s,blocked,key,false,up,up+debounce);
    if(!s.released||shortAction(key,s)==direction||s.held)return false;
    advance(s,blocked,key,false,up,up+debounce+1);
    if(s.released||shortAction(key,s))return false;
  }
  return true;
}
static_assert(shortActionsAtBoundaries());
static_assert(routeFenceBlocks(true,true,false,false,0));
static_assert(!routeFenceBlocks(true,false,false,false,0));
static_assert(routeFenceBlocks(false,false,true,false,debounce-1));
static_assert(!routeFenceBlocks(false,false,true,false,debounce));
constexpr bool chordQuarantine(){
  bool chord=false;
  constexpr unsigned a=1u<<Ok,b=1u<<Down;
  return !rejectChord(chord,a,false)&&rejectChord(chord,a|b,false)&&
    rejectChord(chord,b,false)&&rejectChord(chord,0,false)&&
    rejectChord(chord,0,true)&&!rejectChord(chord,a,false);
}
static_assert(chordQuarantine());
}
