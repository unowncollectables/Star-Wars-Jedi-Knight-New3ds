# JK M5B8 — implementation notes

M5B8 = M5B7 whole (its memory layout is hardware-PROVEN — the
first M5 run since M5B3 with zero allocator deaths; the hunk
region served the exact 1,142,214 B request that killed M5B6;
the layout is not disturbed: BSP slot 18 MiB claimed by CM
first, hunk region 13 MiB, big-file slot 12 MiB, filesystem
arena backing 0 with accounting retained, workspace/PNG arenas
5 MiB each) plus two scoped items from
`hardware-verdict-m5-7.md`:

1. **The printf crash** (dump 38) — hunted from source; outcome
   below. **Both fix shapes shipped**: the surfaced same-class
   sites fixed, AND the funnel hardened.
2. **Worker core order** — core 2 first, then core 1.

Stamp: CIA version **13.0.0** (MAJOR field, VER=13312), TMD
parsed back from the shipped CIA before delivery (title
0x0004000004A4C200, version_raw=13312; parser calibrated against
M5B7's CIA, which reads back 12288 = 12.0.0). Log is
`sdmc:/jka/m5b8.log`; bottom screen shows the tag; TAG/VER live
once in `build-m5-8.sh`.

## Item 1 — the printf crash: hunt outcome

**The specific call site does NOT convict from source alone.
Both shapes shipped** (the brief's fallback branch, taken with
the audit's evidence):

### What dump 38 actually proves

The chain is `CL_RefPrintf` → `Q_vsnprintf` → `_svfprintf_r` →
`__utf8_mbtowc`, data abort at FAR=0x2. The crash LR resolves
(addr2line, M5B7 ELF) to the `Q_vsnprintf` call inside
`CL_RefPrintf` (cl_main.cpp). Two register facts shape
everything: **r2=2 is the `%s` argument** (mbtowc's `n=6` is
just MB_CUR_MAX, not evidence), and the format string was
**valid and mid-parse** — `_svfprintf_r` had already scanned
into a `%s` conversion when it consumed the integer 2 as a
string pointer. So the defect is a bad `%s` *argument* at some
`ri.Printf` call site reachable during creation precache — not
a bad format string, and not the funnel itself
(`CL_RefPrintf`'s own body is type-safe: it formats into
`msg[MAXPRINTMSG]`, then re-prints via `Com_Printf("%s", msg)`).

### The audit

- Funnel: `CL_RefPrintf`, `R_Com_Printf` (the renderer's local
  print funnel in tr_subs.cpp — ends in
  `ri.Printf(PRINT_ALL, "%s", text)`, safe), and the `ri.Printf`
  signature itself (`(int printLevel, const char *fmt, ...)`
  with a `format(printf,2,3)` attribute, OpenJK tr_public.h).
- Every `ri.Printf` call site reachable during creation
  precache: tr_model.cpp / R_LoadMDXM prints, tr_ghoul2.cpp
  load-path prints, tr_image.cpp, tr_shader.cpp warnings,
  tr_skin.cpp, rd-common (tr_font, tr_image_jpg/png/tga). All
  type-correct on their face — every `%s` is fed a string, every
  count matches. No precision-`%s` formats anywhere in renderer
  prints. The only double-format hazards in the tree
  (`Com_Printf(va(...))` in cl_mp3.cpp) feed the *engine*
  `Com_Printf` funnel on the MP3 path — a different funnel,
  not this crash.
- **One defect cluster of the exact class convicted**: M5B7's
  own seven skinning prints in `tr_ghoul2.cpp` (SKINSPLIT ×3,
  SKINVERIFY ×2, SKINFRAME, SKINCHK) called `ri.Printf`
  **without the print_level argument** — the format string
  landed in the level slot and the first integer argument in
  the format slot. An integer consumed where a pointer
  belongs: dump 38's class, introduced by the build dump 38
  was running.

### Why those seven are NOT dump 38's site (stated plainly)

1. They never executed in the crash run: `m5b7.log` contains
   **zero** SKIN lines, the boot and menu censuses both report
   the worker `state=not-created`, and the run's 4,037 frames
   contain zero Ghoul2 submits. The creation preview takes the
   baked-pose `alternateTex` early return in RB_SurfaceGhoul
   (tr_ghoul2.cpp) *before* the skinning block — on the
   creation-only path these prints are unreachable.
2. The fault shape differs: their corruption puts an integer
   in the **format** slot, which faults while `_vfprintf_r`
   scans the "format" (FAR = that integer, e.g. a vert count).
   Dump 38 shows a valid format mid-parse faulting on a `%s`
   **argument** inside `__utf8_mbtowc`. Different PC, different
   fault.

They were nonetheless live landmines: the first in-game
skinned frame on M5B7 would have run them, and SKINFRAME fires
per census window. Fixed as surfaced suspicious sites of the
convicted class — all seven now pass `PRINT_ALL` (argument
types re-verified per site: the `%lld` is a `long long`, the
`%08x` pair are `unsigned int`, SKINCHK's trailing `%s` is a
`"MATCH"/"DIFF"` literal ternary).

### The funnel hardening (the other shape)

`CL_RefPrintf` (m4/code/client/cl_main.cpp) now logs, **before
formatting**:

```
M5B8 FUNNEL level=%d fmt=%p w0=%08x w1=%08x
```

via `HLog` (the harness SD log — writes the file directly,
never re-enters the funnel, so the witness cannot recurse).
The two vararg words are peeked through a `va_copy`, so the
real formatting uses the untouched `va_list`; the words are
only ever printed as integers, never dereferenced, so the
witness cannot itself fault on the bad argument it exists to
catch. A recurrence's last FUNNEL line names the format
string: the pointer resolves directly against
`dist/M5B8.elf`'s `.rodata` (the ELF is linked at the 3DS load
address — gate-verified below). This is verdict §9.1's ask,
implemented as specified.

### Gate proof the witness works

From the gate session's log (Azahar, ship binary):

- 116 FUNNEL lines across boot → menu → creation → clean
  exit, each immediately preceding the message it witnessed,
  formatting undisturbed (e.g. the GL_VENDOR / GL_RENDERER /
  GL_VERSION sequence, each with its own fmt pointer).
- Offline resolution verified: `fmt=0x4af560` →
  `"\nGL_VENDOR: %s\n"`, `fmt=0x4ade08` → the SKINSPLIT
  worker-up format, `fmt=0x4ae9c0` → the SKINCHK format.
- In the crash's own neighbourhood: texture 2156's chain
  uploads (the last lines of `m5b7.log` before the hardware
  death) complete, and the next print is witnessed as
  `FUNNEL level=0 fmt=0x4ade08 w0=00000002 w1=00000030` —
  the worker-up print, whose first vararg word **is 2**
  (core=2; w1=0x30 is the priority). The witness captures
  exactly the argument shape that killed M5B7 — benign here
  because the call site is fixed, and named either way.

## Item 2 — worker core order

`JKA_SkinEnsureWorker` (tr_ghoul2.cpp) now prefers **core 2,
then core 1** (was 1, then 2). M5B7's hardware run proved this
console refuses core 1 for a raw threadCreate
(rc=0xe0a01839 — the same refusal Jak's loader and Sam's port
met) and grants core 2; Azahar grants both, which masked the
order in every gate. The probe grants still gate the choice —
only the preference flipped; the COREPROBE and CENSUS lines
are unchanged in shape. Gate proof: with both cores granted,
the worker now reports `M5B8 SKINSPLIT worker up core=2`
(M5B7's gate equivalent read core=1).

## Item 3 — carried whole, relabelled

Everything else is M5B7 verbatim: the skinning split,
SKINCHK/SKINFRAME instrumentation, the slot/region layout,
the parachute, LOAD STARTED, TEXSUBCHK, PREVIEWDRAW, the
clamp build. Instrument strings relabelled to M5B8: the seven
skin prints, HUNKCENSUS/HUNKREGION/BIGSLOT/BSPSLOT
(z_memman_pc.cpp — including the BSPSLOT lines still carrying
their stale M5B6 tag), TEXSUBCHK/PREVIEWDRAW (gl-layer).
COREPROBE/CENSUS lines in main.cpp now derive their prefix
from `BUILD_TAG` by literal concatenation instead of a
hardcoded build name, so the next rung cannot inherit a stale
one. Historical witness strings from earlier rungs (M5B4
PARACHUTE, M5 LOAD STARTED) are untouched — they name the
build that introduced the instrument, as before.

## Gate outcome (Azahar, ship binary, Dec 6 2026)

- CIA installed into the gate NAND (`Installed CIA
  successfully`), booted from the installed title. Tag line
  `JKA3DS tag=M5B8`; COREPROBE grants both cores (the
  documented Azahar/hardware divergence); CENSUS at boot and
  at menu; bottom screen reads `Jedi Knight M5B8 - Menu`.
- Real menu path driven end-to-end: NEW → difficulty (focus
  walked with the Y-button Tab action — the harness maps 3DS
  Y to the engine's Tab; focus order is file order) → NEXT →
  **character creation reached** (SPECIES Twi'lek Female,
  COLOR, APPEARANCE thumbnails rendering; preview pane still
  empty — the pre-existing M5B5 §7b sub-rect gap, out of
  scope, unchanged).
- **Creation precache ran past the hardware crash point**:
  texture 2156's chain completed and precache continued;
  TEXSUBCHK MATCH; PREVIEWDRAW flowing past #15000.
- **The split engaged in the gate** (Azahar's creation path
  reaches the skinning block, unlike hardware's baked-pose
  preview): `SKINSPLIT worker up core=2`, **SKINCHK ×4, all
  MATCH**, SKINFRAME running `mode=split` (24,600+ surfaces
  by exit, verifydiffs=0, zero SKINVERIFY DIFF lines) — all
  printed through the fixed printf sites.
- Voluntary clean exit from creation (START):
  `JKA3DS tag=M5B8 EXIT clean`, 13,640 frames.
- Hardware-first leg (stated plainly): the menu-initiated
  load (BEGIN) and everything past it. Azahar cannot
  activate menu BEGIN (documented M5B4–B6 limitation). The
  card carries the receipts in load order — the BSP slot's
  serve receipt is now on its **fourth asking** (serves=0
  three runs running because BEGIN was never reached).

## Files

- `phase2/m2/rd-vanilla/tr_ghoul2.cpp` — core-order flip;
  seven printf sites fixed + relabelled; block-head addendum.
- `phase2/m4/code/client/cl_main.cpp` — CL_RefPrintf funnel
  witness (FUNNEL lines via HLog).
- `phase2/m4/source/main.cpp` — COREPROBE/CENSUS prefixes
  derive from BUILD_TAG.
- `phase2/m4/code/qcommon/z_memman_pc.cpp` — instrument
  strings relabelled M5B8.
- `phase2/gl-layer/src/gl_texture.c`, `gl-layer/src/gl_core.c`
  — TEXSUBCHK/PREVIEWDRAW relabelled M5B8.
- `phase2/build-m5-8.sh` — TAG=M5B8, VER=13312; twins derive.
- `builds/test-card-m5-8.md` — the hardware card.
