# Handoff for the next Claude session

Read this first, then `docs/status.md` (the ledger of what is proven) and the original
handoff PDF's rules, which are summarized below.

## The owner and how to work with them

- Python-comfortable, not a professional developer; building this as a learning and portfolio project.
- **Teaching matters more than the code.** Explain the why, name the rejected alternative, and when
  something breaks, teach the diagnostic before applying the fix. Learning briefs
  (`docs/brief-NN-*.md`: lexicon, decision record, interview answers, what I can now debug) are a
  required deliverable for each milestone.
- **No billing anywhere except the Claude API** (small balance). Voice is local and free. Never add a
  paid service.
- **Commits are authored only by the owner**: no Co-Authored-By or Claude-Session trailers, ever.
  Git identity: `Ishaan A`.
- Don't skip a milestone gate or declare one done without observing it. Don't change the
  `/v1/ask` contract after M8. Never modify or import from CIVIL (a separate project).

## State at handoff (end of the first session)

- All software that can be built without hardware or a Claude key is done: backend (35 tests),
  firmware (10 device envs build clean, 32 native tests), docs.
- Every gate still open needs **the Claude key** (M6, M7, M11) or **the hardware** (M0–M5, M8–M10, M12).
  See `docs/status.md`.
- Default model: `claude-sonnet-5-5` (owner's choice). Plan: run `scripts/eval_calendar.py` on Sonnet;
  if 10/10, try Haiku 5.5 and keep the cheapest that passes.
- The owner was choosing "my own machine" for the API key; one key per location is the plan.

## Environment notes (cloud sessions)

- Network hosts already allowed on the owner's Default environment: `api.registry.platformio.org`,
  `dl.registry.platformio.org`, `huggingface.co`, `cdn-lfs.huggingface.co`, `cas-bridge.xethub.hf.co`,
  `us.aws.cdn.hf.co`. GitHub release downloads (Kokoro model files) also work.
- Set `HF_HUB_DISABLE_XET=1` (already defaulted in `backend/app/config.py`) or Whisper downloads hit a blocked host.
- Rebuild a fresh container: `cd backend && python3 -m venv .venv && .venv/bin/pip install -r requirements.txt && scripts/fetch_models.sh`;
  `pip install platformio` then `cd firmware && pio test -e native`.
- PlatformIO: keep `lib_ldf_mode = chain` (deep+/chain+ can't find `Network.h`; the library's registered name is `Networking`).

## Hard-won findings (don't re-learn these)

- **Mutation-check every rule**: delete it, and confirm some test fails. This found an untested
  rise-time rule, a test fixture that truncated snaps at exactly 40 ms (hiding a real bug), and a
  tail-erasure rule the sweep couldn't see.
- **Synthetic data flatters.** Plosive-heavy TTS speech (not the gentle synthetic speech) exposed
  false triggers; held-out voices confirmed the fix. Replace synthetic audio with the owner's real
  recordings (M1/M4) as soon as they exist: `tools/replay`, `tools/sweep`, `tools/replay --endpoint`.
- Mic must claim I2S port 0 (the only PDM-RX port on the S3); amp uses port 1.
- Haptic is on D7: D8–D10 are the Sense board's microSD SPI lines; D6 is UART0 TX, which the bootloader drives at boot.
- Whisper returned `''` on synthetic noise with and without `vad_filter`, so the VAD's anti-hallucination value is unverified.

## Next steps

1. Owner adds `ANTHROPIC_API_KEY` to `backend/.env` on the laptop and runs the M6 curl and the M7 eval.
2. Owner flashes `m0_blink`, then Seeed's unmodified mic example, then `m0_mic` (`docs/m0-mic-diagnostics.md`).
3. Owner orders the MAX98357A + speaker, LiPo, and coin motor (needed for M9/M12).
4. When real recordings arrive, re-tune the detector and endpointer against them, and update the briefs.
