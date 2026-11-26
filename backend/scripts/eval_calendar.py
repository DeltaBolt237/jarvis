"""M7 gate: ten scripted calendar questions against the known test calendar.

Uses the REAL brain (Claude) with the FIXTURE calendar and a pinned clock
(Tue 2026-12-01 08:00 America/Los_Angeles), so every answer is checkable.

COSTS MONEY: 10 questions, ~2 Claude calls each (one tool round).
Rough estimate: ~5-15 cents per run on Sonnet 5.5 (the default), ~0.5 cents on
Haiku 5.5 (JARVIS_MODEL=claude-haiku-5-5). Check usage in the Console after the first run.

Run:   CALENDAR_BACKEND=fixture .venv/bin/python scripts/eval_calendar.py
       add --audio to also round-trip each question through local TTS->STT
"""
import argparse
import os
import sys
import time
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
os.environ.setdefault("CALENDAR_BACKEND", "fixture")
os.environ.setdefault("JARVIS_TZ", "America/Los_Angeles")
os.environ.setdefault("MEMORY_PATH", "/tmp/jarvis-eval-memory.json")  # isolate from real memory

NOW = datetime(2026, 12, 1, 8, 0, tzinfo=ZoneInfo("America/Los_Angeles"))

# (question, list of requirement groups). Each group is satisfied if ANY of its
# alternatives appears in the reply (case-insensitive). All groups must pass.
CASES = [
    ("What's on my calendar today?",                 [["dentist"], ["dana"], ["standup"]]),
    ("When is my dentist appointment?",             [["2:30", "two thirty", "half past two"]]),
    ("What time is my call with Dana?",             [["4", "four"]]),
    ("Do I have anything tomorrow evening?",         [["gym"], ["6", "six"]]),
    ("What's my first meeting tomorrow?",            [["standup"], ["9:30", "nine thirty"]]),
    ("When does my flight to Seattle leave?",        [["thursday"], ["5:15", "five fifteen"]]),
    ("Whose birthday is on Friday?",                 [["mom", "mother"]]),
    ("What am I doing Saturday morning?",            [["hike"], ["sam"]]),
    ("Who did I have lunch with yesterday?",         [["priya"]]),
    ("Am I free Thursday afternoon before my flight?", [["yes", "free", "nothing"]]),
]


def passes(reply: str, groups) -> bool:
    r = reply.lower()
    return all(any(alt.lower() in r for alt in group) for group in groups)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--audio", action="store_true", help="round-trip questions through local TTS->STT first")
    args = ap.parse_args()

    from app.brain import Brain
    from app.config import get_settings
    from app.tools.registry import ToolRegistry

    s = get_settings()
    if s.calendar_backend != "fixture":
        sys.exit("refusing to run: CALENDAR_BACKEND must be 'fixture' (the known test calendar)")
    brain = Brain(s, ToolRegistry(s))
    if args.audio:
        from app import stt, tts

    ok = 0
    for i, (q, groups) in enumerate(CASES, 1):
        heard = q
        if args.audio:
            heard = stt.transcribe(tts.synthesize(q))
        t = time.perf_counter()
        reply = brain.answer(heard, now=NOW)
        dt = time.perf_counter() - t
        good = passes(reply, groups)
        ok += good
        print(f"{'PASS' if good else 'FAIL'} {i:2d} ({dt:4.1f}s) Q: {heard}\n           A: {reply}")
    print(f"\n{ok}/{len(CASES)} correct — M7 gate {'PASSED' if ok == len(CASES) else 'NOT passed'}  (model={s.model}, effort={s.effort})")
    sys.exit(0 if ok == len(CASES) else 1)


if __name__ == "__main__":
    main()
