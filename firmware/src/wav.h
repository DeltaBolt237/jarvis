#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr size_t WAV_HEADER_BYTES = 44;

// Write a canonical 44-byte PCM WAV header (16-bit mono) for data_bytes of samples.
void wav_write_header(uint8_t* dst, uint32_t data_bytes, uint32_t rate);

struct WavInfo {
  uint32_t rate = 0;
  uint16_t channels = 0, bits = 0;
  const uint8_t* data = nullptr;
  uint32_t data_bytes = 0;
};
// Parse a RIFF/WAVE buffer (walks chunks; doesn't assume a 44-byte header).
bool wav_parse(const uint8_t* buf, size_t len, WavInfo* out);
