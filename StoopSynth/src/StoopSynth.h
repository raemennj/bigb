#ifndef STOOPSYNTH_H
#define STOOPSYNTH_H

#include <Arduino.h>

// ── Global context enumerations ────────────────────────────────────────────

enum Direction { DIR_NONE, DIR_UP, DIR_DOWN };
enum Velocity  { VEL_NONE, VEL_WALKING, VEL_RUNNING };

// ── StoopStep ──────────────────────────────────────────────────────────────
// One instance per laser/LDR stair step.
//
// Constructor args:
//   pin        – analog pin wired to the LDR
//   cooldownMs – minimum milliseconds between successive triggers
//   hysteresis – consecutive matching readings required to confirm a state change;
//                increase to filter sensor noise (typical range 2–8)

class StoopStep {
public:
    StoopStep(uint8_t pin, unsigned long cooldownMs, uint8_t hysteresis);

    // Sample the ambient/laser level and derive the trigger threshold.
    // Must be called in setup() before the first update().
    // samples: number of analog reads to average (default 20, uses delay() – OK here).
    void calibrate(uint8_t samples = 20);

    // Non-blocking scan. Call every loop() iteration.
    // Returns true exactly once per trigger event.
    bool update();

    // Assign a logical index so StoopSynth can compute direction.
    void   setIndex(int8_t index) { _index = index; }
    int8_t getIndex()       const { return _index;  }
    int    getThreshold()   const { return _threshold; }
    int    getAmbient()     const { return _ambientLevel; }

private:
    uint8_t       _pin;
    unsigned long _cooldownMs;
    uint8_t       _hysteresis;

    int           _ambientLevel;
    int           _threshold;
    int8_t        _index;

    // State machine
    bool          _inCooldown;        // true while cooldown window is active
    unsigned long _lastTriggerTime;
    uint8_t       _brokenCount;       // consecutive readings below threshold
    uint8_t       _clearCount;        // consecutive readings above threshold
    bool          _wasCleared;        // beam cleared at least once since last trigger
    bool          _pendingRetrigger;  // beam re-broken during cooldown (instant-restart flag)

    // Shared fire action – records timestamp, resets counters, returns true
    bool _fire(unsigned long now);
};

// ── StoopSynth ────────────────────────────────────────────────────────────
// Stateless helper with static members that track the last two trigger events
// to derive direction and velocity across all steps.

class StoopSynth {
public:
    // Updated by notifyTrigger(); read these in your sketch.
    static Direction     direction;
    static Velocity      velocity;

    // Time-delta threshold: if two consecutive steps fire faster than this,
    // velocity is VEL_RUNNING. Adjust to taste (default 400 ms).
    static unsigned long runThresholdMs;

    // Call this inside your triggered-step block, passing the step's index.
    static void notifyTrigger(int8_t stepIndex);

    // Optional: call after a long idle period to clear stale direction/velocity.
    static void reset();

private:
    static int8_t        _prevIndex;
    static unsigned long _prevTime;
};

#endif // STOOPSYNTH_H
