"""WAV in, WAV out — the only audio format the contract knows.

Contract: 16 kHz, 16-bit signed little-endian, mono, <= 15 s.
"""
import io
import math
import struct
import wave

import numpy as np
from scipy.signal import resample_poly

SAMPLE_RATE = 16_000
SAMPLE_WIDTH = 2  # bytes -> 16-bit
CHANNELS = 1
MAX_SECONDS = 15


class AudioError(ValueError):
    """Raised with a machine-readable code that becomes the X-Error header."""

    def __init__(self, code: str, detail: str):
        super().__init__(detail)
        self.code = code


def validate_wav(data: bytes) -> float:
    """Check the upload matches the contract. Returns duration in seconds.

    Validation happens at the edge so every later stage can trust its input
    (and so a firmware bug shows up as a precise X-Error, not a vendor 400).
    """
    try:
        with wave.open(io.BytesIO(data), "rb") as w:
            rate, width, ch, frames = w.getframerate(), w.getsampwidth(), w.getnchannels(), w.getnframes()
    except (wave.Error, EOFError) as e:
        raise AudioError("bad_wav", f"not a readable WAV file: {e}") from e
    if (rate, width, ch) != (SAMPLE_RATE, SAMPLE_WIDTH, CHANNELS):
        raise AudioError(
            "bad_format",
            f"expected {SAMPLE_RATE} Hz / {SAMPLE_WIDTH*8}-bit / mono, got {rate} Hz / {width*8}-bit / {ch} ch",
        )
    duration = frames / rate
    if duration > MAX_SECONDS + 0.05:
        raise AudioError("too_long", f"{duration:.1f}s exceeds {MAX_SECONDS}s")
    if frames == 0:
        raise AudioError("empty_audio", "WAV contains no samples")
    return duration


def pcm16_to_wav(pcm: bytes, rate: int = SAMPLE_RATE) -> bytes:
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        w.setnchannels(CHANNELS)
        w.setsampwidth(SAMPLE_WIDTH)
        w.setframerate(rate)
        w.writeframes(pcm)
    return buf.getvalue()


def resample_pcm16(pcm: bytes, src_rate: int, dst_rate: int = SAMPLE_RATE) -> bytes:
    """Polyphase resample of 16-bit mono PCM (includes the anti-alias low-pass)."""
    if src_rate == dst_rate:
        return pcm
    x = np.frombuffer(pcm, dtype="<i2").astype(np.float32)
    g = math.gcd(src_rate, dst_rate)
    y = resample_poly(x, dst_rate // g, src_rate // g)
    return np.clip(np.round(y), -32768, 32767).astype("<i2").tobytes()


def tone_wav(freq: float = 440.0, seconds: float = 0.25, beeps: int = 2) -> bytes:
    """Last-resort playable audio when even TTS is down: a couple of short beeps.

    The contract promises *playable audio on every response*; this keeps the
    promise when the speech vendor is the thing that failed.
    """
    n = int(SAMPLE_RATE * seconds)
    gap = b"\x00\x00" * int(SAMPLE_RATE * 0.12)
    beep = b"".join(
        struct.pack("<h", int(8000 * math.sin(2 * math.pi * freq * i / SAMPLE_RATE))) for i in range(n)
    )
    return pcm16_to_wav((beep + gap) * beeps)
