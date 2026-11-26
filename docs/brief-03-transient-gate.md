# Brief 03: the transient gate (Stage 1), and how testing changed its design

*Status: logic built and tested on the laptop; the on-wrist gate (M3) is not yet observed.*

## 1. Lexicon

**Frame / hop.** The detector cuts audio into 10 ms frames (160 samples at 16 kHz) and makes one
decision per frame. Frames here don't overlap, so the hop is also 10 ms. *Breaks if wrong:* frames too long
smear a 10 ms snap into background; too short and the energy estimate is noisy. *Where:*
`GateConfig::frame_samples`. *Confused with:* **window**, the span a feature looks at
(our pre-window is 30 frames).

**Short-time energy (mean square).** The average of sample² over one frame. That's the loudness
of that 10 ms. *Where:* `TransientGate::frame_energy`. *Confused with:* **amplitude/peak**.
Energy squares the signal, so a 2× louder sound has 4× the energy, and ratios in this
code are energy ratios (12× energy ≈ +11 dB).

**Noise floor.** The detector's running estimate of "how loud is this room when nothing is
happening". Every threshold is a multiple of it. That is what **adaptive threshold** means.
*Breaks if wrong:* see the decision record. Ours rises slowly and falls fast.

**Attack (rise) time.** How quickly a sound goes from quiet to its peak. A snap's crack is
about 1 ms; a voice takes tens of ms. *Where:* the rise test (`max_rise_frames`).

**Hysteresis.** Different thresholds for *start* (12× floor) and *end* (4× floor), so a sound
hovering near one line doesn't flicker on/off. *Confused with:* **debouncing**, the same idea
for a mechanical switch, done in time rather than level.

**False positive vs false negative.** FP = it fired on something that wasn't a snap (a "t" in
"take"). FN = you snapped and it didn't fire. Every threshold trades one for the other. The v1
targets set both: ≤ 1 FP per 8 h, ≥ 9 in 10 detections.

**SNR (signal-to-noise ratio).** How far the signal is above the floor. Our `peak_ratio` log
field is an energy SNR for one transient.

## 2. Decision record

**Asymmetric noise floor (slow up, fast down) instead of one smoothing rate.** A symmetric
0.5 s floor rose during a 130 ms "door swing" sound, so the latch click at the end looked
like a snap. A test caught it. *Constraint:* the floor must mean "quietest recent level", so
a few hundred ms of sound must not raise it. *Measured by:* `test_click_ending_a_sound_fails_rise_time`,
which failed with the symmetric floor and passes now. This is a cheap form of what audio
engineers call minimum-statistics noise estimation.

**Isolation tests (quiet before and after) added to the energy gate.** Replaying the real
firmware detector over plosive-heavy synthesized speech produced **12 false candidates in
48 s, and one full false 3-snap trigger**, all on "p/t/k" bursts. Energy shape can't separate
them: a plosive *is* a short broadband click. What differs is context: **a snap is an
isolated click; a consonant is glued to a vowel.** So: at most 5 loud frames in the 300 ms
before onset, and 60 ms of quiet after. *Result:* 0 false candidates on those files, and 0 on a
**held-out** set (24 files, 3 voices never used while tuning). *Cost:* about 60 ms more trigger
latency (measured total: 90 ms after the third snap, against a 500 ms budget). *Rejected:* waiting
for the TinyML classifier to fix it. That's the expensive stage, and the cascade principle says
the cheap stages should remove what they cheaply can.

**Pure C++ detector, tested natively, instead of logic written against Arduino.** The same
source compiles for the ESP32 and the laptop, so 18 tests and the `replay` tool run in under a
second with no flashing. *Rejected:* testing on the device with serial prints, a 30 s
edit-flash-observe loop with no repeatable inputs.

## 3. Interview answers

**"How do you keep a wake gesture from false-triggering on speech?"**
"Cascade from cheap to expensive. An energy gate with an adaptive floor finds sharp, short
transients. Then two context checks: quiet before and quiet after, because consonants come
attached to vowels and snaps don't. That took plosive-heavy speech from 12 false candidates to
zero, and it held on a held-out set. Then an accelerometer veto for impacts, then a three-snap
timing pattern. A small classifier comes last, and only if the measured false-positive rate
justifies it."

**"How did you know your tests were any good?"**
"I broke the code on purpose. I deleted each rule and checked a test failed. For the rise-time
rule, none did at first: my synthetic sounds were all rejected by the duration rule, so the
rise test was unverified. Writing a test that isolates it exposed a real design flaw in the
noise floor."

## 4. What I can now debug

- **"My tests pass" is not evidence until a test can fail.** Mutation-check: remove the rule
  and watch for a red test.
- **Synthetic data flatters you.** The speech-shaped test signal passed; *realistic* speech
  failed. Test on the most realistic data you can get. Then remember tuning data isn't proof,
  and hold some back.
- **When a test fails, ask which assumption it broke** (here: "the floor only tracks the room"),
  not just which line to change.

## Addendum: the sensitivity sweep (`tools/sweep`)

Hand-written tests check the cases you thought of. A **sweep** runs thousands of randomized
trials across each condition and shows where behavior breaks. Ours found a bug no test had:

| Condition | Before | After |
|---|---|---|
| Loud snap (amp 28000) | **28%** | 100% |
| Very quiet room (noise 50) | **5%** | 100% |
| Slightly slower decay (12 ms) | **0%** | 99.5% |

**One root cause, three symptoms.** "Duration" was time above a fixed multiple of the *noise floor*,
so a louder snap or a quieter room left the exponential tail above the line longer, and a normal snap
was rejected as "too long". The fix measures duration **relative to the sound's own peak** (time to
fall 20 dB, like an acoustic decay measurement). Two follow-on fixes were needed so the change
didn't break the isolation tests: post-quiet judges "loud" against the click's peak, and a click's
decaying tail is erased from the pre-window history so it can't count as speech for the next snap.

**Why the unit tests never saw it:** the synthetic-snap generator truncated every snap at exactly
40 ms, the duration limit itself. The test fixture made the bug structurally invisible. Then the sweep
had the same blind spot (50 ms tails) for the tail-erasure case. *Lesson:* **your test data generator is
code too, and its simplifications are assumptions.** Ask what your fixtures can't produce.

What remains below 9/10 is by design or physics: decays ≥ 18 ms (clap-like; the duration rule),
very loud rooms (a signal-to-noise limit), and spacings outside 100–600 ms (the pattern window;
tune to your real cadence).

## Addendum: endpointing (when has the user stopped talking?)

Same method, same kind of finding. The end-of-speech logic moved into `lib/snapcore/endpoint.*`
(pure C++, 7 native tests). Two things the tests found:
- **A snap's tail looks like speech for 30 ms.** A 3-frame onset rule let one click count as "the user
  started talking", so it's now 6 frames (60 ms; a syllable lasts 100+ ms).
- **A flat 1.0 s silence limit cut off "Remind me, [0.9 s] what time is my dentist?"** (TTS replay).
  The fix is adaptive: utterances under 1.2 s of speech wait 1.6 s, longer ones 1.0 s. *Cost, measured:*
  short questions like "Is it going to rain?" now end 0.6 s later. *Rejected:* a flat 1.6 s, which
  adds 0.6 s to every question.

Lexicon: **endpointing** = deciding the utterance is over. *Confused with* **VAD** (voice
activity detection), which classifies each frame as speech or not. Endpointing is the
*policy* built on top of VAD's per-frame answers.

## Honest edges (not learned yet)

- None of this has heard a real wrist microphone. Real snaps, sleeves, and keyboards will move the
  thresholds. `tools/replay` exists so that tuning uses recordings, not reflashes.
- Claps weren't modeled at all. A clap is also an isolated short transient, so it will likely pass
  Stage 1. That's Stage 2's job (the `clap` class).
