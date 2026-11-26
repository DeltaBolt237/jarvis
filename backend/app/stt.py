"""Speech to text — local Whisper. Free: no API, no key, no billing.

One function; swapping engines is a change to this file only.
Model choice (measured, see docs/brief-06-backend.md): small.en.
"""
from functools import lru_cache

from .config import get_settings
from .voice.whisper_stt import WhisperSTT


@lru_cache(maxsize=1)
def _engine() -> WhisperSTT:
    return WhisperSTT(get_settings().stt_model)


def warm_up() -> None:
    _engine()


def transcribe(wav: bytes) -> str:
    return _engine().transcribe(wav)
