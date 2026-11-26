"""Claude plus the tool loop.

The loop (handoff "The tool loop"):
  1. send transcript + tool definitions
  2. if the reply has tool_use blocks, run each, send all results back in ONE message
  3. repeat until the reply is plain text — that's the answer
  4. cap at MAX_TOOL_ROUNDS so a confused model cannot spin

Why a manual loop instead of the SDK's beta tool runner: the cap, the
per-round logging, and the voice-specific fallbacks are the interesting part
of this file, and they're easier to read (and to explain in an interview) as
twenty explicit lines than as hooks on a helper.
"""
import logging
from datetime import datetime
from functools import lru_cache
from zoneinfo import ZoneInfo

import anthropic

from .config import Settings
from .tools.registry import ToolRegistry

log = logging.getLogger("jarvis.brain")

MAX_TOOL_ROUNDS = 4

SYSTEM_TEMPLATE = """You are JARVIS, a voice assistant the user wears on their wrist. \
They snap three times, speak, and hear your reply through a small speaker.

Your reply will be converted to speech, so:
- Answer in one to three short spoken sentences. Lead with the answer.
- No markdown, lists, emoji, URLs, or symbols that read badly aloud.
- Say times naturally ("two thirty in the afternoon" style is fine as "2:30 PM").
- If the question is unclear or the transcript looks garbled, say so briefly and ask them to try again.

Current local date and time: {now} ({weekday}). Timezone: {tz}.
Always resolve "today", "tomorrow", "this week", etc. against that date.
For anything about the user's schedule, call get_calendar_events rather than guessing.

What you know about the user:
{facts}"""


def build_system_prompt(settings: Settings, facts: list[str], now: datetime | None = None) -> str:
    tz = ZoneInfo(settings.timezone)
    now = (now or datetime.now(tz)).astimezone(tz)
    return SYSTEM_TEMPLATE.format(
        now=now.strftime("%Y-%m-%d %H:%M"),
        weekday=now.strftime("%A"),
        tz=settings.timezone,
        facts="\n".join(f"- {f}" for f in facts) if facts else "(nothing yet)",
    )


@lru_cache(maxsize=1)
def _default_client() -> anthropic.Anthropic:
    return anthropic.Anthropic()  # reads ANTHROPIC_API_KEY


class Brain:
    def __init__(self, settings: Settings, tools: ToolRegistry, client=None):
        self.settings = settings
        self.tools = tools
        self.client = client or _default_client()

    def _create(self, system: str, messages: list):
        return self.client.beta.messages.create(
            model=self.settings.model,
            max_tokens=2048,  # spoken answers are short; this is a ceiling, not a target
            system=system,
            tools=self.tools.schemas,
            messages=messages,
            output_config={"effort": self.settings.effort},
            # If a safety classifier declines, the API retries on a fallback model
            # server-side instead of returning nothing. Remove these two lines to opt out.
            betas=["server-side-fallback-2026-07-01"],
            fallbacks="default",
        )

    def answer(self, transcript: str, now: datetime | None = None) -> str:
        system = build_system_prompt(self.settings, self.tools.memory.facts(), now)
        messages: list = [{"role": "user", "content": transcript}]

        for round_no in range(1, MAX_TOOL_ROUNDS + 1):
            resp = self._create(system, messages)
            log.info("[BRAIN] round=%d stop=%s", round_no, resp.stop_reason)

            if resp.stop_reason == "refusal":
                return "Sorry, I can't help with that one."

            tool_uses = [b for b in resp.content if b.type == "tool_use"]
            if resp.stop_reason != "tool_use" or not tool_uses:
                text = " ".join(b.text for b in resp.content if b.type == "text").strip()
                return text or "Sorry, I don't have an answer for that."

            # Append the full assistant content (thinking blocks included, unchanged).
            messages.append({"role": "assistant", "content": resp.content})
            results = []
            for tu in tool_uses:
                out, is_err = self.tools.run(tu.name, tu.input)
                log.info("[TOOL] %s(%s) error=%s", tu.name, tu.input, is_err)
                results.append({"type": "tool_result", "tool_use_id": tu.id, "content": out, "is_error": is_err})
            messages.append({"role": "user", "content": results})  # all results in ONE message

        log.warning("[BRAIN] hit MAX_TOOL_ROUNDS=%d", MAX_TOOL_ROUNDS)
        return "Sorry, I got tangled up working that out. Try asking more simply."
