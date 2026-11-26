# Brief 06: the backend (contract, free voice, tool loop)

*Status: contract and audio pipe verified end to end with local voice. The Claude-dependent
gates (M6 sensible answer, M7 ten calendar questions) wait on an API key.*

## 1. Lexicon

**API contract.** The promise between two components: endpoint, headers, body format, error
behavior. Ours is `docs/contract.md`. *Breaks if wrong:* the device is the expensive side to
change (reflash), so a contract change can brick a device you're wearing. *Confused with:* the
**implementation** behind it, which can change daily.

**Versioning (`/v1/`).** When the contract must change, serve `/v2/` *alongside* `/v1/` until
the firmware catches up. *Where:* `app/main.py`; a test asserts `/ask` without a version 404s.

**Idempotency.** Sending the same request twice has the same effect as once. `/v1/ask` is
*mostly* idempotent. The exception is the `remember` tool: a retried request could store a fact
twice. That's why `MemoryStore.remember` de-duplicates.

**Tool calling (tool use).** Claude doesn't run code; it *asks* for a tool by name with JSON
arguments. Our code runs it and sends back a `tool_result`. Repeat until Claude answers in
plain text. *Where:* `app/brain.py`. Capped at 4 rounds so a confused model can't spin.

**Serial latency budget.** STT, then the brain, then TTS run one after another, so their latencies *add*.
Measured here: STT 1.1–1.4 s, TTS 0.6–1.1 s, Claude about 2 s (estimate). The `Server-Timing` response
header reports each stage on every request.

**Secrets management.** API keys live only in `backend/.env` (gitignored). The device holds
exactly one secret, `DEVICE_TOKEN`, which can only ask questions. A lost wristband never
leaks a key.

**OAuth refresh token.** Google gives a short-lived *access token* (about 1 h) and a long-lived
*refresh token*. We store the refresh token as a secret and mint access tokens as needed.
*Where:* `tools/calendar.py`.

## 2. Decision record

**Free local voice (Whisper small.en + Kokoro-82M) instead of OpenAI's paid speech APIs.**
Constraint: no billing except Claude. "Free OpenAI speech-to-text" means OpenAI's *open
weights* (Whisper, MIT license), run locally. The *hosted* API is billed. Measured on a 4-core
CPU: Whisper base.en 0.5 s, **small.en 1.4 s**, large-v3-turbo 3.9–4.4 s (too slow for the 6 s budget).
Kokoro 0.6–1.1 s (best free quality) vs Piper 0.1 s (fast, more robotic). Chose small.en over
base.en although both were 100% on the test sentences, because the test audio was clean TTS:
noisy wrist audio is where the bigger model earns its second. Both alternatives are one
config line away (`STT_MODEL`, `TTS_ENGINE`).

**Removed the OpenAI code entirely instead of leaving it switched off.** A hard rule ("no
billing") is safest when the forbidden path *doesn't exist*. Then no config mistake can
enable it.

**Every error is playable audio, even when speech synthesis itself fails** (beeps generated
from math). The firmware has one code path: play the bytes. *Measured by:* contract tests
covering 401, 400, 413, 422 and 502, plus TTS-down.

**Manual tool loop instead of the SDK's tool runner.** The cap, the logging and the voice-
specific fallbacks are the interesting part; as about 20 explicit lines they're testable with a
scripted fake Claude (`tests/test_brain.py`). *Rejected:* the beta runner, which is fine but hides those.

**Fixture calendar alongside the real one.** The M7 gate needs a *known* calendar. A fixture
with a pinned clock makes all 10 answers checkable, and separates "Claude reasoned wrong" from
"OAuth broke".

## 3. Interview answers

**"Why is everything an audio response, even errors?"**
"The device is the expensive thing to change, so I kept it dumb: receive bytes, play bytes. If
errors were JSON, the firmware would need an error-handling branch for every failure. With
audio errors, a failure is just a sentence the user hears, and the device code never changes."

**"How did you pick the speech models?"**
"I measured the obvious candidates on the same CPU with a round-trip test: synthesize a sentence,
transcribe it back, compare. Then I picked against the latency budget, not the leaderboard. The
largest Whisper alone would use the whole budget."

## 4. What I can now debug

- **Bisect a voice pipeline by stage**: the echo brain isolates audio problems from reasoning
  problems; `Server-Timing` says which stage is slow.
- **Separate the model from the service** when reading any AI pricing page: open weights are free
  to run; hosted endpoints bill.
- **Verify a boundary from both sides**: the firmware's WAV writer is compiled natively and its output
  run through the backend validator, and a backend-generated reply is parsed by the firmware's parser.

## Honest edges

- No real Claude call has been made yet, so the system prompt and tool descriptions are untested
  against the model. The 10-question eval is the first real measure.
- Whisper hallucination on non-speech ("Thank you." from noise) is a known risk. Synthetic silence,
  room noise, fan noise, breath and keyboard clicks all transcribed to `''`, **with and without**
  `vad_filter`, so these tests don't show the VAD filter is what protects us. It stays on (it also trims
  silence, which is faster), but its protective value is unverified until real wrist audio is tried.
- Latency numbers are from a cloud CPU, not your laptop, and don't include WiFi or the tunnel.
