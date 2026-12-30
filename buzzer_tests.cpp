#include "buzzer_logic.h"
namespace {
using Buzzer::Detail::Engine;
using Buzzer::Phase;
constexpr bool pulses() {
  Engine e;
  e.notify(0, 50, false);
  if (e.sounding()) return false;
  e.setSilent(false);
  e.notify(0, 0, false);
  e.notify(0, 5001, false);
  if (e.sounding()) return false;
  const uint32_t durations[] = {50, 100, 500, 5000};
  for (auto duration : durations) {
    constexpr uint32_t start = UINT32_MAX - 20;
    e.notify(start, duration, true);
    e.notify(start + 10, 100, true);
    e.update(start + duration - 1);
    if (!e.sounding() || !e.gamePulse) return false;
    e.update(start + duration);
    if (e.sounding() || e.gamePulse) return false;
  }
  e.notify(6000, 100, true);
  e.notify(6001, 50, false);
  e.stopGame();
  if (!e.sounding() || e.gamePulse) return false;
  e.setSilent(true); e.setSilent(false);
  if (e.sounding()) return false;
  e.notify(7000, 50, true); e.stopGame();
  return !e.sounding() && !e.gamePulse;
}
constexpr bool alarm() {
  Engine e;
  constexpr uint32_t start = UINT32_MAX - 50;
  e.setSilent(false);
  e.notify(start, 500, true); e.startAlarm(start);
  e.stopGame(); e.notify(start + 5, 50, false);
  if (!e.sounding() || e.pulseMs || e.gamePulse) return false;
  e.update(start + 299);
  if (!e.sounding()) return false;
  e.update(start + 300); e.startAlarm(start + 301);
  if (e.sounding() || e.phase != Phase::Silence) return false;
  e.update(start + 500);
  if (!e.sounding()) return false;
  e.update(start + 6830);
  if (e.sounding() || e.phase != Phase::Silence) return false;
  e.stopAlarm();
  if (e.phase != Phase::Idle) return false;
  e.startAlarm(start + 7000); e.setSilent(true); e.setSilent(false);
  return !e.sounding() && e.phase == Phase::Idle;
}
constexpr bool priorityAndDeadlines() {
  Engine e;
  e.startAlarm(0);
  if (e.phase != Phase::Idle || e.sounding()) return false;
  e.setSilent(false);
  e.notify(10, 100, false);
  e.notify(20, 200, false);
  e.notify(30, 300, true);
  e.stopAlarm();
  if (!e.sounding() || e.pulseAt != 10 || e.pulseMs != 100 || e.gamePulse) return false;
  e.notify(110, 0, false);
  if (e.sounding() || e.pulseAt || e.pulseMs) return false;
  e.notify(120, 500, true);
  e.notify(130, 200, true);
  if (e.pulseAt != 120 || e.pulseMs != 500 || !e.gamePulse) return false;
  e.notify(140, 20, false);
  e.stopGame();
  if (e.pulseAt != 140 || e.pulseMs != 20 || e.gamePulse) return false;
  e.startAlarm(150);
  e.notify(450, 100, false);
  if (e.phase != Phase::Silence || e.sounding() || e.pulseMs) return false;
  e.stopAlarm();
  e.update(650);
  return e.phase == Phase::Idle && !e.sounding() && !e.pulseMs;
}
static_assert(priorityAndDeadlines(), "Buzzer priority, ownership and exact deadlines");
static_assert(pulses(), "Buzzer pulse and mute vectors");
static_assert(alarm(), "Buzzer alarm phase and rollover vectors");
}
