#pragma once
#include <stddef.h>
#include <stdint.h>

// Onboard PDM microphone -> 16 kHz, 16-bit mono PCM.
namespace audio {
bool begin();
// Blocking read of exactly n samples (DC-removed, gain applied). Returns samples read.
size_t read(int16_t* out, size_t n);
// Digital gain as a left shift (0 = x1, 1 = x2, ...). PDM mic levels vary by unit.
void set_gain_shift(int s);
}  // namespace audio
