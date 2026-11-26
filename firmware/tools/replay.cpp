// Run the EXACT firmware detector (lib/snapcore) over WAV files on the laptop.
//
// Use it to tune thresholds against real recordings instead of re-flashing:
//   make -C tools replay
//   tools/replay day_on_wrist.wav            # prints every candidate/snap/trigger
//   tools/replay --gate-only speech/*.wav    # M3: count Stage 1 false positives
//
// Input: 16 kHz, 16-bit, mono WAV (what M1 records and the backend receives).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "../lib/snapcore/endpoint.h"
#include "../lib/snapcore/snapcore.h"

static bool load_wav(const char* path, std::vector<int16_t>& out) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  std::vector<uint8_t> b;
  uint8_t tmp[65536];
  size_t n;
  while ((n = fread(tmp, 1, sizeof(tmp), f)) > 0) b.insert(b.end(), tmp, tmp + n);
  fclose(f);
  if (b.size() < 44 || memcmp(&b[0], "RIFF", 4) || memcmp(&b[8], "WAVE", 4)) return false;
  size_t p = 12;
  unsigned rate = 0, ch = 0, bits = 0;
  while (p + 8 <= b.size()) {
    uint32_t sz = b[p + 4] | b[p + 5] << 8 | b[p + 6] << 16 | (uint32_t)b[p + 7] << 24;
    if (!memcmp(&b[p], "fmt ", 4)) {
      ch = b[p + 10] | b[p + 11] << 8;
      rate = b[p + 12] | b[p + 13] << 8 | b[p + 14] << 16 | (uint32_t)b[p + 15] << 24;
      bits = b[p + 22] | b[p + 23] << 8;
    } else if (!memcmp(&b[p], "data", 4)) {
      if (rate != 16000 || ch != 1 || bits != 16) {
        fprintf(stderr, "%s: need 16 kHz mono 16-bit, got %u Hz %u ch %u bit\n", path, rate, ch, bits);
        return false;
      }
      size_t avail = b.size() - p - 8, len = sz < avail ? sz : avail;
      out.resize(len / 2);
      memcpy(out.data(), &b[p + 8], (len / 2) * 2);
      return true;
    }
    p += 8 + sz + (sz & 1);
  }
  return false;
}

int main(int argc, char** argv) {
  bool gate_only = false, quiet = false, endpoint = false;
  const char* sim_out = nullptr;
  int files = 0;
  unsigned long tot_c = 0, tot_s = 0, tot_t = 0;
  double tot_sec = 0;
  for (int a = 1; a < argc; ++a) {
    if (!strcmp(argv[a], "--gate-only")) { gate_only = true; continue; }
    if (!strcmp(argv[a], "-q")) { quiet = true; continue; }
    if (!strcmp(argv[a], "--endpoint")) { endpoint = true; continue; }
    if (!strcmp(argv[a], "--simulate") && a + 1 < argc) { sim_out = argv[++a]; continue; }
    std::vector<int16_t> x;
    if (!load_wav(argv[a], x)) { fprintf(stderr, "skip %s\n", argv[a]); continue; }
    if (endpoint) {
      // Treat the file as a post-trigger recording starting at t=0. Floor:
      // the room level a gate would have learned (here: a quiet-room default).
      snap::Endpointer ep(7500);
      uint32_t el = 0;
      const char* why = "ran out of audio";
      for (size_t i = 0; i + 160 <= x.size(); i += 160) {
        el = (uint32_t)((i + 160) / 16);
        auto st = ep.feed(snap::TransientGate::frame_energy(&x[i], 160), el);
        if (st == snap::Endpointer::State::Done) { why = "end of speech"; break; }
        if (st == snap::Endpointer::State::NoSpeech) { why = "NO SPEECH"; break; }
      }
      printf("%s: %.1fs  stopped at %.2fs (%s), would send %.2fs\n", argv[a], x.size() / 16000.0, el / 1000.0, why,
             ep.trim_ms() / 1000.0);
      continue;
    }
    snap::Detector d;
    d.set_motion_enabled(false);  // no accelerometer data in a WAV
    const int F = d.gate().config().frame_samples;
    for (size_t i = 0; i + F <= x.size(); i += F) {
      uint32_t t = (uint32_t)(i / 16);
      snap::Event e = d.process_audio(&x[i], t);
      if (e == snap::Event::None) continue;
      const auto& c = d.last_candidate();
      // Without motion the veto window is skipped, so a candidate is confirmed as
      // a Snap in the same frame: report the gate's view for both events.
      if (!quiet && (e == snap::Event::Candidate || e == snap::Event::Snap || e == snap::Event::Trigger))
        printf("%s  %7.3fs  candidate  ratio=%.1f dur=%dms floor=%.0f\n", argv[a], c.t_ms / 1000.0, c.peak_ratio,
               c.dur_frames * 10, d.gate().noise_floor());
      if (sim_out && e == snap::Event::Trigger) {
        // Simulate the device: from the trigger, record with the firmware's
        // endpointer exactly as src/recorder.cpp does, and write the WAV the
        // device would POST to /v1/ask.
        snap::Endpointer ep(d.gate().noise_floor());
        size_t start = i + F, j = start;
        snap::Endpointer::State st = snap::Endpointer::State::Waiting;
        for (; j + F <= x.size(); j += F) {
          st = ep.feed(snap::TransientGate::frame_energy(&x[j], F), (uint32_t)((j + F - start) / 16));
          if (st == snap::Endpointer::State::Done || st == snap::Endpointer::State::NoSpeech) break;
        }
        size_t n = st == snap::Endpointer::State::NoSpeech ? 0 : std::min(j - start, (size_t)ep.trim_ms() * 16);
        FILE* o = fopen(sim_out, "wb");
        uint8_t h[44] = {'R','I','F','F'};
        uint32_t db = (uint32_t)(n * 2), v;
        v = 36 + db; memcpy(h + 4, &v, 4); memcpy(h + 8, "WAVEfmt ", 8);
        v = 16; memcpy(h + 16, &v, 4); uint16_t u = 1; memcpy(h + 20, &u, 2); memcpy(h + 22, &u, 2);
        v = 16000; memcpy(h + 24, &v, 4); v = 32000; memcpy(h + 28, &v, 4);
        u = 2; memcpy(h + 32, &u, 2); u = 16; memcpy(h + 34, &u, 2); memcpy(h + 36, "data", 4); memcpy(h + 40, &db, 4);
        fwrite(h, 1, 44, o); fwrite(&x[start], 2, n, o); fclose(o);
        printf("%s  %7.3fs  *** TRIGGER *** -> recorded %.2fs to %s\n", argv[a], t / 1000.0, n / 16000.0, sim_out);
        break;
      }
      if (!quiet && !gate_only && e == snap::Event::Trigger)
        printf("%s  %7.3fs  *** TRIGGER ***\n", argv[a], t / 1000.0);
    }
    const auto& s = d.stats();
    const auto& g = d.gate().stats();
    double sec = x.size() / 16000.0;
    printf("%s: %.1fs  candidates=%lu snaps=%lu triggers=%lu | onsets=%lu rejected: rise=%lu dur=%lu pre=%lu post=%lu\n",
           argv[a], sec, (unsigned long)s.candidates, (unsigned long)s.snaps, (unsigned long)s.triggers,
           (unsigned long)g.onsets, (unsigned long)g.rej_rise, (unsigned long)g.rej_dur, (unsigned long)g.rej_pre,
           (unsigned long)g.rej_post);
    tot_c += s.candidates; tot_s += s.snaps; tot_t += s.triggers; tot_sec += sec; ++files;
  }
  if (files > 1)
    printf("TOTAL %d files, %.1f min: candidates=%lu (%.1f/hour) snaps=%lu triggers=%lu\n", files, tot_sec / 60,
           tot_c, tot_c * 3600.0 / (tot_sec > 0 ? tot_sec : 1), tot_s, tot_t);
  return 0;
}
