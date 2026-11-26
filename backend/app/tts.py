"""Text to speech — local Kokoro-82M (default) or Piper. Free, runs on this machine.

Returns a contract-format WAV (16 kHz / 16-bit / mono).
"""
from .config import get_settings


def _impl():
    if get_settings().tts_engine == "piper":
        from .voice import piper_tts as m
    else:
        from .voice import kokoro_tts as m
    return m


def warm_up() -> None:
    _impl().synthesize("Ready.")


def synthesize(text: str) -> bytes:
    return _impl().synthesize(text)
