from zoneinfo import ZoneInfo

import numpy as np
import pytest

from app import audio
from app.tools.calendar import FixtureCalendar
from app.tools.memory import MemoryStore
from tests.conftest import FIXTURES

TZ = ZoneInfo("America/Los_Angeles")
CAL = FixtureCalendar(FIXTURES / "test_calendar.json", TZ)


def titles(a, b): return [e["title"] for e in CAL.events(a, b)]


def test_single_day_is_sorted_and_bounded():
    assert titles("2026-12-01", "2026-12-01") == ["Team standup", "Dentist", "Call with Dana"]


def test_all_day_event_appears_on_its_day_only():
    assert "Mom's birthday" in titles("2026-12-04", "2026-12-04")
    assert "Mom's birthday" not in titles("2026-12-03", "2026-12-03")
    assert "Mom's birthday" not in titles("2026-12-05", "2026-12-05")


def test_reversed_range_is_tolerated():
    assert titles("2026-12-02", "2026-11-30") == titles("2026-11-30", "2026-12-02")


def test_memory_roundtrip_and_dedup(tmp_path):
    m = MemoryStore(tmp_path / "m.json")
    assert m.facts() == []
    assert m.remember("Manager is Dana") == "Remembered."
    assert m.remember("Manager is Dana") == "Already known."
    assert MemoryStore(tmp_path / "m.json").facts() == ["Manager is Dana"]


def test_corrupt_memory_file_does_not_crash(tmp_path):
    p = tmp_path / "m.json"; p.write_text("{nope")
    assert MemoryStore(p).facts() == []


def test_resample_preserves_duration_and_tone():
    rate = 24000
    t = np.arange(rate) / rate
    pcm = (8000 * np.sin(2 * np.pi * 440 * t)).astype("<i2").tobytes()
    out = np.frombuffer(audio.resample_pcm16(pcm, rate, 16000), dtype="<i2")
    assert len(out) == 16000
    spectrum = np.abs(np.fft.rfft(out))
    assert abs(np.argmax(spectrum) - 440) <= 1  # 1 Hz bins at 1 s


def test_tone_wav_is_contract_format():
    assert audio.validate_wav(audio.tone_wav()) > 0


@pytest.mark.parametrize("bad", [b"", b"RIFF"])
def test_validate_rejects_garbage(bad):
    with pytest.raises(audio.AudioError):
        audio.validate_wav(bad)
