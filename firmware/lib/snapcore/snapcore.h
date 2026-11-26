// snapcore — the snap detection cascade, as pure C++ (no Arduino, no ESP-IDF).
//
// Why pure: the same code compiles for the ESP32-S3 AND for a laptop, so the
// detector can be unit-tested on synthetic audio and re-run over recorded WAVs
// (tools/replay.cpp) while tuning thresholds. Hardware is the expensive place
// to debug logic; this keeps logic bugs off the device.
//
// Cascade, cheapest first (handoff "The snap detector"):
//   Stage 1  TransientGate   — energy envelope vs adaptive noise floor (always on)
//   Stage 2  classifier hook — optional TinyML, runs only on Stage 1 candidates
//   Stage 3  MotionVeto      — reject audio transients that coincide with an impact
//   Stage 4  SnapPattern     — three confirmed snaps, 100–600 ms apart, within 2 s
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace snap {

// ---------------- Stage 1: transient gate ----------------
struct GateConfig {
  int   sample_rate      = 16000;
  int   frame_samples    = 160;     // 10 ms frames
  float trigger_ratio    = 12.0f;   // frame energy must exceed floor * this (~+11 dB)
  float release_ratio    = 4.0f;    // transient ends when energy drops below floor * this (hysteresis)
  int   max_rise_frames  = 2;       // quiet -> loud within this many frames (a snap's crack is instant)
  int   max_dur_frames   = 4;       // decay must finish within ~40 ms (speech/music last longer)
  // Duration is measured RELATIVE TO THE PEAK: the transient ends when energy
  // falls below max(release, peak * end_drop). With a fixed floor-relative end,
  // louder snaps (or quieter rooms) have longer tails above the line and get
  // rejected as "too long" — found by tools/sweep (loud snaps triggered 28%).
  float end_drop         = 0.01f;   // -20 dB below peak
  float min_energy       = 2.0e4f;  // absolute floor (mean square, int16 units) — ignores tiny clicks in silence
  // Noise floor = "the quietest recent level". Asymmetric EMA (a cheap form of
  // minimum-statistics noise estimation): rises slowly so a few hundred ms of
  // speech or a door swinging doesn't count as "the room got louder", falls
  // fast so a room that goes quiet is tracked immediately.
  float floor_up         = 0.004f;  // per 10 ms frame -> ~2.5 s time constant
  float floor_down       = 0.10f;   // ~100 ms time constant
  int   stuck_frames     = 50;      // "transient" lasting > 0.5 s is really a new noise level
  float floor_init       = 1.0e4f;
  // Isolation tests — "a snap is an isolated click; a consonant is glued to a vowel".
  // Found by replaying plosive-heavy speech (docs/brief-03-transient-gate.md):
  // energy shape alone can't tell a 't'/'k'/'p' burst from a snap.
  int   pre_window_frames = 30;     // look back 300 ms before onset...
  int   pre_max_loud      = 5;      // ...allow this many loud frames (a previous snap leaves <= 4)
  int   post_quiet_frames = 6;      // the 60 ms after the click must stay quiet (a vowel would not)
};

struct GateStats {
  uint32_t onsets = 0, rej_rise = 0, rej_dur = 0, rej_pre = 0, rej_post = 0, passed = 0;
};

struct Candidate {
  uint32_t t_ms;      // time of the transient's onset
  float    peak_ratio;// peak energy / floor — a confidence-ish number for logs
  int      dur_frames;
};

class TransientGate {
 public:
  explicit TransientGate(const GateConfig& c = GateConfig()) : cfg_(c), floor_(c.floor_init) {}

  // Feed exactly one frame (cfg.frame_samples samples) captured at time t_ms.
  // Returns true and fills *out when a complete transient has just ended and
  // passed every shape test.
  bool process(const int16_t* frame, uint32_t t_ms, Candidate* out);

  static float frame_energy(const int16_t* x, int n);  // mean square
  void adapt_floor(float e, float speed);
  float noise_floor() const { return floor_; }
  const GateConfig& config() const { return cfg_; }
  const GateStats& stats() const { return stats_; }

 private:
  GateConfig cfg_;
  float floor_;
  float prev_energy_[3] = {0, 0, 0};  // the frames just before onset (for rise-time test)
  bool  active_ = false;
  int   dur_ = 0;
  float peak_ = 0;
  uint32_t onset_ms_ = 0;
  bool  rise_ok_ = false;
  int   pre_loud_ = 0;
  // loudness history (1 bit per frame, newest = bit 0) for the pre-window test
  uint64_t loud_hist_ = 0;
  // a candidate that passed shape tests, waiting out the post-quiet window
  bool  pending_ = false;
  int   pending_left_ = 0;
  float pend_peak_ = 0;
  bool  tail_ = false;  // decaying tail of a short transient: not "speech" for the pre-window
  Candidate pend_{};
  GateStats stats_;
};

// ---------------- Stage 3: accelerometer veto ----------------
struct VetoConfig {
  float spike_mg  = 350.0f;  // |a| deviation from its running mean that counts as an impact
  uint32_t window_ms = 50;   // impact within ±window of the audio onset -> reject
  float mean_alpha = 0.05f;
};

class MotionVeto {
 public:
  explicit MotionVeto(const VetoConfig& c = VetoConfig()) : cfg_(c) {}
  // Feed one accelerometer sample (milli-g). Records impact times.
  void add_sample(float ax, float ay, float az, uint32_t t_ms);
  // True if an impact occurred within ±window of t_ms. Only reliable once
  // now >= t_ms + window (otherwise a late-arriving impact could be missed).
  bool vetoes(uint32_t t_ms) const;
  uint32_t settle_ms() const { return cfg_.window_ms; }
  float last_deviation() const { return last_dev_; }

 private:
  VetoConfig cfg_;
  float mean_ = -1.0f;
  float last_dev_ = 0;
  static constexpr int kRing = 8;
  uint32_t spikes_[kRing] = {0};
  int head_ = 0, count_ = 0;
};

// ---------------- Stage 4: temporal pattern ----------------
struct PatternConfig {
  int      snaps_needed = 3;
  uint32_t min_gap_ms   = 100;
  uint32_t max_gap_ms   = 600;
  uint32_t window_ms    = 2000;
};

class SnapPattern {
 public:
  explicit SnapPattern(const PatternConfig& c = PatternConfig()) : cfg_(c) {}
  // Feed a confirmed snap. Returns true when it completes the pattern (and resets).
  bool add_snap(uint32_t t_ms);
  // Call periodically; drops a stale partial pattern.
  void tick(uint32_t now_ms);
  int count() const { return n_; }
  void reset() { n_ = 0; }

 private:
  PatternConfig cfg_;
  uint32_t times_[8] = {0};
  int n_ = 0;
};

// ---------------- The whole cascade ----------------
// Stage 2 hook: return true to accept a candidate. nullptr = gate-only
// (the handoff's "measure Stage 1 alone first" configuration).
typedef bool (*ClassifierFn)(const Candidate& c, void* ctx);

enum class Event : uint8_t { None, Candidate, Rejected, Snap, Trigger };

struct DetectorStats {
  uint32_t candidates = 0, classifier_rejects = 0, motion_vetoes = 0, snaps = 0, triggers = 0;
};

class Detector {
 public:
  Detector(const GateConfig& g = GateConfig(), const VetoConfig& v = VetoConfig(),
           const PatternConfig& p = PatternConfig())
      : gate_(g), veto_(v), pattern_(p) {}

  void set_classifier(ClassifierFn fn, void* ctx) { clf_ = fn; clf_ctx_ = ctx; }
  void set_motion_enabled(bool on) { motion_on_ = on; }

  void add_motion(float ax, float ay, float az, uint32_t t_ms) { veto_.add_sample(ax, ay, az, t_ms); }

  // Feed one audio frame. Returns the most significant event this frame.
  Event process_audio(const int16_t* frame, uint32_t t_ms);

  const Candidate& last_candidate() const { return last_; }
  const DetectorStats& stats() const { return stats_; }
  const TransientGate& gate() const { return gate_; }
  int pattern_count() const { return pattern_.count(); }

 private:
  TransientGate gate_;
  MotionVeto veto_;
  SnapPattern pattern_;
  ClassifierFn clf_ = nullptr;
  void* clf_ctx_ = nullptr;
  bool motion_on_ = true;
  // candidates waiting out the motion-veto window
  static constexpr int kPending = 4;
  Candidate pending_[kPending];
  int n_pending_ = 0;
  Candidate last_{};
  DetectorStats stats_;
};

}  // namespace snap
