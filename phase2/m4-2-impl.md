# M4-2 Implementation — Row Flip + Real TexSubImage2D (Dec 4, 2026)

Lane: M4-2 implementation. Scope: exactly the four convicted items
from the M4-1 hardware-verdict investigation — nothing speculative.
Tag: **M4BOOT2**, title slot UniqueId **0x4A4C1** (after M4-1's
0x4A4C0; ProductCode stays CTR-P-JKM4). Log on target:
`sdmc:/jka/m4boot.log` (same name as M4-1; the build overwrites it).
Build script: `phase2/build-m4-2.sh`. Card:
`builds/test-card-m4-2.md`.

## 1. Texture row flip (gated, M4-only)

Convicted mechanism: the GL layer uploaded texture rows verbatim
with no GL→PICA V conversion, so sampled images display vertically
flipped (Nate's hardware photos: logo line ORDER preserved, each
glyph's pixels inverted = texture inversion, not geometry).

Implementation: one shared staging helper in
`gl-layer/src/gl_texture.c`, `uploadStagedLevel()` — every upload
path now stages through it (texBuild's per-level loop, the
TexImage2D caller-mip path, and the TexSubImage2D re-upload), and
the row reversal happens **inside the helper, at staging time
only**, when `JKA_GL_FLIP_UPLOAD_ROWS` is compiled in. Retained CPU
copies (`JkaTex.cpuCopy`) and caller buffers stay in caller order,
so mip generation (downsample) and the TexSub merge work in caller
order and all staged paths agree. No client/viewport/clip code was
touched (`jkaClipRows`, viewport, tr_draw all untouched).

Gate: the macro defaults to **0** in
`gl-layer/src/jka_gl_internal.h`. It is defined **only** by the M4
build: `build-m4-2.sh` passes
`JKA_GL_EXTRA_CFLAGS=-DJKA_GL_FLIP_UPLOAD_ROWS=1` to the gl-layer
make (new empty-by-default variable in `gl-layer/Makefile`) and
`m4/Makefile`'s M4DEFS carries the same define. Harness builds are
bit-unaffected. The layer logs one line at init when compiled in:
`jkaGL: JKA_GL_FLIP_UPLOAD_ROWS=1 compiled in (M4-2): ...` —
present at line 6 of the Azahar run's m4boot.log. The flip's
global-vs-cinematic-only scope is not yet proven for the harness
world; M4-2's hardware run is the discriminator.

## 2. TexSubImage2D (real)

Convicted: the menu background cinematic froze on its first frame
because every later frame's sub-upload was dropped by the stub at
`gl_stubs.c` (the cinematic is the only caller class —
`tr_draw.cpp` RE_UploadCinematic / DrawCinematic, full-frame
same-size level-0 updates).

Implementation in `gl_texture.c` (`jkaGLTexSubImage2D`; the stub is
removed from `gl_stubs.c`): convert the incoming pixels with the
layer's existing `convertPixels`, merge the rect into the retained
level-0 CPU copy (`JkaTex.cpuCopy`, padded POT dims — partial rects
work via the merge), then re-upload the **full level 0** through
`uploadStagedLevel` (the shared staged `C3D_TexLoadImage` path;
texture memory is never written directly — Morton tiling makes a
sub-rect memcpy wrong, and VRAM is CPU-read-only under the RSF).
Only level 0 is retained, so level != 0, a missing CPU copy, an
out-of-range rect, or a format mismatch is log-once + count + drop,
as the stub behaved. Counters: `jkaGlTexSubApplied` /
`jkaGlTexSubDropped` (getters in `jka_gl_platform.h`), a periodic
log line every 120 applied uploads, and the M4 10 s frame report
now carries `texSubApplied=` / `texSubDropped=`.

## 3. Console serialisation

`phase2/m4/source/harness_log.cpp`: a `std::mutex` at the single
choke point `HLog`. Formatting happens outside the lock; the
console `printf`, the SD `fprintf`, and the flush happen inside one
lock hold, so worker-thread and main-loop writers are atomic per
line on both sinks and the SD log stays correct.

## 4. Labels instrumentation (capture only — no label fix)

Labels remain OPEN; the font path is exonerated and no fix was
attempted. In `m4/platform3ds/client_boot.cpp`, when the menu
watchdog fires (MENU REACHED), the host now arms the layer's
existing one-shot debug arms once — `jkaGLDebugArmClipLog()` +
`jkaGLDebugArmStateLog()` — and logs the marker
`M4 LABELS-PROBE ARMED: ...`. The arms are one-shot by design (each
clears on its first submit — that is the disarm), so the following
frames' submits, including any glyph StretchPic submits, land in
m4boot.log with clip coords + bound texture per unit.

Azahar proof it works: immediately after the marker, the log
captures a 4-vert full-screen quad submit (CLIPLOG: pos
(0,480)-(640,0), all inrange=1; STATELOG: unit0 boundTex=2050,
tex2d=1, tc0 spanning [0,1]×[0,1]) — the cinematic StretchPic,
exactly the submit class the probe exists to catch.

## Azahar verification (plain Azahar 2127.0.1, CIA-install route)

Isolated dir `phase2/scratch/azahar-m4/` (own display :96), CIA
installed into its virtual SD (title 04a4c100), NCCH booted via
`scratch/azahar-jk.sh`. Evidence:
`scratch/azahar-m4/evidence-20261204-145702/` (m4boot.log copied in).

Run 1 (420 s wall, 1,072-line m4boot.log):

- `--- Common Initialization Complete ---` — Com_Init completes. ✓
- `M4 MENU REACHED state=CA_DISCONNECTED frames=300 fps=14.0
  keyCatchers=0x2` at line 958. ✓
- Flip line present at line 6; `M4 LABELS-PROBE ARMED` at line 959,
  CLIPLOG/STATELOG capture follows (above). ✓
- **Zero** `TexSubImage2D` stub lines; the STUB-LOGGED line is
  gone. ✓
- Sub-uploads applied and climbing all run: periodic lines reach
  `applied=4920 dropped=0`; frame reports show
  `texSubApplied=4575 → 4738 → 4902`, `texSubDropped=0`
  throughout. The cinematic uploads ~1 sub-upload per client frame
  (4,902 applied at frame 4,966). ✓
- Guest ran 4,966 frames at ~16 fps in the menu state, no
  EB-ERROR / FATAL lines.
- Exit: the injected START keypress did not land in run 1 (the
  known Azahar window-focus quirk — M4-1 run 12 and Build 16's
  300 s run missed it the same way), so the log ends mid-run at
  the script's kill; clean exit was re-tested in run 2 (below).

Run 2 (300 s wall, evidence-20261204-150429, 1,136-line log):
MENU REACHED again (frames=300, fps=14.1), labels probe armed and
captured, sub-uploads climbing to `texSubApplied=9367
texSubDropped=0` at frame 9,485 — and the START keypress landed
this time: `IN: START pressed -> exit requested`, `M4 EXIT
requested (START/HOME): frames=9493`, `M4 host: GL layer shutdown
done`, `JKA3DS tag=M4BOOT2 EXIT clean`. **Exit clean ✓.** All five
Azahar gate criteria pass across the two runs (Com_Init, MENU
REACHED, no stub line, applied counter increasing, clean exit).

**No orientation verdict is claimed from Azahar** — its present
path is known-unreliable for orientation (M4-1 impl doc). Whether
the splash is upright, the video animates on the real panel, the
yellow bar tracks the video, and the labels show is Nate's
hardware call via the test card.

## Files changed

- `gl-layer/src/gl_texture.c` — `uploadStagedLevel()` shared
  staging helper (+ flip), texBuild + TexImage2D mip path routed
  through it, real `jkaGLTexSubImage2D` + counters/getters.
- `gl-layer/src/gl_stubs.c` — TexSubImage2D stub removed.
- `gl-layer/src/jka_gl_internal.h` — flip macro (default 0) +
  counter externs.
- `gl-layer/src/gl_core.c` — init log line when flip compiled in.
- `gl-layer/include/jka_gl_platform.h` — counter getters.
- `gl-layer/Makefile` — `JKA_GL_EXTRA_CFLAGS` (empty default).
- `m4/Makefile` — TARGET `jka3ds_m4boot2`, M4BOOT2 title/desc,
  `-DJKA_GL_FLIP_UPLOAD_ROWS=1` in M4DEFS.
- `m4/jka-178.rsf` — UniqueId 0x4A4C1, M4BOOT2 title.
- `m4/source/main.cpp` — BUILD_TAG `M4BOOT2`, banner/tag lines.
- `m4/source/harness_log.cpp` — HLog mutex.
- `m4/platform3ds/client_boot.cpp` — labels-probe arming at MENU
  REACHED + texSub counters in the frame report.
- `build-m4-2.sh` — new (pattern of build-m4-1.sh).
