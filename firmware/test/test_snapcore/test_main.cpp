// Native unit tests for the snap cascade.  Run:  pio test -e native
#include <unity.h>

#include <vector>

#include "../synth.h"
#include "snapcore.h"

using namespace snap;

struct Run {
  std::vector<uint32_t> candidates, snaps, triggers;
  DetectorStats stats;
};

// Feed a signal through a detector frame by frame. Optional motion: a list of
// impact times (ms) to inject as accelerometer spikes; otherwise steady 1 g.
static Run run(const std::vector<int16_t>& x, Detector& d, std::vector<uint32_t> impacts = {}) {
  Run r;
  const int F = d.gate().config().frame_samples;
  for (size_t i = 0; i + F <= x.size(); i += F) {
    uint32_t t = (uint32_t)(i * 1000 / synth::SR);
    float az = 1000;
    for (uint32_t imp : impacts) if (t >= imp && t < imp + 10) az = 2500;  // 1.5 g jolt
    d.add_motion(0, 0, az, t);
    Event e = d.process_audio(&x[i], t);
    if (e == Event::Candidate) r.candidates.push_back(d.last_candidate().t_ms);
    if (e == Event::Snap || e == Event::Trigger) r.snaps.push_back(d.last_candidate().t_ms);
    if (e == Event::Trigger) r.triggers.push_back(t);
  }
  r.stats = d.stats();
  return r;
}

void setUp() {}
void tearDown() {}

// ---- Stage 1 ----
void test_single_snap_is_a_candidate() {
  auto x = synth::silence(2.0);
  synth::add_snap(x, 1.0);
  Detector d;
  auto r = run(x, d);
  TEST_ASSERT_EQUAL(1, r.stats.candidates);
  TEST_ASSERT_UINT32_WITHIN(20, 1000, r.snaps.at(0));
}

void test_silence_produces_nothing() {
  Detector d;
  auto r = run(synth::silence(10.0), d);
  TEST_ASSERT_EQUAL(0, r.stats.candidates);
}

void test_speech_is_not_a_candidate() {
  auto x = synth::silence(4.0);
  synth::add_speech(x, 0.5, 2.5);
  Detector d;
  auto r = run(x, d);
  TEST_ASSERT_EQUAL(0, r.stats.candidates);
}

void test_long_thud_is_not_a_candidate() {
  auto x = synth::silence(2.0);
  synth::add_thud(x, 1.0);
  Detector d;
  auto r = run(x, d);
  TEST_ASSERT_EQUAL(0, r.stats.candidates);
}

void test_click_ending_a_sound_fails_rise_time() {
  // A door swings shut (mid-level sound for 130 ms) and ends in a sharp latch
  // click. The click is short, so the DURATION test can't reject it; only the
  // RISE-TIME test can, because the frames before the click were already loud.
  //
  // Level is set from the thresholds, not guessed: the noise floor settles near
  // 150^2/3 = 7500 (uniform noise), so release = 4x = 30k and trigger = 12x = 90k.
  // A 350-amplitude sine has energy 350^2/2 = 61k: above release, below trigger.
  auto x = synth::silence(2.0);
  synth::add_tone(x, 0.9, 0.13, 350);
  synth::add_snap(x, 1.03, 14000);
  Detector d;
  TEST_ASSERT_EQUAL(0, run(x, d).stats.candidates);
}

void test_consonant_glued_to_vowel_fails_post_quiet() {
  // "t" in "take": a click, then a vowel ~45 ms later. Only the post-quiet test
  // can reject this — the click itself is short, isolated before, fast-rising.
  auto x = synth::silence(2.0);
  synth::add_snap(x, 1.0, 14000);
  synth::add_tone(x, 1.045, 0.25, 2000);
  Detector d;
  TEST_ASSERT_EQUAL(0, run(x, d).stats.candidates);
  TEST_ASSERT_EQUAL(1, d.gate().stats().rej_post);
}

void test_click_right_after_speech_fails_pre_window() {
  // Word-final "t" ("...that"): 300 ms of voiced sound, a 100 ms gap, a click.
  auto x = synth::silence(2.0);
  synth::add_tone(x, 0.6, 0.3, 2000);
  synth::add_snap(x, 1.0, 14000);
  Detector d;
  TEST_ASSERT_EQUAL(0, run(x, d).stats.candidates);
  TEST_ASSERT_EQUAL(1, d.gate().stats().rej_pre);
}

void test_snaps_half_a_second_after_speech_still_trigger() {
  auto x = synth::silence(4.0);
  synth::add_speech(x, 0.3, 1.0);
  synth::add_snap(x, 1.8, 14000, 1); synth::add_snap(x, 2.15, 14000, 2); synth::add_snap(x, 2.5, 14000, 3);
  Detector d;
  TEST_ASSERT_EQUAL(1, run(x, d).stats.triggers);
}

void test_floor_adapts_to_loud_room_and_still_hears_snap() {
  // 20x louder background (a busy cafe), then a snap well above it.
  auto x = synth::silence(4.0, 3000);
  synth::add_snap(x, 3.0, 26000);
  Detector d;
  auto r = run(x, d);
  TEST_ASSERT_EQUAL(1, r.stats.candidates);
  TEST_ASSERT_TRUE(d.gate().noise_floor() > 1.0e6f);  // floor rose to the room
}

void test_faint_snap_in_loud_room_is_ignored() {
  // Same snap amplitude that works in a quiet room drowns in the loud one:
  // the threshold is relative, so this is expected and correct.
  auto x = synth::silence(4.0, 6000);
  synth::add_snap(x, 3.0, 9000);
  Detector d;
  TEST_ASSERT_EQUAL(0, run(x, d).stats.candidates);
}

// ---- Stage 4 ----
void test_three_snaps_trigger() {
  auto x = synth::silence(3.0);
  synth::add_snap(x, 0.5, 14000, 1); synth::add_snap(x, 0.85, 14000, 2); synth::add_snap(x, 1.2, 14000, 3);
  Detector d;
  auto r = run(x, d);
  TEST_ASSERT_EQUAL(3, r.stats.snaps);
  TEST_ASSERT_EQUAL(1, r.stats.triggers);
  // fires promptly: within the 500 ms budget after the third snap (veto window is 50 ms)
  TEST_ASSERT_TRUE(r.triggers.at(0) - 1200 < 500);
}

void test_loud_snaps_in_a_very_quiet_room_trigger() {
  // Found by tools/sweep: with a floor-relative end threshold, a loud snap's tail
  // stayed "loud" for > 40 ms in a quiet room and was rejected as too long.
  auto x = synth::silence(3.0, 50);
  synth::add_snap(x, 0.5, 28000, 1); synth::add_snap(x, 0.75, 28000, 2); synth::add_snap(x, 1.0, 28000, 3);
  Detector d;
  TEST_ASSERT_EQUAL(1, run(x, d).stats.triggers);
}

void test_a_snaps_tail_is_not_speech_for_the_next_snap() {
  // Loud snaps with a slower (12 ms) decay, 250 ms apart, in a quiet room: each
  // tail stays above the release line for several frames. Without erasing those
  // frames from the pre-window history, snap 2 is rejected as "after speech".
  auto x = synth::silence(3.0, 50);
  synth::add_snap(x, 0.5, 28000, 1, 0.012f);
  synth::add_snap(x, 0.75, 28000, 2, 0.012f);
  synth::add_snap(x, 1.0, 28000, 3, 0.012f);
  Detector d;
  auto r = run(x, d);
  TEST_ASSERT_EQUAL(0, d.gate().stats().rej_pre);
  TEST_ASSERT_EQUAL(1, r.stats.triggers);
}

void test_two_snaps_do_not_trigger() {
  auto x = synth::silence(3.0);
  synth::add_snap(x, 0.5, 14000, 1); synth::add_snap(x, 0.85, 14000, 2);
  Detector d;
  TEST_ASSERT_EQUAL(0, run(x, d).stats.triggers);
}

void test_slow_snaps_do_not_trigger() {
  auto x = synth::silence(4.0);
  synth::add_snap(x, 0.5, 14000, 1); synth::add_snap(x, 1.3, 14000, 2); synth::add_snap(x, 2.1, 14000, 3);
  Detector d;
  TEST_ASSERT_EQUAL(0, run(x, d).stats.triggers);  // 800 ms gaps > 600 ms
}

void test_pattern_unit_rules() {
  SnapPattern p;
  TEST_ASSERT_FALSE(p.add_snap(1000));
  TEST_ASSERT_FALSE(p.add_snap(1050));  // 50 ms: an echo, ignored (count stays 1)
  TEST_ASSERT_EQUAL(1, p.count());
  TEST_ASSERT_FALSE(p.add_snap(1300));
  TEST_ASSERT_TRUE(p.add_snap(1600));
  TEST_ASSERT_EQUAL(0, p.count());       // resets after firing
  TEST_ASSERT_FALSE(p.add_snap(5000));
  p.tick(5700);                           // 700 ms of nothing: stale
  TEST_ASSERT_EQUAL(0, p.count());
}

// ---- Stage 3 ----
void test_knock_with_impact_is_vetoed() {
  auto x = synth::silence(3.0);
  synth::add_snap(x, 0.5, 14000, 1); synth::add_snap(x, 0.85, 14000, 2); synth::add_snap(x, 1.2, 14000, 3);
  Detector d;
  // wrist hits the table at the moment of the 2nd "snap"
  auto r = run(x, d, {850});
  TEST_ASSERT_EQUAL(1, r.stats.motion_vetoes);
  TEST_ASSERT_EQUAL(0, r.stats.triggers);
}

void test_impact_far_from_snap_does_not_veto() {
  auto x = synth::silence(3.0);
  synth::add_snap(x, 0.5, 14000, 1); synth::add_snap(x, 0.85, 14000, 2); synth::add_snap(x, 1.2, 14000, 3);
  Detector d;
  auto r = run(x, d, {2500});
  TEST_ASSERT_EQUAL(0, r.stats.motion_vetoes);
  TEST_ASSERT_EQUAL(1, r.stats.triggers);
}

void test_motion_disabled_skips_veto() {
  auto x = synth::silence(3.0);
  synth::add_snap(x, 0.5, 14000, 1); synth::add_snap(x, 0.85, 14000, 2); synth::add_snap(x, 1.2, 14000, 3);
  Detector d;
  d.set_motion_enabled(false);
  TEST_ASSERT_EQUAL(1, run(x, d, {850}).stats.triggers);
}

// ---- Stage 2 hook ----
static bool reject_all(const Candidate&, void*) { return false; }

void test_classifier_hook_can_reject() {
  auto x = synth::silence(3.0);
  synth::add_snap(x, 0.5, 14000, 1); synth::add_snap(x, 0.85, 14000, 2); synth::add_snap(x, 1.2, 14000, 3);
  Detector d;
  d.set_classifier(reject_all, nullptr);
  auto r = run(x, d);
  TEST_ASSERT_EQUAL(3, r.stats.classifier_rejects);
  TEST_ASSERT_EQUAL(0, r.stats.triggers);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_single_snap_is_a_candidate);
  RUN_TEST(test_silence_produces_nothing);
  RUN_TEST(test_speech_is_not_a_candidate);
  RUN_TEST(test_long_thud_is_not_a_candidate);
  RUN_TEST(test_click_ending_a_sound_fails_rise_time);
  RUN_TEST(test_consonant_glued_to_vowel_fails_post_quiet);
  RUN_TEST(test_click_right_after_speech_fails_pre_window);
  RUN_TEST(test_snaps_half_a_second_after_speech_still_trigger);
  RUN_TEST(test_floor_adapts_to_loud_room_and_still_hears_snap);
  RUN_TEST(test_faint_snap_in_loud_room_is_ignored);
  RUN_TEST(test_three_snaps_trigger);
  RUN_TEST(test_loud_snaps_in_a_very_quiet_room_trigger);
  RUN_TEST(test_a_snaps_tail_is_not_speech_for_the_next_snap);
  RUN_TEST(test_two_snaps_do_not_trigger);
  RUN_TEST(test_slow_snaps_do_not_trigger);
  RUN_TEST(test_pattern_unit_rules);
  RUN_TEST(test_knock_with_impact_is_vetoed);
  RUN_TEST(test_impact_far_from_snap_does_not_veto);
  RUN_TEST(test_motion_disabled_skips_veto);
  RUN_TEST(test_classifier_hook_can_reject);
  return UNITY_END();
}
