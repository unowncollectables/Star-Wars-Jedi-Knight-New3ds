# M4-0 — The Error Bridge: `ri.Error` ↔ `Com_Error` (R1 design + host proof)

Night-shift lane M4-0, Dec 4, 2026. Scope: `night-shift-m4-scope.md` §3
(M4-0 exceptions decision) and §4 R1. Trees: OpenJK at
`~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK`
(paths relative to it, `code/` unless noted); harness at
`phase2/m2/`. Host test: `phase2/scratch/m4-errorbridge/`
(`build_and_run.sh`, captured output `results.txt`).

**Verdict up front:** do **not** wire `rit.Error = Com_Error`. Install
a bridge function in the `Error` slot that formats and *records* the
error, then `longjmp`s to a landing pad that sits **inside** the
`try` scopes of `Com_Init` / `Com_Frame`, where the pad re-dispatches
through the real `Com_Error` on a clean client stack. No C++ exception
ever crosses a renderer frame; every native `Com_Error` behaviour
(throw for DROP/DISCONNECT, shutdown+`Sys_Error` for FATAL, drop-rate
escalation, `com_errorMessage`, recursion guard) is preserved because
the real `Com_Error` still runs — just one stack-hop later, on frames
that can unwind.

---

## 1. The two error models, exactly as they are in the trees

### 1.1 Client side — `Com_Error` (`code/qcommon/common.cpp:283–335`)

Signature `void NORETURN QDECL Com_Error(int code, const char *fmt, ...)`
(common.cpp:283). Behaviour by code (`errorParm_t`, `qcommon/q_shared.h:247–251`:
`ERR_FATAL=0`, `ERR_DROP=1`, `ERR_DISCONNECT=2`):

| Code | What `Com_Error` actually does |
|---|---|
| `ERR_DROP`, `ERR_DISCONNECT` | Formats into `com_errorMessage`, sets the `com_errorMessage` cvar (except DISCONNECT), `SG_Shutdown()`, then **`throw code;` at common.cpp:326** — an `int` throw through C++ frames. |
| `ERR_FATAL` (and anything else) | Does **not** throw. `SV_Shutdown(...)`, `CL_Shutdown()`, `Com_Shutdown()`, then `Sys_Error("%s", com_errorMessage)` (common.cpp:327–334) — noreturn by process exit, not by unwinding. |
| any, re-entered | `com_errorEntered` already set → `Sys_Error("recursive error after: %s", ...)` (common.cpp:290). |
| `ERR_DROP` storm | >3 errors within 100 ms of the last one are **escalated to `ERR_FATAL`** (common.cpp:~300–312); `com_buildScript` also forces FATAL. |

Two consequences the scope's R1 summary compresses, both load-bearing
for the bridge design:

1. **The throw only exists for DROP/DISCONNECT.** A renderer FATAL
   wired straight to `Com_Error` would not throw — but it would run
   the full client shutdown sequence and `Sys_Error` *from inside a
   live renderer call stack* (mid-`R_Init`, mid-`RenderScene`,
   mid-Ghoul2), i.e. re-entrant shutdown of subsystems the renderer
   frame above it still believes it owns, followed by process exit
   from a depth the platform `Sys_Error` was never designed for.
   The bridge must intercept FATAL too — not because it throws, but
   because where it executes matters.
2. **All semantics live inside `Com_Error`.** Escalation, the
   recursion guard, the cvar, `SG_Shutdown` — a bridge that "handles
   drops itself" (logs and disconnects locally, say) silently forks
   the error policy. The bridge therefore does no policy at all: it
   transports `(code, message)` to a client frame and lets the real
   `Com_Error` do everything, exactly once.

### 1.2 The catch sites — the complete list on the M4-1 boot path

There are exactly **two** `catch (int)` sites in the whole SP tree
(verified by grep over `code/` + `shared/`):

| Site | Encloses (boot-path relevance) | On catch |
|---|---|---|
| `Com_Init`, common.cpp:1212–1216 (`try` opens ~1086) | Everything in boot: `FS_InitFilesystem`, `SE_Init`, `Sys_Init`, `SV_Init`, **`CL_Init` (cl_main.cpp:1216, which has no try of its own)** → `CL_InitRef` (cl_main.cpp:1084; `GetRefAPI` at :1192) → `CL_StartHunkUsers` (cl_main.cpp:953) → `CL_InitRenderer` → `re.BeginRegistration`, `S_Init`, `CL_InitUI` | `Com_CatchError(code)` (common.cpp:1054ff.: DROP/DISCONNECT cleanup — `SV_Shutdown`, `CL_Disconnect`, `CL_FlushMemory`, clears `com_errorEntered`), then unconditionally `Sys_Error("Error during initialization %s", Com_ErrorString(code))` (common.cpp:1215). **A drop during init is process-fatal.** |
| `Com_Frame`, common.cpp:1572–1577 (`try` opens ~1389) | Every frame: `Com_EventLoop`, `Cbuf_Execute`, `SV_Frame`, `CL_Frame` (cl_main.cpp:764) → `SCR_UpdateScreen` → `_UI_Refresh` / `re.RenderScene` / `re.DrawStretchPic`; also command-driven renderer restarts (`vid_restart` via `Cbuf_Execute`) | `Com_CatchError(code)`, `Com_Printf("%s\n", Com_ErrorString(code))`, **`return`** — the frame ends, the main loop calls `Com_Frame` again. A drop in-frame is recoverable: disconnect-to-menu semantics. |

`CL_Init` itself contributes no catch — it is protected only by
being called inside `Com_Init`'s try (common.cpp:1191). Any bridge
pad must therefore be armed *at or above* `Com_Init`/`Com_Frame`
level; a pad inside `CL_Init` alone would miss the frame loop, and a
pad in the worker wrapper alone (§3.4) would lose the
recoverable-drop semantics of the `Com_Frame` catch.

`Com_ErrorString` (common.cpp:1032) maps only DISCONNECT/DROP to
names; everything else prints `UNKNOWN` — upstream behaviour, not
ours to fix in M4-0.

### 1.3 Renderer side — every `ri.Error` call class in rd-vanilla

The renderer's `Error` slot is declared
`void (QDECL *Error)(int errorLevel, const char *fmt, ...) NORETURN_PTR`
(`rd-common/tr_public.h:37`) — **noreturn by contract**: no caller
anywhere expects `ri.Error` to return, and the bridge must not break
that (see §3.5).

Almost no renderer code calls `ri.Error` directly. The funnel is
`rd-vanilla/tr_subs.cpp:42–52`: rd-vanilla's own private
`Com_Error(int level, const char *error, ...)` formats into
`char text[1024]` and calls `ri.Error(level, "%s", text)`. Every
renderer `Com_Error(...)` call site — in rd-vanilla **and** in
rd-common (which links into the same renderer module) — goes through
that one function. Census (grep over both trees, definitions and
commented-out code excluded):

| Class | Direct `ri.Error` sites | Via tr_subs funnel (`Com_Error` in renderer code) | Total |
|---|---|---|---|
| `ERR_FATAL` | 2 — `tr_cmds.cpp:148` (`R_GetCommandBuffer: bad size`), `tr_shader.cpp:3774` (no shader files found) | 10 — `G2_API.cpp:607`; `tr_cmds.cpp:447,466,470`; `tr_image.cpp:1003`; `tr_init.cpp:512,781,1864,1876`; `rd-common/tr_image_jpg.cpp:437` | **12** |
| `ERR_DROP` | 2 — `tr_bsp.cpp:756` (`R_LoadSubmodels: R_AllocModel() failed`), `tr_shader.cpp:3792` (couldn't load shader file) | 65 — heaviest: `tr_bsp.cpp` (22: lump-size/version/not-found class in `RE_LoadWorldMap` and the lump loaders), `G2_API.cpp` (6), `tr_ghoul2.cpp` (4), `tr_backend.cpp` (4), `G2_misc.cpp` (2), `tr_WorldEffects.cpp` (2), `tr_image.cpp:989`, `tr_main.cpp` (3), `tr_model.cpp` (3), `tr_scene.cpp` (2), `tr_shade.cpp` (3), `tr_shade_calc.cpp` (3), `tr_shader.cpp` (2: :505, :3054), `tr_sky.cpp` (2), `tr_surface.cpp` (2), `tr_draw.cpp:62`, `tr_world.cpp:648`, `rd-common/tr_font.cpp:1234`, `rd-common/tr_image_tga.cpp:382` | **67** |
| `ERR_DISCONNECT` | 0 | 0 | **0** — never raised by the renderer today; the bridge must still carry it (the slot's contract allows it, and rd-common's `tr_font` site passes a *variable* reason string as the message with a literal `ERR_DROP` code — codes are data, not compile-time guarantees). |
| Variable level | 1 — `tr_subs.cpp:51` itself, `ri.Error(level, "%s", text)` where `level` is whatever the renderer-internal caller passed | — (this *is* the funnel) | **1** |

Total: **80 live call sites, exactly 2 chokepoints** — the
tr_subs funnel (75 sites) and 4 direct `ri.Error` sites — and **one
slot** they all terminate in. That is what makes the bridge cheap:
no renderer source changes at all; the seam is the single function
pointer `CL_InitRef` fills (`rit.Error = Com_Error`,
cl_main.cpp:1172, via the explicit assignment after the `RIT(...)`
block at :1116ff.).

Boot-path exposure (M4-1): FATALs are reachable during
`CL_InitRef`/`BeginRegistration` (`tr_init.cpp:512` bad
getprocaddress, :781 `GL_CheckErrors`, `tr_image.cpp:1003` non-Po2
image, `tr_shader.cpp:3774` no shader files — the last is a realistic
first-boot FS failure); DROPs dominate during `LoadWorld`
(`tr_bsp.cpp` cluster, under `Com_Frame`→…→`LoadWorld` at M4-3, and
under the harness-proven registration sequence at M4-1 only via media
registration). The menu path itself (`RenderScene`, `DrawStretchPic`)
carries the `tr_scene`/`tr_backend`/`tr_shade*` DROP class.

### 1.4 The harness's existing pattern (what we generalise)

`m2/source/ri.cpp:56–71`: `RiError` formats, `HLog`s, and `RiDie`
`longjmp(g_riJump, 1)` if armed, else logs and `abort()`s.
`m2/source/main.cpp:641–648`: the worker thread's `WorkerMain` arms
`setjmp(g_riJump)` around the whole run; renderer TUs are built
`-fno-exceptions -fno-rtti` (`m2/Makefile:29`). The harness never
faced R1 because it owned both sides and *wanted* run-abort
semantics. M4 keeps the mechanism (record + longjmp, same thread,
armed by the worker) and replaces the destination: instead of "end
the run", the landing pad re-enters the client's own error semantics.

---

## 2. Why the naive wiring fails (mechanism)

`rit.Error = Com_Error` (the stock cl_main.cpp:1172 line) makes a
renderer `ERR_DROP` do this: renderer frame (compiled
`-fno-exceptions`) → tr_subs `Com_Error` (renderer TU, also
`-fno-exceptions`) → qcommon `Com_Error` (exceptions TU) → `throw 1`
→ unwind. Unwinding must pass *back through the tr_subs and renderer
frames*. Those frames were compiled without exceptions; whether the
unwinder can cross a frame depends on that frame carrying unwind
description the runtime understands. Where it does not — the target
condition R1 is about — the unwinder gives up:
`std::terminate()` → `abort()`, **no log line, no `com_errorMessage`,
no catch, no disconnect** — the error and its message are simply
lost, and on target this presents as a silent death indistinguishable
from a crash in an unrelated subsystem. (The host test, §5, shows
both halves of this: the same naive binary *survives* when the
renderer object happens to carry `.eh_frame` — host g++ emits it
even under `-fno-exceptions` — and *terminates* when it does not.
That is precisely why this hazard survives casual host testing and
bites on target.)

`longjmp`, by contrast, needs no unwind tables, runs no destructors,
and is already the harness's proven mechanism on this exact stack
(Builds 4–15). Its constraints become bridge rules (§3.5).

---

## 3. The bridge specification

### 3.1 Components and ownership

New directory `phase2/m4/platform3ds/`, two files, split by the same
flag boundary as the hazard itself:

| File | Flags | Contents |
|---|---|---|
| `platform3ds/error_bridge.cpp` (+ `error_bridge.h`) | **`-fno-exceptions -fno-rtti`** (renderer-side flags; it must be linkable and callable from the renderer's world and must never itself throw) | `EB_RendererError` (the slot function), the `EBRecord`, the `jmp_buf`, the armed/seq state. No C++ objects with destructors, no allocation, no locking. |
| `platform3ds/error_bridge_dispatch.cpp` | **exceptions enabled** (client-side flags) | `EB_DispatchPending()` — calls the real `Com_Error(g_ebRecord.code, "%s", g_ebRecord.msg)`. Lives beside qcommon so the call is an ordinary client-stack call. |
| `code/qcommon/common.cpp` (upstream file, minimal M4 patch) | exceptions (stock) | The landing pads: two small hunks, one in `Com_Init`'s try, one in `Com_Frame`'s try (§3.3). Plus `#include "error_bridge.h"`. This is the only upstream-file change the bridge requires. |
| `code/client/cl_main.cpp` (upstream file, M4 static-dispatch variant) | exceptions (stock) | One line changes in `CL_InitRef`: `rit.Error = EB_RendererError;` instead of `rit.Error = Com_Error;` (cl_main.cpp:1172). In the 3DS variant of `CL_InitRef` only — the desktop DLL path is untouched. |

### 3.2 The record

```c
enum EBOrigin { EB_ORIGIN_NONE = 0, EB_ORIGIN_RENDERER_REFIMPORT = 1 };
struct EBRecord {
    int      code;     /* ERR_FATAL / ERR_DROP / ERR_DISCONNECT, verbatim */
    char     msg[1024];/* formatted message; 1024 = tr_subs' own buffer size */
    int      origin;   /* EB_ORIGIN_RENDERER_REFIMPORT for every ri.Error call —
                          the slot IS the origin; the signature carries no
                          per-site tag, and none is invented */
    unsigned seq;      /* ++ per error; lets the log distinguish a fresh
                          error from a stale record after a recovered drop */
};
extern EBRecord  g_ebRecord;   /* worker-thread only, see §3.4 */
extern jmp_buf   g_ebJump;
extern bool      g_ebArmed;
extern bool      g_ebDispatching;
```

`EB_RendererError(int errorLevel, const char *fmt, ...)` — must match
the slot type (`tr_public.h:37`, including `QDECL` and the printf
format attribute) and is `NORETURN`:

1. `va_start`/`Q_vsnprintf` the message into `g_ebRecord.msg`
   (renderer-originated text is *data*: it is stored, never re-used
   as a format string anywhere downstream).
2. `g_ebRecord.code = errorLevel; g_ebRecord.origin =
   EB_ORIGIN_RENDERER_REFIMPORT; g_ebRecord.seq = ++g_ebSeq;`
3. Log first, jump second: `HLog("EB-ERROR seq=%u code=%d: %s", …)`
   (SD log, flush-per-line, S9) — the message survives even if
   everything after this line dies.
4. If `g_ebDispatching` is set (an error arrived *while the pad was
   re-dispatching one* — the mirror of `com_errorEntered`,
   common.cpp:290): log `EB recursive error` and call `Sys_Error`
   directly. Never longjmp into a pad that is already consuming a
   record; never overwrite the record being dispatched.
5. Else if `g_ebArmed`: `longjmp(g_ebJump, 1)`.
6. Else (no pad armed — renderer error during shutdown or other
   un-padded client code, §3.6): log `EB-ERROR (no pad armed)` and
   call `Sys_Error("%s", g_ebRecord.msg)`. This is the harness
   `RiDie` fallback (ri.cpp:56–60) with `Sys_Error` in place of
   `abort()`; it preserves the one invariant that matters — **the
   slot never returns**.

### 3.3 The landing pads — setjmp placement

The pad must satisfy three placement constraints simultaneously:

- **Inside the `try`**, so the re-dispatched `throw` is caught by
  the *same* `catch (int)` that handles native errors — identical
  `Com_CatchError` cleanup, identical init-vs-frame difference
  (fatal-at-init vs recover-at-frame) for free.
- **In a frame that outlives every renderer call it covers** —
  `Com_Init` and `Com_Frame` are exactly those frames on the boot
  path (§1.2).
- **Re-armed per entry** — `Com_Frame` returns after a caught drop,
  so its pad is armed fresh on every call; a stale `jmp_buf` from a
  returned frame is never jumped to because `g_ebArmed` is cleared
  before the function returns (and the only longjmp sources check
  it).

`setjmp` is a macro and must textually live in the surviving frame,
so `error_bridge.h` provides it as a macro used by common.cpp:

```c
/* error_bridge.h — included by common.cpp (exceptions TU) */
#define EB_PAD_TRY()                                                \
    if (setjmp(g_ebJump) != 0) {                                    \
        g_ebArmed = false;                                          \
        EB_DispatchPending(); /* noreturn: throws int for DROP/     \
                                 DISCONNECT, shutdown+Sys_Error     \
                                 for FATAL — still inside the try */\
    }                                                               \
    g_ebArmed = true
```

Patch hunks (the whole common.cpp delta):

- `Com_Init`: first statement inside the `try` (common.cpp:~1087,
  before `Com_InitZoneMemory()`): `EB_PAD_TRY();` — and
  `g_ebArmed = false;` as the last statement inside the try, before
  the catch. (If init succeeds, renderer calls during later shutdown
  take the §3.6 fallback, not a jump into a dead frame.)
- `Com_Frame`: first statement inside the `try` (common.cpp:~1390):
  `EB_PAD_TRY();`; `g_ebArmed = false;` immediately before the
  try's closing brace / in the catch (the catch path needs no
  clearing for correctness of the *next* call — the next `Com_Frame`
  re-arms — but clear it in both exits so no armed window spans the
  return to `main`'s loop).

`EB_DispatchPending()` (dispatch TU):

```cpp
void EB_DispatchPending(void) {
    g_ebDispatching = true;
    Com_Error(g_ebRecord.code, "%s", g_ebRecord.msg); // noreturn, all paths
    // unreachable; Com_Error either throws (DROP/DISCONNECT) or
    // exits via Sys_Error (FATAL). g_ebDispatching is therefore
    // only ever cleared by process exit or by the throw unwinding
    // past us — reset it in the pad macro's catch-adjacent path is
    // unnecessary: after a caught drop, com_errorEntered has been
    // cleared by Com_CatchError and the next Com_Frame re-arms;
    // g_ebDispatching must be cleared there — see rule R6 below.
}
```

Correction to the sketch above, stated as a rule rather than hidden
in code: after a caught DROP, execution resumes in `Com_Frame`'s
catch with `g_ebDispatching` still true. The common.cpp patch
therefore also clears `g_ebDispatching = false;` in both
`catch (int)` bodies (two one-line hunks, next to the existing
`Com_CatchError(code)` calls). With that, the state machine is:
*armed* during try bodies, *dispatching* only between pad landing
and the catch, both false everywhere else.

### 3.4 Threading and stack rules

- The client runs entirely on the harness worker thread (1 MiB
  stack, scope §1.4h; `m2/source/main.cpp:618ff., 669`). `Com_Init`,
  `Com_Frame`, the renderer, the bridge and the pads are **all on
  that one thread**. `setjmp`/`longjmp` are same-thread,
  same-stack only — satisfied by construction.
- The main thread (apt pump, `g_exitRequested`) never touches
  `g_ebJump`, `g_ebRecord` or the armed flags. No cross-thread
  signalling goes through the bridge; HOME/START quit stays the
  scope's per-`Com_Frame` poll (R4).
- `Sys_Sleep` on the worker thread stays a plain `svcSleepThread`
  (scope §1.4h) — it is never a longjmp source or target.
- Stack discipline: the longjmp discards renderer + tr_subs frames
  *without running destructors*. rd-vanilla's frames on error paths
  are C-style (raw buffers, hunk/zone memory owned by the allocator,
  not by stack objects) — the same property the harness's RiDie
  longjmp has relied on since Build 4. Rule for new code: **no
  object with a non-trivial destructor may be live across a `re.*`
  call in client code on the pad path** (there is none in
  `Com_Init`/`Com_Frame` today; the pad macro itself introduces
  none).

### 3.5 Invariants (the bridge's contract)

- **R1-slot:** `rit.Error` is `EB_RendererError` in the 3DS
  `CL_InitRef` variant; `Com_Error` is never stored in the slot.
- **R2-noreturn:** `EB_RendererError` never returns, on any path
  (longjmp, or `Sys_Error` fallback). The `NORETURN_PTR` contract
  at tr_public.h:37 holds.
- **R3-no-policy:** the bridge never interprets `code` — no local
  disconnect, no local shutdown, no filtering of "unimportant"
  drops. All policy is `Com_Error`'s, executed once, on the pad.
  ("Non-fatal drops pass through" means exactly this: DROP and
  DISCONNECT are transported to `Com_Error` and acquire its native
  throw/catch semantics; they do **not** pass back into the
  renderer — returning is forbidden by R2.)
- **R4-verbatim:** code and message cross the bridge byte-for-byte;
  the message is re-dispatched as `Com_Error(code, "%s", msg)`,
  never as a format string. Truncation is bounded by the existing
  1024-byte tr_subs formatting plus the record's 1024 bytes — no
  new loss class (a message already truncated by tr_subs stays
  truncated; the record adds no second truncation for anything
  tr_subs produced, since it formats from the same `va_list`
  arguments the funnel passed — for direct `ri.Error` sites the
  bridge's own `vsnprintf` is the first and only formatting).
- **R5-log-first:** the record is written to the SD log before any
  jump, so a failure *in* dispatch still leaves the original
  renderer error in the log — strictly better than the naive wiring,
  whose failure mode leaves nothing.
- **R6-state:** `g_ebArmed` is true only inside the two try bodies;
  `g_ebDispatching` is true only between pad landing and the
  enclosing catch; both are cleared on every exit path of
  `Com_Init`/`Com_Frame` (normal, caught, and pad).
- **R7-one-slot:** the bridge covers the renderer's `Error` slot
  only. Engine-internal `Com_Error` calls (client/qcommon/server
  code, exceptions TUs) are untouched and keep native throws — they
  never cross a renderer frame on their way *up* unless a renderer
  callback is interposed, which on the M4-1 path happens only via
  this slot. (Ghoul2/game-side funnels are M4-3 scope, same pattern,
  separate slot audit.)

### 3.6 Un-padded paths (named, with fallbacks)

| Path | Why no pad | Behaviour on renderer error |
|---|---|---|
| `CL_Shutdown` / `re.Shutdown` during `Com_Quit_f` or the FATAL shutdown sequence itself | Called from inside `Com_Error`/quit handling, outside both tries | §3.2 step 6: log + `Sys_Error`. Matches upstream intent (an error during shutdown *is* terminal; upstream would hit the `com_errorEntered` recursive-error `Sys_Error` at common.cpp:290). |
| Renderer calls from `Sys_Error` / crash handling | Process is already exiting | Same fallback. |
| Any future direct `GetRefAPI` use outside `Com_Init` (e.g. a debug harness build) | No client frame exists | Same fallback — which degrades the bridge to exactly the M2 harness behaviour (log + clean abort). Acceptable for a harness; never the shipping path. |

---

## 4. Integration checklist for M4-0/M4-1 (in order)

1. Add `platform3ds/error_bridge.{h,cpp}` and
   `error_bridge_dispatch.cpp` per §3.1–3.2; renderer-side flags on
   the first, client flags on the second (Makefile per-TU rules,
   modelled on m2 `Makefile:29` split).
2. common.cpp: include + two `EB_PAD_TRY()` hunks + armed/
   dispatching clears in both tries/catches (§3.3). Verify with a
   grep that these are the only common.cpp changes.
3. cl_main.cpp 3DS `CL_InitRef` variant: `rit.Error =
   EB_RendererError;` (§3.1). Desktop path unchanged.
4. Host test (§5) green in CI-equivalent local run before the first
   ARM build that links the real client — it is the M4-0 exit
   evidence for this joint.
5. M4-1 log expectations: a forced renderer error on hardware
   (developer `error` command is client-side; for the renderer path
   use e.g. a missing-shader drop or the `R_GetCommandBuffer` fatal
   class if reachable) must show, in order: `EB-ERROR seq=…` line,
   then the client's own `ERROR: …` / `DROPPED` output from
   `Com_CatchError` — never a bare silent exit.

---

## 5. Host test — construction and verdict

Location: `phase2/scratch/m4-errorbridge/` (`sim.h`, `thrower.cpp`,
`renderer_noexc.cpp`, `bridge_noexc.{h,cpp}`, `naive_main.cpp`,
`bridge_main.cpp`, `build_and_run.sh`, `README.md`, `results.txt`).

Construction, mirroring the real split:

- `thrower.cpp` — exceptions TU; `ComErrorSim` reproduces
  common.cpp:326/327–334 faithfully (DROP/DISCONNECT `throw code`;
  FATAL prints its shutdown/`Sys_Error` line and exits via a
  distinct `FatalExitSim` type so the test process can observe it).
- `renderer_noexc.cpp` — `-fno-exceptions -fno-rtti` TU; one frame
  invoking the slot callback, with a post-call volatile write +
  `-fno-optimize-sibling-calls` so the frame is genuinely on the
  stack (without this the host compiler tail-calls and there is no
  frame to cross — itself an instructive near-miss).
- The renderer object has `.eh_frame` stripped (`objcopy`) for both
  test binaries: a frame with no unwind description is the hazard
  condition. **The same stripped object** is linked into the naive
  and bridge binaries — the wiring is the only variable.
- `naive_main.cpp` — `ri.Error = ComErrorSim` directly.
- `bridge_main.cpp` — `ri.Error = EB_RendererError`; pad = `setjmp`
  inside the `try`, re-dispatch on landing; scenarios ERR_DROP,
  ERR_DISCONNECT, ERR_FATAL, each asserting code + message arrive
  byte-identical.

Results (host, g++ 13.3, full capture in `results.txt`):

| Run | Wiring | Outcome |
|---|---|---|
| 1 | naive, renderer frame without unwind info | **`terminate called after throwing an instance of 'int'`, abort, exit 134.** The catch is never reached; code and message are lost. The R1 failure, reproduced. |
| 2 | naive, control (same object, `.eh_frame` present) | catch reached, exit 0. Proves the hazard is *frame unwind description*, not the throw itself — and why host builds hide it. |
| 3 | bridge, same stripped object as Run 1 | **All three scenarios pass, exit 0:** pad lands with `(code, msg, origin=renderer-refimport, seq)` intact; DROP→`catch(int 1)`, DISCONNECT→`catch(int 2)`, FATAL→shutdown/`Sys_Error` path reached with message intact. |

**Verdict: PASS.** The bridge pattern preserves the error — code,
message, and per-code semantics — under exactly the frame condition
where the naive wiring loses all three. Limits, stated plainly:
this is a host model of the unwinding hazard (x86-64 g++/libgcc),
not an ARM11/devkitARM run; it proves the *pattern* and the
record/pad/dispatch design, and M4-1 step 5 (§4) is the on-hardware
confirmation. It does not prove anything about stack depth (R6) or
about renderer frames carrying live C++ objects (there are none on
the error paths audited in §1.3; rule in §3.4 stands guard).

---

## 6. What this does not do

- No renderer source is modified; tr_subs and all 80 call sites are
  untouched. If a future renderer patch adds a *returning* error
  channel, that is a new seam, not this bridge.
- `Sys_Error` itself (platform file, M1 seam) is assumed noreturn,
  as upstream. If the 3DS `Sys_Error` ever needs to *return* to a
  crash screen, that decision lives in the M1 lane and the bridge's
  fallback (§3.2 step 6) inherits it automatically.
- Game/cgame error funnels (`ge.Error`/`cge.Error`-class slots) are
  the same shape of problem at M4-3; this design's record/pad
  pattern generalises, but their catch sites were not audited here
  and must not be assumed identical.
