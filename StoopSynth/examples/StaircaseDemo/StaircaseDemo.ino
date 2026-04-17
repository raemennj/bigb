/*
  StaircaseDemo.ino
  StoopSynth library – 4-step musical staircase example

  Wiring:
    Step 0 (bottom) – LDR on A0, audio module trigger on D4
    Step 1          – LDR on A1, audio module trigger on D5
    Step 2          – LDR on A2, audio module trigger on D6
    Step 3 (top)    – LDR on A3, audio module trigger on D7

  Each audio module is connected to a mixer.
  Direction UP  → plays from Folder 1 (e.g. major chords)
  Direction DOWN → plays from Folder 2 (e.g. minor chords)

  To use DFPlayer Mini instead of pulse pins, see the commented-out
  sections below and add the DFRobotDFPlayerMini library.
*/

#include <StoopSynth.h>

// ── Constants ──────────────────────────────────────────────────────────────

static const uint8_t  NUM_STEPS        = 4;
static const uint8_t  AUDIO_PIN[NUM_STEPS] = { 4, 5, 6, 7 };
static const unsigned long PULSE_MS    = 50;   // audio-trigger pulse width
static const unsigned long RUN_THRESH  = 350;  // ms; faster than this = RUNNING

// ── Step objects ───────────────────────────────────────────────────────────
//                           pin   cooldown(ms)  hysteresis(readings)
StoopStep steps[NUM_STEPS] = {
    StoopStep(A0, 600, 4),   // step 0 – bottom
    StoopStep(A1, 600, 4),   // step 1
    StoopStep(A2, 600, 4),   // step 2
    StoopStep(A3, 600, 4)    // step 3 – top
};

// ── Non-blocking pulse state ───────────────────────────────────────────────
bool          pulseActive[NUM_STEPS] = {};
unsigned long pulseStart[NUM_STEPS]  = {};

// ── Optional: DFPlayer Mini ───────────────────────────────────────────────
// #include <DFRobotDFPlayerMini.h>
// #include <SoftwareSerial.h>
// SoftwareSerial dfSerial(10, 11);   // RX, TX
// DFRobotDFPlayerMini player;

// ══════════════════════════════════════════════════════════════════════════
void setup() {
    Serial.begin(115200);
    Serial.println(F("StoopSynth – calibrating sensors…"));

    for (uint8_t i = 0; i < NUM_STEPS; i++) {
        steps[i].setIndex(i);
        steps[i].calibrate();          // 20 samples × 10 ms = 200 ms per step

        pinMode(AUDIO_PIN[i], OUTPUT);
        digitalWrite(AUDIO_PIN[i], LOW);

        Serial.print(F("  Step "));
        Serial.print(i);
        Serial.print(F("  ambient="));
        Serial.print(steps[i].getAmbient());
        Serial.print(F("  threshold="));
        Serial.println(steps[i].getThreshold());
    }

    StoopSynth::runThresholdMs = RUN_THRESH;

    // Optional: initialise DFPlayer
    // dfSerial.begin(9600);
    // player.begin(dfSerial);
    // player.volume(20);

    Serial.println(F("Ready – waiting for footsteps."));
}

// ══════════════════════════════════════════════════════════════════════════
void loop() {
    unsigned long now = millis();

    // 1. Poll every step
    for (uint8_t i = 0; i < NUM_STEPS; i++) {
        if (steps[i].update()) {
            StoopSynth::notifyTrigger(i);
            onStepTriggered(i, StoopSynth::direction, StoopSynth::velocity, now);
        }
    }

    // 2. Non-blocking pulse-off for audio trigger pins
    for (uint8_t i = 0; i < NUM_STEPS; i++) {
        if (pulseActive[i] && (now - pulseStart[i] >= PULSE_MS)) {
            digitalWrite(AUDIO_PIN[i], LOW);
            pulseActive[i] = false;
        }
    }
}

// ══════════════════════════════════════════════════════════════════════════
// Called once per trigger event with full context.
void onStepTriggered(uint8_t step, Direction dir, Velocity vel, unsigned long now) {

    // ── Serial debug output ────────────────────────────────────────────
    Serial.print(F("STEP "));
    Serial.print(step);
    Serial.print(F("  dir="));
    if      (dir == DIR_UP)   Serial.print(F("UP  "));
    else if (dir == DIR_DOWN) Serial.print(F("DOWN"));
    else                      Serial.print(F("----"));
    Serial.print(F("  vel="));
    if      (vel == VEL_RUNNING) Serial.println(F("RUNNING"));
    else if (vel == VEL_WALKING) Serial.println(F("WALKING"));
    else                         Serial.println(F("------"));

    // ── Hardware trigger pulse (non-blocking) ──────────────────────────
    digitalWrite(AUDIO_PIN[step], HIGH);
    pulseActive[step] = true;
    pulseStart[step]  = now;

    // ── Direction-based folder selection for DFPlayer Mini ────────────
    // Folder 1 = ascending sounds  (major chords, rising arpeggios…)
    // Folder 2 = descending sounds (minor chords, falling arpeggios…)
    // Folder 3 = neutral           (played when first step has no history)
    //
    // uint8_t folder = (dir == DIR_UP)   ? 1 :
    //                  (dir == DIR_DOWN)  ? 2 : 3;
    // player.playFolder(folder, step + 1);  // track = step index (1-based)

    // ── Velocity-based volume (optional) ──────────────────────────────
    // if (vel == VEL_RUNNING) player.volume(28);
    // else                    player.volume(18);

    // ── Digital pin approach: use two sets of 4 pins ──────────────────
    // If your audio module has separate trigger-per-track pins you could
    // use a direction-indexed pin array instead of AUDIO_PIN[step]:
    //
    // const uint8_t UP_PIN[NUM_STEPS]   = { 4,  5,  6,  7  };
    // const uint8_t DOWN_PIN[NUM_STEPS] = { 8,  9, 10, 11  };
    //
    // uint8_t* bankPin = (dir == DIR_DOWN) ? DOWN_PIN : UP_PIN;
    // digitalWrite(bankPin[step], HIGH);  // pulse managed separately
}
