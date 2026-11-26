// Sensitivity sweep: where does the detector stop hearing snaps?
// Randomized three-snap trials over snap loudness, decay, timing jitter and room
// noise. Prints the trigger rate per condition. Synthetic — use it to know which
// conditions to test FIRST on the wrist, not as a claim about real performance.
//   make -C tools sweep && tools/sweep
#include <math.h>
#include <stdio.h>

#include "../lib/snapcore/snapcore.h"
#include "../test/synth.h"

static bool trial(float snap_amp, float decay_ms, float noise_amp, float gap_ms, uint32_t seed) {
  auto x = synth::silence(4.0, noise_amp, seed);
  synth::Rng r; r.s = seed * 7919u + 1;
  float t = 1.5f;
  for (int k = 0; k < 3; ++k) {
    float a = snap_amp * (0.75f + 0.5f * (r.next() * 0.5f + 0.5f));  // ±25% per snap
    size_t i0 = (size_t)(t * synth::SR);
    synth::Rng n; n.s = seed + k * 31u;
    for (int s = 0; s < synth::SR * 12 / 100 && i0 + s < x.size(); ++s) {  // natural 120 ms tail (not truncated)
      float tt = s / (float)synth::SR;
      float env = tt < 0.001f ? tt / 0.001f : expf(-(tt - 0.001f) / (decay_ms / 1000.f));
      x[i0 + s] = (int16_t)fmaxf(-32768.f, fminf(32767.f, x[i0 + s] + a * env * n.next()));
    }
    t += (gap_ms + 80.f * r.next()) / 1000.f;  // ±80 ms human timing jitter
  }
  snap::Detector d;
  for (size_t i = 0; i + 160 <= x.size(); i += 160) {
    d.add_motion(0, 0, 1000, (uint32_t)(i / 16));
    if (d.process_audio(&x[i], (uint32_t)(i / 16)) == snap::Event::Trigger) return true;
  }
  return false;
}

static void row(const char* label, float amp, float decay, float noise, float gap) {
  int hit = 0;
  const int N = 200;
  for (int s = 1; s <= N; ++s) hit += trial(amp, decay, noise, gap, s);
  printf("  %-34s %5.1f%%%s\n", label, 100.0 * hit / N, hit * 10 < N * 9 ? "   <-- below 9/10" : "");
}

int main() {
  puts("Trigger rate over 200 randomized trials each (baseline: amp 14000, decay 8 ms, noise 150, gap 350 ms)");
  puts("Snap loudness:");
  for (float a : {2000.f, 4000.f, 7000.f, 14000.f, 28000.f}) { char l[64]; snprintf(l, 64, "amp %5.0f", a); row(l, a, 8, 150, 350); }
  puts("Snap decay (longer = more 'clap-like'):");
  for (float d : {3.f, 8.f, 12.f, 18.f, 25.f}) { char l[64]; snprintf(l, 64, "decay %2.0f ms", d); row(l, 14000, d, 150, 350); }
  puts("Room noise (uniform amplitude):");
  for (float n : {50.f, 150.f, 600.f, 1500.f, 3000.f}) { char l[64]; snprintf(l, 64, "noise %4.0f", n); row(l, 14000, 8, n, 350); }
  puts("Snap spacing:");
  for (float g : {150.f, 250.f, 350.f, 450.f, 550.f}) { char l[64]; snprintf(l, 64, "gap %3.0f ms (±80 jitter)", g); row(l, 14000, 8, 150, g); }
  return 0;
}
