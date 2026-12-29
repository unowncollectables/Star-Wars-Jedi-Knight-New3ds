/* Shared harness log: flush-per-line SD log, the house style from
 * the Spike A builds. The renderer's ri.Printf and the GL layer's
 * log hook both land here.
 *
 * M5 rung 1 — QUIET SCREENS (Nate, Dec 4, 2026): the bottom screen
 * is no longer a mirror of this log. HLog writes the SD file ONLY;
 * the full stream the crews read (LOADSTAGE, CENSUS, DEMOTECHK,
 * exit ladder, zone dumps) stays in the SD log byte-for-byte
 * (m4boot.log through M5B6; the tag-named log from M5B7 on —
 * see main.cpp's JKLogPath). The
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
/* M5B37: push everything buffered to the card now. */
void HLogFlush(void);
/* M5B49: one last line from an exit path; never blocks for long. */
void HLogLastWords(const char *line);
/* M5B61 HANGWATCH: mark what the game thread is doing; read it back;
 * write a line now from another thread (0 if a log lock stays held). */
void JK_Stage(const char *what);
const char *JK_StageGet(unsigned *seq, unsigned long long *tick);
int HLogTryWriteNow(const char *line);
unsigned HLogPendingBytes(void);
void JK_SetInLoad(int on);	/* a level load runs (1) / play resumed (0) */
int JK_InLoad(void);
int JK_PlayedOnce(void);
unsigned HLogLineCount(void);	/* M5B61 HANGWATCH */
void JK_FrameDone(void);
unsigned JK_FramesDone(void);
/* The bottom screen's ONE live status line (current stage /
 * activity, e.g. "Loading...", "Main menu", "In game"). Redraws
 * only when the text changes; never writes the SD log. M5B14: the
 * sink is the spec UI's status strip (JKBtm_SetStatus) — the
 * libctru console it used to print to is deleted, not coexisted
 * with (bottom-ui-impl-spec §2). */
void HStatus(const char *fmt, ...);

#ifdef __cplusplus
}
#endif
