// End-of-speech detection for the recording after a trigger. Pure C++ so it can
// be tested on the laptop (cutting the user off mid-sentence is the classic
// voice-UX bug, and it's invisible until you test with real pauses).
#pragma once
#include <stdint.h>

namespace snap {

struct EndpointConfig {
  uint32_t min_ms        = 700;   // never end before this
  uint32_t trailing_ms   = 1000;  // silence after speech that ends the utterance...
  // ...unless what's been said so far is short: "Remind me, [pause] ..." —
  // long pauses mostly follow short lead-ins. Found by replaying TTS speech
  // with a 0.9 s thinking pause, which the flat 1.0 s rule cut off.
  uint32_t short_speech_ms   = 1200;
  uint32_t short_trailing_ms = 1600;
  uint32_t no_speech_ms  = 3000;  // user never started talking -> give up
  uint32_t max_ms        = 8000;  // hard cap (contract allows 15 s)
  float    speech_ratio  = 4.0f;  // frame energy > floor * ratio = speech
  float    min_speech_e  = 4.0e4f;
  // Consecutive speech frames needed to count as "started talking". A snap's
  // tail stays loud for ~3 frames (found by test); a syllable lasts 10+.
  int      onset_frames  = 6;
};

class Endpointer {
 public:
  enum class State : uint8_t { Waiting, Speaking, Done, NoSpeech };

  Endpointer(float noise_floor, const EndpointConfig& c = EndpointConfig());
  // Feed one frame's energy and the elapsed ms since recording began.
  State feed(float energy, uint32_t elapsed_ms);
  // Where to cut: last speech + 200 ms of tail (ms since start).
  uint32_t trim_ms() const { return last_speech_ms_ + 200; }
  State state() const { return st_; }

 private:
  EndpointConfig cfg_;
  float thresh_;
  State st_ = State::Waiting;
  int run_ = 0;
  uint32_t last_speech_ms_ = 0;
  uint32_t speech_ms_ = 0;  // total speech so far
};

}  // namespace snap
