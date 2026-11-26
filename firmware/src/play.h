#pragma once
#include <stddef.h>
#include <stdint.h>

// MAX98357A I2S amplifier: digital audio in, speaker out (the S3 has no DAC).
namespace play {
bool begin();
// Play a 16 kHz/16-bit/mono WAV at volume 0..1. Blocking.
bool wav(const uint8_t* buf, size_t len, float volume);
// Play raw PCM samples. Blocking.
void pcm(const int16_t* s, size_t n, float volume);
void tone(float hz, uint32_t ms, float volume);
}  // namespace play
