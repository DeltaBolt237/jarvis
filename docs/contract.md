# Device-to-backend contract, v1

**Frozen once M8 passes.** A feature that seems to need a change here is a signal to rethink
the feature, not the contract. If it truly must change, add `/v2/` alongside `/v1/`.

```
POST /v1/ask

Headers
  Authorization: Bearer <DEVICE_TOKEN>
  Content-Type:  audio/wav
  X-Device-Id:   <short device name>

Body
  Raw WAV. 16 kHz, 16-bit, mono. 15 seconds maximum.

Response 200
  Content-Type: audio/wav
  Body:         the spoken answer, same format
  X-Transcript: what the backend heard   (URL-encoded, for logs)
  X-Reply-Text: what the backend said    (URL-encoded, for logs)
  Server-Timing: stt;dur=…, brain;dur=…, tts;dur=…, total;dur=…

Response 4xx / 5xx
  Content-Type: audio/wav
  Body:         a short spoken error (or beeps if speech synthesis itself failed)
  X-Error:      machine-readable reason
```

| X-Error | Status | Spoken |
|---|---|---|
| `unauthorized` | 401 | "This device isn't authorized." |
| `bad_wav` | 400 | "I couldn't read that recording." |
| `bad_format` | 400 | "That recording was in the wrong format." |
| `too_long` | 413 | "That was too long. Keep it under fifteen seconds." |
| `empty_audio` | 400 | "I didn't hear anything." |
| `no_speech` | 422 | "I didn't catch that." |
| `stt_failed` | 502 | "My hearing is having trouble right now." |
| `brain_failed` | 502 | "I can't think right now. Try again in a moment." |
| `tts_failed` | 502 | (two beeps) |

`Server-Timing` is an addition the device ignores. Adding headers is
backward-compatible; removing or changing them isn't.

Executable spec: `backend/tests/test_contract.py`.
