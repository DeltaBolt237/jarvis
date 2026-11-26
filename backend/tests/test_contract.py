"""The device-to-backend contract, tested with fake stages (no models, no money).

These tests ARE the contract's executable spec: if one fails after a change,
the change broke the wristband.
"""
import io
import wave
from urllib.parse import unquote

import pytest
from fastapi.testclient import TestClient

from app.audio import pcm16_to_wav, tone_wav
from app.main import create_app
from app.pipeline import Pipeline

AUTH = {"Authorization": "Bearer test-token", "Content-Type": "audio/wav", "X-Device-Id": "pytest"}


def wav_of(seconds=1.0, rate=16000, width=2, ch=1) -> bytes:
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        w.setnchannels(ch); w.setsampwidth(width); w.setframerate(rate)
        w.writeframes(b"\x01\x00" * int(rate * seconds) * ch * (width // 2 or 1))
    return buf.getvalue()


def is_contract_wav(data: bytes) -> bool:
    with wave.open(io.BytesIO(data), "rb") as w:
        return (w.getframerate(), w.getsampwidth(), w.getnchannels()) == (16000, 2, 1) and w.getnframes() > 0


class Fakes:
    def __init__(self, transcript="what's on my calendar today", reply="You have a dentist at 2:30.",
                 stt_exc=None, brain_exc=None, tts_exc=None):
        self.transcript, self.reply = transcript, reply
        self.stt_exc, self.brain_exc, self.tts_exc = stt_exc, brain_exc, tts_exc
        self.spoken: list[str] = []

    def transcribe(self, wav):
        if self.stt_exc: raise self.stt_exc
        return self.transcript

    def answer(self, text):
        if self.brain_exc: raise self.brain_exc
        return self.reply

    def synthesize(self, text):
        if self.tts_exc: raise self.tts_exc
        self.spoken.append(text)
        return tone_wav(beeps=1)


def client_for(f: Fakes) -> TestClient:
    return TestClient(create_app(Pipeline(f.transcribe, f.answer, f.synthesize), warm=False))


def test_happy_path_returns_audio_and_log_headers():
    f = Fakes(transcript="what's on my calendar today?", reply="Dentist at 2:30, then Dana at 4.")
    r = client_for(f).post("/v1/ask", content=wav_of(), headers=AUTH)
    assert r.status_code == 200
    assert r.headers["content-type"] == "audio/wav"
    assert is_contract_wav(r.content)
    assert unquote(r.headers["x-transcript"]) == "what's on my calendar today?"
    assert unquote(r.headers["x-reply-text"]) == "Dentist at 2:30, then Dana at 4."
    assert f.spoken == ["Dentist at 2:30, then Dana at 4."]


@pytest.mark.parametrize("headers", [{}, {"Authorization": "Bearer wrong"}, {"Authorization": "test-token-but-no-bearer-x"}])
def test_bad_token_is_401_with_spoken_error(headers):
    r = client_for(Fakes()).post("/v1/ask", content=wav_of(), headers={"Content-Type": "audio/wav", **headers})
    assert r.status_code == 401
    assert r.headers["x-error"] == "unauthorized"
    assert is_contract_wav(r.content)  # errors are playable audio too


@pytest.mark.parametrize("body,code,status", [
    (b"not a wav", "bad_wav", 400),
    (wav_of(rate=44100), "bad_format", 400),
    (wav_of(ch=2), "bad_format", 400),
    (wav_of(seconds=16), "too_long", 413),
])
def test_bad_audio_rejected_with_spoken_reason(body, code, status):
    r = client_for(Fakes()).post("/v1/ask", content=body, headers=AUTH)
    assert r.status_code == status
    assert r.headers["x-error"] == code
    assert is_contract_wav(r.content)


def test_silence_or_noise_transcript_is_422():
    r = client_for(Fakes(transcript=" . ")).post("/v1/ask", content=wav_of(), headers=AUTH)
    assert r.status_code == 422 and r.headers["x-error"] == "no_speech"


@pytest.mark.parametrize("kw,code", [
    ({"stt_exc": RuntimeError("model died")}, "stt_failed"),
    ({"brain_exc": RuntimeError("api down")}, "brain_failed"),
])
def test_stage_failures_become_spoken_502(kw, code):
    r = client_for(Fakes(**kw)).post("/v1/ask", content=wav_of(), headers=AUTH)
    assert r.status_code == 502 and r.headers["x-error"] == code
    assert is_contract_wav(r.content)


def test_tts_failure_still_returns_playable_beeps():
    r = client_for(Fakes(tts_exc=RuntimeError("tts down"))).post("/v1/ask", content=wav_of(), headers=AUTH)
    assert r.status_code == 502 and r.headers["x-error"] == "tts_failed"
    assert is_contract_wav(r.content)


def test_unicode_transcript_header_is_url_encoded():
    f = Fakes(transcript="café at 3 — ok?", reply="Sure — café at 3.")
    r = client_for(f).post("/v1/ask", content=wav_of(), headers=AUTH)
    assert unquote(r.headers["x-transcript"]) == "café at 3 — ok?"
    r.headers["x-transcript"].encode("ascii")  # headers must be ASCII-safe for the ESP32 HTTP client


def test_exactly_15_seconds_is_allowed():
    r = client_for(Fakes()).post("/v1/ask", content=wav_of(seconds=15), headers=AUTH)
    assert r.status_code == 200


def test_unversioned_path_does_not_exist():
    r = client_for(Fakes()).post("/ask", content=wav_of(), headers=AUTH)
    assert r.status_code == 404
