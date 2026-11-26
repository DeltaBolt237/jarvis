#pragma once
// Boot banner + the PSRAM check every app runs first. Returns false if PSRAM is
// missing — the audio path must not run then (malloc fails silently without it).
bool board_boot(const char* app_name);
// Allocate from PSRAM (large buffers). Logs and returns nullptr on failure.
void* psram_alloc(size_t bytes, const char* what);
