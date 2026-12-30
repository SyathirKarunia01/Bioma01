#include <Arduino.h>
#include <driver/gpio.h>
#include "buzzer.h"

namespace Buzzer {
namespace {
Detail::Engine engine;
bool initialized = false, lastOutput = false;
constexpr int offLevel = BUZZER_ACTIVE_LOW ? HIGH : LOW;
void writeOutput() {
  const bool on = engine.sounding();
  if (!initialized || on == lastOutput) return;
  digitalWrite(BUZZER_PIN, on ? !offLevel : offLevel);
  lastOutput = on;
}
}
const Phase& phase = engine.phase;
const uint32_t& pulseMs = engine.pulseMs;
bool isSilent() { return engine.silent; }
// Foreground only. Refresh deadlines before driving a pin outside the loop tick.
void applyOutput() { engine.update(millis()); writeOutput(); }
void buzzerOff() { engine.off(); applyOutput(); }
void buzzerAlarmStop() { engine.stopAlarm(); applyOutput(); }
void setSilent(bool enabled) { engine.setSilent(enabled); applyOutput(); }
// The legacy ON entry point is a bounded general notification, never a latch.
void buzzerOn() { notify(millis(), 100); }
void buzzerInit() {
  engine = {};
  // Preload the GPIO latch before enabling its output driver.
  gpio_set_level(static_cast<gpio_num_t>(BUZZER_PIN), offLevel);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, offLevel);
  lastOutput = false;
  initialized = true;
}
void buzzerAlarmStart(uint32_t now) { if (initialized) engine.startAlarm(now); applyOutput(); }
void notify(uint32_t now, uint32_t duration, bool game) {
  // An active alarm owns both phases; do not run its clock backwards
  // if this caller is passing a timestamp captured earlier in the frame.
  if (initialized && engine.phase == Phase::Idle) engine.notify(now, duration, game);
  applyOutput();
}
// Stop only the notification owned by the caller, never an alarm.
void stopNotification(uint32_t startedAt, uint32_t duration) {
  if (duration && engine.phase == Phase::Idle && !engine.gamePulse &&
      engine.pulseAt == startedAt && engine.pulseMs == duration) {
    engine.clearPulse(); applyOutput();
  }
}
void stopGamePulse() { engine.stopGame(); applyOutput(); }
void buzzerUpdate(uint32_t now) { engine.update(now); writeOutput(); }
}
