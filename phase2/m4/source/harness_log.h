/* Shared harness log: console (bottom screen) + flush-per-line SD log,
 * the house style from the Spike A builds. The renderer's ri.Printf
 * and the GL layer's log hook both land here. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Open (truncate) the log at `path` and mark logging live. */
void HLogOpen(const char *path);
/* One formatted line: console + file, flushed immediately. */
void HLog(const char *fmt, ...);
/* The GL layer's log hook signature (const char *line). */
void HLogLayer(const char *line);

#ifdef __cplusplus
}
#endif
