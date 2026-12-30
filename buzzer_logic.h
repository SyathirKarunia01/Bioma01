#pragma once
#include <stdint.h>

namespace Buzzer {
enum class Phase { Idle, Sound, Silence };
namespace Detail {
struct Engine {
  static constexpr uint32_t maxPulseMs = 5000;
  static constexpr uint32_t alarmPeriodMs = 500, alarmSoundMs = 300;
  bool silent = true;
  Phase phase = Phase::Idle;
  uint32_t cycleAt = 0, pulseAt = 0, pulseMs = 0;
  bool gamePulse = false;

  constexpr bool sounding() const {
    return !silent && (phase == Phase::Sound || (phase == Phase::Idle && pulseMs != 0));
  }
  constexpr void clearPulse() { pulseAt = pulseMs = 0; gamePulse = false; }
  constexpr void off() { phase = Phase::Idle; cycleAt = 0; clearPulse(); }
  constexpr void setSilent(bool enabled) { if (enabled) off(); silent = enabled; }
  constexpr void stopAlarm() { phase = Phase::Idle; cycleAt = 0; }
  constexpr void startAlarm(uint32_t now) {
    if (silent || phase != Phase::Idle) return;
    clearPulse(); cycleAt = now; phase = Phase::Sound;
  }
  constexpr void update(uint32_t now) {
    if (silent || phase == Phase::Idle) {
      if (pulseMs && uint32_t(now - pulseAt) >= pulseMs) clearPulse();
      return;
    }
    const uint32_t elapsed = now - cycleAt;
    const uint32_t offset = elapsed % alarmPeriodMs;
    // Keep the epoch close to now, preserving phase across millis rollover.
    cycleAt += elapsed - offset;
    phase = offset < alarmSoundMs ? Phase::Sound : Phase::Silence;
  }
  constexpr void notify(uint32_t now, uint32_t duration, bool game) {
    update(now);
    if (silent || phase != Phase::Idle || !duration || duration > maxPulseMs) return;
    // No queue or extension. Only a general notification may replace a game pulse.
    if (pulseMs && (!gamePulse || game)) return;
    pulseAt = now; pulseMs = duration; gamePulse = game;
  }
  constexpr void stopGame() { if (gamePulse) clearPulse(); }
};
}
}
