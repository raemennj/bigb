#include "StoopSynth.h"

// ══════════════════════════════════════════════════════════════════════════
// StoopStep
// ══════════════════════════════════════════════════════════════════════════

StoopStep::StoopStep(uint8_t pin, unsigned long cooldownMs, uint8_t hysteresis)
    : _pin(pin),
      _cooldownMs(cooldownMs),
      _hysteresis(hysteresis),
      _ambientLevel(0),
      _threshold(0),
      _index(-1),
      _inCooldown(false),
      _lastTriggerTime(0),
      _brokenCount(0),
      _clearCount(0),
      _wasCleared(false),
      _pendingRetrigger(false)
{}

// ── Calibration ────────────────────────────────────────────────────────────
// Reads the laser level averaged over `samples` readings.
// Sets the trigger threshold at 70 % of that level: if the LDR drops below
// this value the beam is considered broken.
// delay() is acceptable here because calibrate() runs only once in setup().
void StoopStep::calibrate(uint8_t samples) {
    long sum = 0;
    for (uint8_t i = 0; i < samples; i++) {
        sum += analogRead(_pin);
        delay(10);
    }
    _ambientLevel = (int)(sum / samples);
    _threshold    = (int)(_ambientLevel * 0.70f);
}

// ── Internal fire helper ───────────────────────────────────────────────────
bool StoopStep::_fire(unsigned long now) {
    _lastTriggerTime  = now;
    _inCooldown       = true;
    _wasCleared       = false;
    _pendingRetrigger = false;
    _brokenCount      = 0;
    _clearCount       = 0;
    return true;
}

// ── Non-blocking update ────────────────────────────────────────────────────
// State machine with two states: READY and COOLDOWN.
//
// READY:
//   confirmedBroken → fire trigger, enter COOLDOWN
//
// COOLDOWN:
//   • Tracks whether beam cleared (with hysteresis) and re-broke.
//   • On cooldown expiry:
//       – pendingRetrigger set → Instant-Restart: fire immediately, reset cooldown.
//       – otherwise           → return to READY.
bool StoopStep::update() {
    int           reading   = analogRead(_pin);
    bool          rawBroken = (reading < _threshold);
    unsigned long now       = millis();

    // ── Update hysteresis counters (each counter caps at _hysteresis) ──
    if (rawBroken) {
        if (_brokenCount < _hysteresis) _brokenCount++;
        _clearCount = 0;
    } else {
        if (_clearCount < _hysteresis) _clearCount++;
        _brokenCount = 0;
    }

    bool confirmedBroken = (_brokenCount >= _hysteresis);
    bool confirmedClear  = (_clearCount  >= _hysteresis);

    // ── READY ──────────────────────────────────────────────────────────
    if (!_inCooldown) {
        if (confirmedBroken) return _fire(now);
        return false;
    }

    // ── COOLDOWN ───────────────────────────────────────────────────────
    // Track clear/re-break for Instant-Restart detection
    if (confirmedClear)  _wasCleared = true;
    if (_wasCleared && confirmedBroken) _pendingRetrigger = true;

    if (now - _lastTriggerTime >= _cooldownMs) {
        if (_pendingRetrigger) {
            // Instant-Restart: beam was cleared then re-broken during cooldown.
            // Fire immediately now that cooldown has elapsed.
            return _fire(now);
        }
        // Cooldown elapsed with no re-trigger event – return to READY.
        _inCooldown  = false;
        _wasCleared  = false;
        _brokenCount = 0;
        _clearCount  = 0;
    }

    return false;
}

// ══════════════════════════════════════════════════════════════════════════
// StoopSynth – static member definitions
// ══════════════════════════════════════════════════════════════════════════

Direction     StoopSynth::direction      = DIR_NONE;
Velocity      StoopSynth::velocity       = VEL_NONE;
unsigned long StoopSynth::runThresholdMs = 400UL;
int8_t        StoopSynth::_prevIndex     = -1;
unsigned long StoopSynth::_prevTime      = 0UL;

void StoopSynth::notifyTrigger(int8_t stepIndex) {
    unsigned long now = millis();

    if (_prevIndex < 0) {
        // First event this session – direction and velocity are undefined.
        direction = DIR_NONE;
        velocity  = VEL_NONE;
    } else {
        // Direction: compare index to the previous triggered step.
        // Convention: lower index = bottom of staircase.
        if      (stepIndex > _prevIndex) direction = DIR_UP;
        else if (stepIndex < _prevIndex) direction = DIR_DOWN;
        else                             direction = DIR_NONE; // same step re-triggered

        // Velocity: time between the two most recent step events.
        unsigned long delta = now - _prevTime;
        velocity = (delta < runThresholdMs) ? VEL_RUNNING : VEL_WALKING;
    }

    _prevIndex = stepIndex;
    _prevTime  = now;
}

void StoopSynth::reset() {
    direction  = DIR_NONE;
    velocity   = VEL_NONE;
    _prevIndex = -1;
    _prevTime  = 0UL;
}
