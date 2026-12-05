/* Shared harness log: flush-per-line SD log, the house style from
 * the Spike A builds. The renderer's ri.Printf and the GL layer's
 * log hook both land here.
 *
 * M5 rung 1 — QUIET SCREENS (Nate, Dec 4, 2026): the bottom screen
 * is no longer a mirror of this log. HLog writes the SD file ONLY;
 * the full stream the crews read (LOADSTAGE, CENSUS, DEMOTECHK,
 * exit ladder, zone dumps) stays in m4boot.log byte-for-byte. The
 * bottom screen carries at most ONE live status line via HStatus
 * below, plus the loadscreen's positioned LOAD line during loads.
 * The scrolling console cost a full-screen scroll blit per line
 * once full, and obscured the picture Nate judges. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Open (truncate) the log at `path` and mark logging live. */
void HLogOpen(const char *path);
/* One formatted line: SD file only, flushed immediately. */
void HLog(const char *fmt, ...);
/* The GL layer's log hook signature (const char *line). */
void HLogLayer(const char *line);
/* The bottom screen's ONE live status line (current stage /
 * activity, e.g. "Loading academy5...", "Menu", "In game").
 * Redraws only when the text changes; never writes the SD log. */
void HStatus(const char *fmt, ...);

#ifdef __cplusplus
}
#endif
