#!/usr/bin/env bash
# Download the free local voice models (~420 MB) into backend/models/.
# Whisper is fetched automatically by faster-whisper on first run (~480 MB for small.en).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p models
get() { [ -s "models/$1" ] || curl -fL --retry 3 -o "models/$1" "$2"; }
KOKORO=https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0
get kokoro-v1.0.onnx  "$KOKORO/kokoro-v1.0.onnx"
get voices-v1.0.bin   "$KOKORO/voices-v1.0.bin"
PIPER=https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium
get en_US-lessac-medium.onnx       "$PIPER/en_US-lessac-medium.onnx"
get en_US-lessac-medium.onnx.json  "$PIPER/en_US-lessac-medium.onnx.json"
ls -lh models
