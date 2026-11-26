// Tunables. Timings are starting guesses to be tuned against YOUR recordings.
#pragma once
#include <stdint.h>

constexpr uint32_t SAMPLE_RATE      = 16000;   // the contract's rate — never resample on device
constexpr int      FRAME_SAMPLES    = 160;     // 10 ms detector frames

// Recording after a trigger (contract max is 15 s; we stop earlier on silence)
constexpr uint32_t REC_MAX_MS        = 8000;
constexpr uint32_t REC_MIN_MS        = 700;    // ignore the end-of-speech test for this long
constexpr uint32_t REC_TRAILING_MS   = 1000;   // this much silence after speech ends the recording
constexpr uint32_t REC_NO_SPEECH_MS  = 3000;   // never started talking -> give up
constexpr float    REC_SPEECH_RATIO  = 4.0f;   // frame energy > floor*ratio counts as speech

// Network
constexpr uint32_t WIFI_CONNECT_MS   = 15000;
constexpr uint32_t HTTP_TIMEOUT_MS   = 20000;  // STT + Claude + TTS can take several seconds
constexpr uint32_t REPLY_MAX_BYTES   = 30 * SAMPLE_RATE * 2 + 1024;  // 30 s of reply audio

// Haptic
constexpr uint32_t HAPTIC_TRIGGER_MS = 80;
