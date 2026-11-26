"""Persistent facts about the user: a JSON list of short strings.

Rejected for now: SQLite. A personal fact list stays small; a JSON file is
human-readable, diffable, and trivially editable when Claude remembers
something wrong. Move to SQLite only if this file becomes unwieldy.
"""
import json
import threading
from pathlib import Path

_lock = threading.Lock()  # uvicorn may run requests concurrently


class MemoryStore:
    def __init__(self, path: Path):
        self.path = path

    def facts(self) -> list[str]:
        if not self.path.exists():
            return []
        try:
            data = json.loads(self.path.read_text())
        except json.JSONDecodeError:
            return []
        return [str(f) for f in data.get("facts", [])]

    def remember(self, fact: str) -> str:
        fact = fact.strip()
        if not fact:
            return "Nothing to remember."
        with _lock:
            facts = self.facts()
            if fact in facts:
                return "Already known."
            facts.append(fact)
            self.path.parent.mkdir(parents=True, exist_ok=True)
            tmp = self.path.with_suffix(".tmp")
            tmp.write_text(json.dumps({"facts": facts}, indent=2))
            tmp.replace(self.path)  # atomic: a crash never leaves half a file
        return "Remembered."


REMEMBER_TOOL = {
    "name": "remember",
    "description": (
        "Save one short, durable fact about the user for future conversations "
        "(a preference, a person in their life, a routine). Use only when the user "
        "states something worth keeping or explicitly asks you to remember it. "
        "Do not save transient details like today's plans."
    ),
    "input_schema": {
        "type": "object",
        "properties": {
            "fact": {"type": "string", "description": "The fact, phrased in third person, e.g. 'Prefers morning workouts'."}
        },
        "required": ["fact"],
        "additionalProperties": False,
    },
    "strict": True,
}
