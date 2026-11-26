#pragma once
#include <stddef.h>
#include <stdint.h>

// Records speech into a PSRAM buffer laid out as a ready-to-send WAV file
// (44-byte header + PCM), so the network layer sends it without a copy.
namespace recorder {
bool begin();  // allocates the buffer once — no allocation in the audio path afterwards
// Record until end-of-speech or REC_MAX_MS. noise_floor = the detector's current
// floor (mean-square), used to decide what counts as speech. fixed_ms > 0
// records exactly that long (M1). Returns total WAV bytes (0 = nothing usable).
size_t record(float noise_floor, uint32_t fixed_ms = 0);
const uint8_t* wav();
}  // namespace recorder
