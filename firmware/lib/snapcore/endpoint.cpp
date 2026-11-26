#include "endpoint.h"

namespace snap {

Endpointer::Endpointer(float floor, const EndpointConfig& c) : cfg_(c) {
  thresh_ = floor * c.speech_ratio;
  if (thresh_ < c.min_speech_e) thresh_ = c.min_speech_e;
}

Endpointer::State Endpointer::feed(float e, uint32_t t) {
  if (st_ == State::Done || st_ == State::NoSpeech) return st_;
  const bool speech = e > thresh_;
  run_ = speech ? run_ + 1 : 0;
  if (st_ == State::Waiting) {
    // Require a short run of speech frames so one stray click (or the tail of
    // the third snap) doesn't count as "the user started talking".
    if (run_ >= cfg_.onset_frames) { st_ = State::Speaking; last_speech_ms_ = t; }
    else if (t >= cfg_.no_speech_ms) st_ = State::NoSpeech;
  } else {  // Speaking
    if (speech) { last_speech_ms_ = t; speech_ms_ += 10; }
    const uint32_t need = speech_ms_ < cfg_.short_speech_ms ? cfg_.short_trailing_ms : cfg_.trailing_ms;
    if (t >= cfg_.min_ms && t - last_speech_ms_ >= need) st_ = State::Done;
  }
  if (t >= cfg_.max_ms && st_ != State::NoSpeech) st_ = (st_ == State::Waiting) ? State::NoSpeech : State::Done;
  return st_;
}

}  // namespace snap
