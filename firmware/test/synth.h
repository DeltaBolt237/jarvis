// Synthetic audio for detector tests. Deterministic (fixed-seed PRNG).
//
// These are caricatures, not recordings: they test that the LOGIC distinguishes
// the shapes it claims to (instant-rise short burst vs slow-rise long sound).
// Real thresholds get tuned on real wrist recordings with tools/replay.cpp.
#pragma once
#include <math.h>
#include <stdint.h>

#include <vector>

namespace synth {

constexpr int SR = 16000;

struct Rng {
  uint32_t s = 12345;
  float next() {  // uniform [-1, 1)
    s = s * 1664525u + 1013904223u;
    return ((s >> 8) & 0xFFFF) / 32768.0f - 1.0f;
  }
};

inline void add_noise(std::vector<int16_t>& x, float amp, Rng& r) {
  for (auto& s : x) {
    float v = s + amp * r.next();
    s = (int16_t)fmaxf(-32768.f, fminf(32767.f, v));
  }
}

inline std::vector<int16_t> silence(float sec, float noise_amp = 150, uint32_t seed = 1) {
  std::vector<int16_t> x((size_t)(sec * SR), 0);
  Rng r; r.s = seed;
  add_noise(x, noise_amp, r);
  return x;
}

// A finger snap: broadband crack, ~1 ms rise, ~8 ms exponential decay.
inline void add_snap(std::vector<int16_t>& x, float at_sec, float amp = 14000, uint32_t seed = 7,
                     float decay_s = 0.008f) {
  Rng r; r.s = seed;
  size_t i0 = (size_t)(at_sec * SR);
  // Let the tail decay naturally (120 ms). An earlier version cut it at 40 ms —
  // exactly the detector's max duration — which hid the loud-snap bug from every
  // unit test (only tools/sweep, with longer tails, found it).
  for (int n = 0; n < SR * 12 / 100 && i0 + n < x.size(); ++n) {
    float t = n / (float)SR;
    float env = (t < 0.001f ? t / 0.001f : expf(-(t - 0.001f) / decay_s));
    float v = x[i0 + n] + amp * env * r.next();
    x[i0 + n] = (int16_t)fmaxf(-32768.f, fminf(32767.f, v));
  }
}

// Speech-like: syllable-rate (4 Hz) amplitude modulation, 80 ms attack, long duration.
inline void add_speech(std::vector<int16_t>& x, float at_sec, float dur_sec, float amp = 6000) {
  Rng r; r.s = 99;
  size_t i0 = (size_t)(at_sec * SR);
  for (int n = 0; n < (int)(dur_sec * SR) && i0 + n < x.size(); ++n) {
    float t = n / (float)SR;
    float attack = fminf(1.f, t / 0.08f);
    float syll = 0.55f + 0.45f * sinf(2 * 3.14159f * 4.0f * t);
    float carrier = 0.6f * sinf(2 * 3.14159f * 180 * t) + 0.4f * r.next();
    float v = x[i0 + n] + amp * attack * syll * carrier;
    x[i0 + n] = (int16_t)fmaxf(-32768.f, fminf(32767.f, v));
  }
}

// A door slam / table knock: instant rise but a long ringing decay (~150 ms).
inline void add_thud(std::vector<int16_t>& x, float at_sec, float amp = 20000) {
  Rng r; r.s = 31;
  size_t i0 = (size_t)(at_sec * SR);
  for (int n = 0; n < SR / 3 && i0 + n < x.size(); ++n) {
    float t = n / (float)SR;
    float env = expf(-t / 0.06f);
    float v = x[i0 + n] + amp * env * (0.7f * sinf(2 * 3.14159f * 90 * t) + 0.3f * r.next());
    x[i0 + n] = (int16_t)fmaxf(-32768.f, fminf(32767.f, v));
  }
}

// A steady mid-level sound (hum, vowel, typing noise) that starts abruptly.
inline void add_tone(std::vector<int16_t>& x, float at_sec, float dur_sec, float amp, float hz = 220) {
  size_t i0 = (size_t)(at_sec * SR);
  for (int n = 0; n < (int)(dur_sec * SR) && i0 + n < x.size(); ++n) {
    float v = x[i0 + n] + amp * sinf(2 * 3.14159f * hz * n / (float)SR);
    x[i0 + n] = (int16_t)fmaxf(-32768.f, fminf(32767.f, v));
  }
}

}  // namespace synth
