#include <unity.h>

#include <vector>

#include "../synth.h"
#include "endpoint.h"
#include "snapcore.h"

using namespace snap;
using State = Endpointer::State;

struct Out { State st; uint32_t end_ms, trim_ms; };

static Out run(const std::vector<int16_t>& x, float floor = 7500) {
  Endpointer ep(floor);
  for (size_t i = 0; i + 160 <= x.size(); i += 160) {
    uint32_t el = (uint32_t)((i + 160) / 16);
    State s = ep.feed(TransientGate::frame_energy(&x[i], 160), el);
    if (s == State::Done || s == State::NoSpeech) return {s, el, ep.trim_ms()};
  }
  return {ep.state(), (uint32_t)(x.size() / 16), ep.trim_ms()};
}

void setUp() {}
void tearDown() {}

void test_sentence_then_silence_ends_about_1s_after() {
  auto x = synth::silence(6.0);
  synth::add_speech(x, 0.4, 2.0);  // speech 0.4 .. 2.4 s
  Out o = run(x);
  TEST_ASSERT_EQUAL(State::Done, o.st);
  TEST_ASSERT_UINT32_WITHIN(250, 3400, o.end_ms);
  TEST_ASSERT_UINT32_WITHIN(250, 2600, o.trim_ms);  // cut keeps ~200 ms after the last word
}

void test_mid_sentence_pause_does_not_end_recording() {
  // "What's on my calendar... [600 ms thinking pause] ...tomorrow?"
  auto x = synth::silence(6.0);
  synth::add_speech(x, 0.3, 1.2);
  synth::add_speech(x, 2.1, 0.8);
  Out o = run(x);
  TEST_ASSERT_EQUAL(State::Done, o.st);
  TEST_ASSERT_TRUE(o.trim_ms > 2800);  // second phrase kept
}

void test_short_lead_in_then_long_pause_is_kept() {
  // "Remind me, [1.2 s] what time is my dentist?"
  auto x = synth::silence(7.0);
  synth::add_speech(x, 0.4, 0.7);
  synth::add_speech(x, 2.3, 1.5);
  Out o = run(x);
  TEST_ASSERT_EQUAL(State::Done, o.st);
  TEST_ASSERT_TRUE(o.trim_ms > 3600);
}

void test_never_speaking_gives_no_speech() {
  TEST_ASSERT_EQUAL(State::NoSpeech, run(synth::silence(5.0)).st);
}

void test_single_click_is_not_speech_onset() {
  auto x = synth::silence(5.0);
  synth::add_snap(x, 0.2, 14000);  // e.g. the tail of the user's 3rd snap
  TEST_ASSERT_EQUAL(State::NoSpeech, run(x).st);
}

void test_slow_starter_is_still_captured() {
  auto x = synth::silence(8.0);
  synth::add_speech(x, 2.5, 1.5);  // took 2.5 s to start talking
  Out o = run(x);
  TEST_ASSERT_EQUAL(State::Done, o.st);
  TEST_ASSERT_TRUE(o.trim_ms > 3800);
}

void test_monologue_hits_hard_cap() {
  auto x = synth::silence(12.0);
  synth::add_speech(x, 0.3, 11.0);
  Out o = run(x);
  TEST_ASSERT_EQUAL(State::Done, o.st);
  TEST_ASSERT_UINT32_WITHIN(20, 8000, o.end_ms);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_sentence_then_silence_ends_about_1s_after);
  RUN_TEST(test_mid_sentence_pause_does_not_end_recording);
  RUN_TEST(test_short_lead_in_then_long_pause_is_kept);
  RUN_TEST(test_never_speaking_gives_no_speech);
  RUN_TEST(test_single_click_is_not_speech_onset);
  RUN_TEST(test_slow_starter_is_still_captured);
  RUN_TEST(test_monologue_hits_hard_cap);
  return UNITY_END();
}
