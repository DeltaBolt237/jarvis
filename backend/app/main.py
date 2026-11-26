"""FastAPI app: the ONE endpoint the wristband knows about.

    POST /v1/ask   (audio/wav in, audio/wav out — see docs/contract.md)

The path is versioned so a future /v2 (streaming) can be served alongside
/v1 until every device's firmware has caught up.
"""
import hmac
import logging
from contextlib import asynccontextmanager
from urllib.parse import quote

from fastapi import FastAPI, Request
from fastapi.concurrency import run_in_threadpool
from fastapi.responses import Response

from .audio import MAX_SECONDS, SAMPLE_RATE, SAMPLE_WIDTH
from .config import get_settings
from .pipeline import Pipeline

logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(name)s %(message)s")
log = logging.getLogger("jarvis")

# Upper bound on body size: 15 s of 16 kHz 16-bit mono + generous header room.
MAX_BODY = MAX_SECONDS * SAMPLE_RATE * SAMPLE_WIDTH + 4096


def build_default_pipeline() -> Pipeline:
    """Real engines. Imported lazily so tests never load models or SDKs."""
    from . import stt, tts
    from .brain import Brain
    from .tools.registry import ToolRegistry

    s = get_settings()
    if s.brain == "echo":
        # Pipe test only (handoff M6 step 1): proves audio in -> STT -> TTS -> audio out
        # with zero API spend. NOT the M6 gate — that needs the real brain.
        log.warning("BRAIN=echo: replies repeat the transcript; Claude is not called")
        return Pipeline(stt.transcribe, lambda t: f"You said: {t}", tts.synthesize)
    brain = Brain(s, ToolRegistry(s))
    return Pipeline(stt.transcribe, brain.answer, tts.synthesize)


def create_app(pipeline: Pipeline | None = None, warm: bool = True) -> FastAPI:
    state = {"pipeline": pipeline}

    @asynccontextmanager
    async def lifespan(app: FastAPI):
        if state["pipeline"] is None:
            state["pipeline"] = build_default_pipeline()
            if warm:
                # Load Whisper + Kokoro at startup, not on the first question:
                # a cold model load would blow the 6 s budget on request #1.
                from . import stt, tts
                log.info("warming up voice models...")
                await run_in_threadpool(stt.warm_up)
                await run_in_threadpool(tts.warm_up)
                log.info("ready")
        yield

    app = FastAPI(title="JARVIS backend", version="1", lifespan=lifespan)

    def audio_response(result) -> Response:
        headers = {}
        if result.transcript:
            headers["X-Transcript"] = quote(result.transcript)
        if result.reply:
            headers["X-Reply-Text"] = quote(result.reply)
        if result.error:
            headers["X-Error"] = result.error
        if result.timings:
            headers["Server-Timing"] = ", ".join(f"{k};dur={v*1000:.0f}" for k, v in result.timings.items())
        return Response(content=result.wav, status_code=result.status, media_type="audio/wav", headers=headers)

    @app.get("/healthz")
    def healthz():
        return {"ok": True}

    @app.post("/v1/ask")
    async def ask(request: Request):
        p: Pipeline = state["pipeline"]
        s = get_settings()

        auth = request.headers.get("authorization", "")
        token = auth.removeprefix("Bearer ").strip()
        # compare_digest: constant-time, so response timing doesn't leak the token.
        if not s.device_token or not hmac.compare_digest(token.encode(), s.device_token.encode()):
            return audio_response(await run_in_threadpool(p.speak_error, "unauthorized", 401))

        body = await request.body()
        if len(body) > MAX_BODY:
            return audio_response(await run_in_threadpool(p.speak_error, "too_long", 413))

        device = request.headers.get("x-device-id", "unknown")[:32]
        log.info("[ASK] device=%s bytes=%d", device, len(body))
        # The pipeline is blocking CPU/network work; keep it off the event loop.
        result = await run_in_threadpool(p.run, body)
        return audio_response(result)

    return app


app = create_app()
