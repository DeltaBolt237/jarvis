#include "wav.h"

#include <string.h>

static void put32(uint8_t* p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void put16(uint8_t* p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static uint32_t get32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t get16(const uint8_t* p) { return p[0] | (p[1] << 8); }

void wav_write_header(uint8_t* h, uint32_t data_bytes, uint32_t rate) {
  memcpy(h, "RIFF", 4);
  put32(h + 4, 36 + data_bytes);
  memcpy(h + 8, "WAVEfmt ", 8);
  put32(h + 16, 16);         // fmt chunk size
  put16(h + 20, 1);          // PCM
  put16(h + 22, 1);          // mono
  put32(h + 24, rate);
  put32(h + 28, rate * 2);   // byte rate
  put16(h + 32, 2);          // block align
  put16(h + 34, 16);         // bits per sample
  memcpy(h + 36, "data", 4);
  put32(h + 40, data_bytes);
}

bool wav_parse(const uint8_t* b, size_t len, WavInfo* o) {
  if (len < 12 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) return false;
  size_t p = 12;
  bool fmt = false;
  while (p + 8 <= len) {
    uint32_t sz = get32(b + p + 4);
    if (!memcmp(b + p, "fmt ", 4) && p + 8 + 16 <= len) {
      o->channels = get16(b + p + 10);
      o->rate = get32(b + p + 12);
      o->bits = get16(b + p + 22);
      fmt = true;
    } else if (!memcmp(b + p, "data", 4)) {
      o->data = b + p + 8;
      // Some writers leave 0/0xFFFFFFFF in streamed headers: clamp to what we have.
      size_t avail = len - (p + 8);
      o->data_bytes = (sz == 0 || sz > avail) ? avail : sz;
      return fmt;
    }
    p += 8 + sz + (sz & 1);  // chunks are word-aligned
  }
  return false;
}
