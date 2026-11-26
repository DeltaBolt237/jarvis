// The firmware's WAV writer/parser, compiled natively. Also writes
// .pio/firmware_format.wav so the BACKEND's validator can check the exact bytes
// the device will send (see backend/tests/test_firmware_wav.py).
#include <stdio.h>
#include <unity.h>

#include <vector>

#include "../../src/wav.cpp"

void setUp() {}
void tearDown() {}

void test_header_roundtrip() {
  std::vector<uint8_t> f(WAV_HEADER_BYTES + 32000);
  for (size_t i = 0; i < 16000; ++i) ((int16_t*)(f.data() + 44))[i] = (int16_t)(i * 7);
  wav_write_header(f.data(), 32000, 16000);
  WavInfo w;
  TEST_ASSERT_TRUE(wav_parse(f.data(), f.size(), &w));
  TEST_ASSERT_EQUAL_UINT32(16000, w.rate);
  TEST_ASSERT_EQUAL_UINT16(1, w.channels);
  TEST_ASSERT_EQUAL_UINT16(16, w.bits);
  TEST_ASSERT_EQUAL_UINT32(32000, w.data_bytes);
  TEST_ASSERT_EQUAL_PTR(f.data() + 44, w.data);
  FILE* o = fopen(".pio/firmware_format.wav", "wb");
  TEST_ASSERT_NOT_NULL(o);
  fwrite(f.data(), 1, f.size(), o);
  fclose(o);
}

void test_parse_skips_extra_chunks() {
  // Python's wave module and many tools write plain 44-byte headers, but others
  // insert LIST/INFO chunks before "data". The parser must walk chunks.
  uint8_t h[44];
  wav_write_header(h, 4, 16000);
  std::vector<uint8_t> f(h, h + 36);
  const uint8_t list[] = {'L', 'I', 'S', 'T', 4, 0, 0, 0, 'I', 'N', 'F', 'O'};
  f.insert(f.end(), list, list + sizeof(list));
  f.insert(f.end(), h + 36, h + 44);
  const uint8_t pcm[] = {1, 0, 2, 0};
  f.insert(f.end(), pcm, pcm + 4);
  WavInfo w;
  TEST_ASSERT_TRUE(wav_parse(f.data(), f.size(), &w));
  TEST_ASSERT_EQUAL_UINT32(4, w.data_bytes);
  TEST_ASSERT_EQUAL_UINT8(1, w.data[0]);
}

void test_streamed_header_size_is_clamped() {
  uint8_t f[44 + 10];
  wav_write_header(f, 0xFFFFFFFF, 16000);  // a streamed header with a bogus size
  WavInfo w;
  TEST_ASSERT_TRUE(wav_parse(f, sizeof(f), &w));
  TEST_ASSERT_EQUAL_UINT32(10, w.data_bytes);
}

void test_parses_backend_generated_reply() {
  // Produced by backend/app/audio.py (tone_wav) — the exact header format of
  // every /v1/ask reply. Regenerate if the backend's WAV writer changes.
  FILE* f = fopen("test/fixtures/backend_reply.wav", "rb");
  TEST_ASSERT_NOT_NULL_MESSAGE(f, "run from firmware/");
  std::vector<uint8_t> b(200000);
  b.resize(fread(b.data(), 1, b.size(), f));
  fclose(f);
  WavInfo w;
  TEST_ASSERT_TRUE(wav_parse(b.data(), b.size(), &w));
  TEST_ASSERT_EQUAL_UINT32(16000, w.rate);  // play.cpp accepts only the contract format
  TEST_ASSERT_EQUAL_UINT16(1, w.channels);
  TEST_ASSERT_EQUAL_UINT16(16, w.bits);
  TEST_ASSERT_EQUAL_UINT32(b.size() - 44, w.data_bytes);
}

void test_rejects_non_wav() {
  const uint8_t junk[64] = {0};
  WavInfo w;
  TEST_ASSERT_FALSE(wav_parse(junk, sizeof(junk), &w));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_header_roundtrip);
  RUN_TEST(test_parse_skips_extra_chunks);
  RUN_TEST(test_streamed_header_size_is_clamped);
  RUN_TEST(test_parses_backend_generated_reply);
  RUN_TEST(test_rejects_non_wav);
  return UNITY_END();
}
