#include "snapcore.h"

#include <math.h>

namespace snap {

// ---------------- Stage 1 ----------------
void TransientGate::adapt_floor(float e, float speed) {
  const float a = (e > floor_ ? cfg_.floor_up : cfg_.floor_down) * speed;
  floor_ += (a > 1.f ? 1.f : a) * (e - floor_);
  if (floor_ < 1.0f) floor_ = 1.0f;
}

float TransientGate::frame_energy(const int16_t* x, int n) {
  // Mean square in float. (int64 accumulation would also work; float keeps it
  // cheap on the S3's FPU and the dynamic range is ample for an energy ratio.)
  float acc = 0;
  for (int i = 0; i < n; ++i) {
    float s = (float)x[i];
    acc += s * s;
  }
  return acc / (float)n;
}

bool TransientGate::process(const int16_t* frame, uint32_t t_ms, Candidate* out) {
  const float e = frame_energy(frame, cfg_.frame_samples);
  const float trig = fmaxf(floor_ * cfg_.trigger_ratio, cfg_.min_energy);
  const float rel = floor_ * cfg_.release_ratio;
  bool fired = false;

  // A short transient's decaying tail is part of the click, not new sound.
  if (tail_ && e <= rel) tail_ = false;
  // "loud" for the pre-window history: above release and not a click's tail.
  bool loud = e > rel && !tail_;

  // Post-quiet test for a candidate already through the shape tests: a loud
  // frame in the next post_quiet_frames means the click was the start of a
  // syllable ("t" in "take"). Loud is judged against the click's own peak, so a
  // loud snap's natural tail doesn't count as a vowel.
  if (pending_) {
    if (e > fmaxf(rel, pend_peak_ * cfg_.end_drop)) {
      pending_ = false;
      ++stats_.rej_post;
      loud = true;
    } else if (--pending_left_ <= 0) {
      pending_ = false;
      *out = pend_;
      ++stats_.passed;
      fired = true;
    }
  }

  if (!active_) {
    if (e > trig && !tail_) {
      ++stats_.onsets;
      // Rise-time test: within max_rise_frames before this frame, the signal
      // must have been quiet. A sound that ramps up fails; a snap's crack goes
      // from floor to peak at once.
      rise_ok_ = false;
      for (int k = 0; k < cfg_.max_rise_frames && k < 3; ++k) {
        if (prev_energy_[k] < rel) { rise_ok_ = true; break; }
      }
      // Pre-window test: loud frames 30..300 ms before onset (skipping the rise
      // frames). Speech fills this window; an isolated snap leaves it quiet.
      pre_loud_ = 0;
      for (int k = 3; k < cfg_.pre_window_frames && k < 64; ++k) pre_loud_ += (loud_hist_ >> k) & 1;
      active_ = true;
      dur_ = 1;
      peak_ = e;
      onset_ms_ = t_ms;
    } else if (!tail_) {
      // Adapt the floor ONLY while quiet (not during a transient or its tail).
      adapt_floor(e, 1.0f);
    }
  } else {
    if (e > peak_) peak_ = e;
    if (e > fmaxf(rel, peak_ * cfg_.end_drop)) {
      ++dur_;
      // A "transient" lasting > stuck_frames is really a new noise level (fan,
      // car): let the floor catch up so we don't stay active forever.
      if (dur_ > cfg_.stuck_frames) adapt_floor(e, 4.0f);
    } else {
      active_ = false;
      if (dur_ <= cfg_.max_dur_frames) {
        // Short transient: its frames, and its tail until it drops below
        // release, are one click — not speech. Erase them from the history.
        loud_hist_ &= ~((1ull << dur_) - 1);
        tail_ = e > rel;
        loud = false;
      }
      if (!rise_ok_) ++stats_.rej_rise;
      else if (dur_ > cfg_.max_dur_frames) ++stats_.rej_dur;
      else if (pre_loud_ > cfg_.pre_max_loud) ++stats_.rej_pre;
      else {
        pend_.t_ms = onset_ms_;
        pend_.peak_ratio = peak_ / floor_;
        pend_.dur_frames = dur_;
        pend_peak_ = peak_;
        if (cfg_.post_quiet_frames <= 0) {
          *out = pend_;
          ++stats_.passed;
          fired = true;
        } else {
          pending_ = true;
          pending_left_ = cfg_.post_quiet_frames;
        }
      }
    }
  }
  prev_energy_[2] = prev_energy_[1];
  prev_energy_[1] = prev_energy_[0];
  prev_energy_[0] = e;
  loud_hist_ = (loud_hist_ << 1) | (loud ? 1u : 0u);
  return fired;
}

// ---------------- Stage 3 ----------------
void MotionVeto::add_sample(float ax, float ay, float az, uint32_t t_ms) {
  const float mag = sqrtf(ax * ax + ay * ay + az * az);
  if (mean_ < 0) mean_ = mag;  // first sample seeds the running mean (~1000 mg at rest)
  last_dev_ = fabsf(mag - mean_);
  mean_ += cfg_.mean_alpha * (mag - mean_);  // slow mean = gravity + posture
  if (last_dev_ > cfg_.spike_mg) {
    spikes_[head_] = t_ms;
    head_ = (head_ + 1) % kRing;
    if (count_ < kRing) ++count_;
  }
}

bool MotionVeto::vetoes(uint32_t t_ms) const {
  for (int i = 0; i < count_; ++i) {
    const uint32_t s = spikes_[i];
    const uint32_t d = s > t_ms ? s - t_ms : t_ms - s;
    if (d <= cfg_.window_ms) return true;
  }
  return false;
}

// ---------------- Stage 4 ----------------
void SnapPattern::tick(uint32_t now_ms) {
  if (n_ > 0) {
    const uint32_t since_last = now_ms - times_[n_ - 1];
    const uint32_t since_first = now_ms - times_[0];
    if (since_last > cfg_.max_gap_ms || since_first > cfg_.window_ms) n_ = 0;
  }
}

bool SnapPattern::add_snap(uint32_t t) {
  tick(t);
  if (n_ > 0) {
    const uint32_t gap = t - times_[n_ - 1];
    if (gap < cfg_.min_gap_ms) return false;  // too fast: echo / double-detect of one snap — ignore it
    if (gap > cfg_.max_gap_ms) n_ = 0;        // too slow: this snap starts a new pattern
  }
  times_[n_++] = t;
  if (n_ >= cfg_.snaps_needed) {
    const bool in_window = (t - times_[0]) <= cfg_.window_ms;
    n_ = 0;
    return in_window;
  }
  return false;
}

// ---------------- Cascade ----------------
Event Detector::process_audio(const int16_t* frame, uint32_t t_ms) {
  Event ev = Event::None;
  Candidate c;
  if (gate_.process(frame, t_ms, &c)) {
    ++stats_.candidates;
    last_ = c;
    ev = Event::Candidate;
    if (clf_ && !clf_(c, clf_ctx_)) {
      ++stats_.classifier_rejects;
      ev = Event::Rejected;
    } else if (n_pending_ < kPending) {
      pending_[n_pending_++] = c;  // wait out the veto window before confirming
    }
  }

  // Resolve candidates whose motion window has fully elapsed.
  int keep = 0;
  for (int i = 0; i < n_pending_; ++i) {
    const Candidate& p = pending_[i];
    if (motion_on_ && t_ms < p.t_ms + veto_.settle_ms()) {
      pending_[keep++] = p;
      continue;
    }
    last_ = p;
    if (motion_on_ && veto_.vetoes(p.t_ms)) {
      ++stats_.motion_vetoes;
      ev = Event::Rejected;
      continue;
    }
    ++stats_.snaps;
    ev = Event::Snap;
    if (pattern_.add_snap(p.t_ms)) {
      ++stats_.triggers;
      ev = Event::Trigger;
    }
  }
  n_pending_ = keep;
  pattern_.tick(t_ms);
  return ev;
}

}  // namespace snap
