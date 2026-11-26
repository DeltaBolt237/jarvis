"""The tool loop, driven by a scripted fake Claude (no API calls, no cost)."""
from datetime import datetime
from types import SimpleNamespace as NS
from zoneinfo import ZoneInfo

from app.brain import MAX_TOOL_ROUNDS, Brain, build_system_prompt
from app.config import get_settings
from app.tools.registry import ToolRegistry

TZ = ZoneInfo("America/Los_Angeles")
NOW = datetime(2026, 12, 1, 8, 0, tzinfo=TZ)


def text(t): return NS(type="text", text=t)
def tool(id_, name, inp): return NS(type="tool_use", id=id_, name=name, input=inp)
def msg(stop, *blocks): return NS(stop_reason=stop, content=list(blocks))


class FakeClient:
    """Plays back scripted responses and records every request."""
    def __init__(self, *responses):
        self.responses, self.calls = list(responses), []
        self.beta = NS(messages=NS(create=self._create))

    def _create(self, **kw):
        # snapshot messages: the brain mutates the list after the call
        self.calls.append({**kw, "messages": [dict(m) for m in kw["messages"]]})
        return self.responses.pop(0)


def make_brain(*responses):
    s = get_settings()
    client = FakeClient(*responses)
    return Brain(s, ToolRegistry(s), client=client), client


def test_plain_answer_single_call():
    brain, c = make_brain(msg("end_turn", text("It's sunny.")))
    assert brain.answer("hi", now=NOW) == "It's sunny."
    assert len(c.calls) == 1


def test_calendar_tool_round_trip_uses_real_fixture_data():
    brain, c = make_brain(
        msg("tool_use", text("Checking."), tool("t1", "get_calendar_events", {"start_date": "2026-12-01", "end_date": "2026-12-01"})),
        msg("end_turn", text("Dentist at 2:30, then Dana at 4.")),
    )
    assert brain.answer("what's on today?", now=NOW) == "Dentist at 2:30, then Dana at 4."
    second = c.calls[1]["messages"]
    assert second[1]["role"] == "assistant"
    result = second[2]["content"][0]
    assert result["type"] == "tool_result" and result["tool_use_id"] == "t1" and not result["is_error"]
    assert "Dentist" in result["content"] and "Call with Dana" in result["content"]
    assert "Gym" not in result["content"]  # Wednesday's event must not leak into Tuesday


def test_parallel_tool_calls_answered_in_one_message():
    brain, c = make_brain(
        msg("tool_use",
            tool("a", "get_calendar_events", {"start_date": "2026-12-01", "end_date": "2026-12-01"}),
            tool("b", "remember", {"fact": "Prefers morning workouts"})),
        msg("end_turn", text("Done.")),
    )
    brain.answer("x", now=NOW)
    results = c.calls[1]["messages"][2]["content"]
    assert [r["tool_use_id"] for r in results] == ["a", "b"]


def test_loop_is_capped():
    looping = [msg("tool_use", tool(f"t{i}", "get_calendar_events", {"start_date": "2026-12-01", "end_date": "2026-12-01"}))
               for i in range(10)]
    brain, c = make_brain(*looping)
    out = brain.answer("x", now=NOW)
    assert len(c.calls) == MAX_TOOL_ROUNDS
    assert "tangled" in out


def test_tool_error_is_reported_to_model_not_raised():
    brain, c = make_brain(
        msg("tool_use", tool("t1", "get_calendar_events", {"start_date": "not-a-date", "end_date": "x"})),
        msg("end_turn", text("I couldn't read your calendar.")),
    )
    assert brain.answer("x", now=NOW) == "I couldn't read your calendar."
    assert c.calls[1]["messages"][2]["content"][0]["is_error"] is True


def test_unknown_tool_is_error_result():
    brain, c = make_brain(msg("tool_use", tool("t1", "launch_rockets", {})), msg("end_turn", text("Can't.")))
    brain.answer("x", now=NOW)
    assert c.calls[1]["messages"][2]["content"][0]["is_error"] is True


def test_refusal_gives_spoken_fallback():
    brain, _ = make_brain(msg("refusal"))
    assert "can't help" in brain.answer("x", now=NOW)


def test_request_shape():
    brain, c = make_brain(msg("end_turn", text("ok")))
    brain.answer("x", now=NOW)
    call = c.calls[0]
    assert call["model"] == get_settings().model
    assert call["output_config"] == {"effort": get_settings().effort}
    assert {t["name"] for t in call["tools"]} == {"get_calendar_events", "remember"}
    assert "thinking" not in call  # adaptive is the default; disabling would 400 on Opus 5.5


def test_system_prompt_has_time_zone_weekday_and_memory():
    s = get_settings()
    p = build_system_prompt(s, ["Manager is Dana"], now=NOW)
    assert "2026-12-01 08:00" in p and "Tuesday" in p and "America/Los_Angeles" in p
    assert "- Manager is Dana" in p


def test_remember_tool_persists_into_next_prompt():
    brain, _ = make_brain(
        msg("tool_use", tool("t1", "remember", {"fact": "Prefers morning workouts"})),
        msg("end_turn", text("Noted.")),
        msg("end_turn", text("Morning.")),
    )
    brain.answer("remember I like morning workouts", now=NOW)
    brain.answer("when do I like to work out?", now=NOW)
    assert "Prefers morning workouts" in brain.client.calls[2]["system"]
