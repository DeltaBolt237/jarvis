"""Orchestration: speech to text -> brain -> text to speech.

The three stages are injected (plain callables), so tests can swap any of
them for a fake. This is what lets the whole contract be tested in CI with
no models loaded and no money spent.
"""
import logging
import time
from dataclasses import dataclass, field
from typing import Callable

from .audio import AudioError, tone_wav, validate_wav

log = logging.getLogger("jarvis.pipeline")

# Spoken error messages: the firmware has exactly one code path (play the bytes),
# so every failure must still be audio.
SPOKEN_ERRORS = {
    "unauthorized": "This device isn't authorized.",
    "bad_wav": "I couldn't read that recording.",
    "bad_format": "That recording was in the wrong format.",
    "too_long": "That was too long. Keep it under fifteen seconds.",
    "empty_audio": "I didn't hear anything.",
    "no_speech": "I didn't catch that.",
    "stt_failed": "My hearing is having trouble right now.",
    "brain_failed": "I can't think right now. Try again in a moment.",
    "tts_failed": "",  # can't speak if speaking failed -> beeps
}


@dataclass
class Result:
    status: int
    wav: bytes
    transcript: str = ""
    reply: str = ""
    error: str = ""
    timings: dict = field(default_factory=dict)


class Pipeline:
    def __init__(self, transcribe: Callable[[bytes], str], answer: Callable[[str], str], synthesize: Callable[[str], bytes]):
        self.transcribe, self.answer, self.synthesize = transcribe, answer, synthesize

    def speak_error(self, code: str, status: int, timings: dict | None = None, **kw) -> Result:
        text = SPOKEN_ERRORS.get(code, "Something went wrong.")
        try:
            wav = self.synthesize(text) if text else tone_wav()
        except Exception:  # noqa: BLE001 — TTS is down: beeps are still playable
            log.exception("[TTS] failed while speaking an error")
            wav = tone_wav()
        return Result(status=status, wav=wav, error=code, timings=timings or {}, **kw)

    def run(self, wav_in: bytes) -> Result:
        t = {}
        t0 = time.perf_counter()

        try:
            validate_wav(wav_in)
        except AudioError as e:
            status = 413 if e.code == "too_long" else 400
            log.info("[ASK] rejected audio: %s", e)
            return self.speak_error(e.code, status)

        try:
            transcript = self.transcribe(wav_in)
        except Exception:  # noqa: BLE001
            log.exception("[STT] failed")
            return self.speak_error("stt_failed", 502)
        t["stt"] = time.perf_counter() - t0
        if not transcript or len(transcript.strip(" .,!?")) < 2:
            return self.speak_error("no_speech", 422, t)

        t1 = time.perf_counter()
        try:
            reply = self.answer(transcript)
        except Exception:  # noqa: BLE001
            log.exception("[BRAIN] failed")
            return self.speak_error("brain_failed", 502, t, transcript=transcript)
        t["brain"] = time.perf_counter() - t1

        t2 = time.perf_counter()
        try:
            wav_out = self.synthesize(reply)
        except Exception:  # noqa: BLE001
            log.exception("[TTS] failed")
            return Result(502, tone_wav(), transcript, reply, "tts_failed", t)
        t["tts"] = time.perf_counter() - t2
        t["total"] = time.perf_counter() - t0
        log.info("[ASK] heard=%r said=%r timings=%s", transcript, reply,
                 {k: round(v, 2) for k, v in t.items()})
        return Result(200, wav_out, transcript, reply, timings=t)
