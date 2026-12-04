# JK Build 7 hardware verdict — Nate's eyes + log, Dec 3, 2026

**Eyes:** "a single garbled frame of mess like static" — then nothing.
**Log** (115 lines): pk3 census fine (22,761 files), GL layer init fine,
extension init CORRECTLY reports "...GL_ARB_vertex_program not found" /
"...GL_ARB_fragment_program not found", default images upload (texture
IDs 2048–2073), one "TexParameter with no texture bound" (benign,
layer-logged), then:

```
GL jkaGL: CAPABILITY LEAK: GenProgramsARB called
GL jkaGL: CAPABILITY LEAK: BindProgramARB called
GL jkaGL: CAPABILITY LEAK: ProgramStringARB called
GL jkaGL: GetIntegerv unsupported pname 0x864b
```

— and the log stops. No frame lines, no FATAL, no clean exit.

## Diagnosis (from the code, anchored on the log's last lines)

**The garbled frame** is `R_Splash()` (tr_init.cpp): during
`InitOpenGL` it draws the menu/splash quad and calls
`ri.WIN_Present` exactly once. That single present — splash drawn
before the renderer's image/shader state was fully up — is the one
frame Nate saw. Nothing was ever presented again, because the process
died during `R_InitShaders`, still inside `BeginRegistration`, long
before `LoadWorld` or the frame loop.

**The leak.** `CreateInternalShaders()` (tr_shader.cpp) calls
`ARB_InitGlowShaders()` (tr_arb.cpp) **unconditionally**. Its
capability gate is upstream's `if ( qglGenProgramsARB )` — a
loaded-pointer test. But the qgl.h retarget maps that name by macro to
`jkaGLGenProgramsARB` in every TU **except** tr_init.cpp (M2 patch 01
`#undef`s it there and substitutes a real pointer variable). In
tr_arb.cpp the "test" therefore evaluates the *address of the layer's
stub function* — always non-NULL — so the gate can never fail. The one
honest check lives in tr_init.cpp's `GLimp_InitExtensions`, which
consulted `ri.GL_ExtensionSupported` / `ri.GL_GetProcAddress` (the
harness answers "not supported" / NULL, exactly as designed) and left
its checked pointers NULL — a verdict no other TU can see, and
`ARB_InitGlowShaders` never consults the combined global it feeds,
`g_bDynamicGlowSupported`. The smoke builds never exposed this: they
never ran `R_InitShaders`.

**The silence.** After the three stub calls, tr_arb.cpp runs the
classic upload-check idiom:

```c
int iErrPos = 0;
qglGetIntegerv( GL_PROGRAM_ERROR_POSITION_ARB /* 0x864B */, &iErrPos );
assert( iErrPos == -1 );
```

The layer did not implement 0x864B and wrote 0 → the assert failed →
`__assert_func` → `abort()`. Asserts are live in this build (no
`-DNDEBUG` in the m2 Makefile). Assert output goes to stderr, which a
CIA discards; the death is not an `ri.Error`, so the harness's longjmp
FATAL path never fires and no FATAL line is written. The process
simply stops mid-init — matching the log byte-for-byte, including the
absence of the fragment-program half of `ARB_InitGlowShaders` (the
`qglCombinerParameteriNV` branch and second GenProgramsARB call were
never reached, which independently confirms execution stopped at the
assert and nowhere else).

## Fix (Build 8)

- **M2 PATCH 03 (rd-vanilla/tr_arb.cpp):** `ARB_InitGlowShaders` now
  opens with the renderer's own verdict — `if (!g_bDynamicGlowSupported)`
  it prints "...skipping ARB glow shader init (dynamic glow not
  supported on this GL)" and returns, leaving `tr.glowVShader` /
  `tr.glowPShader` zero. That global (tr_backend.cpp, set by
  `GLimp_InitExtensions` in `InitOpenGL`, before `R_InitShaders`) is
  true only if rectangle textures + ARB vp/fp + ≥4 texture units +
  combiners-or-fragment-program ALL check out — impossible under the
  layer's advertised capabilities — and the render-time glow path
  (tr_backend.cpp, `RB_RenderScene`) is gated on it anyway, so the
  skip loses nothing. Every other programmable-pipeline path was
  audited: `BeginPixelShader` / `RB_BlurGlowTexture` are reachable
  only under that same gate; `R_Shutdown`'s DeleteProgramsARB branch
  requires `tr.glowVShader != 0`, now never set.
- **Layer defense in depth (gl_matrix.c):** `jkaGLGetIntegerv` now
  answers `GL_PROGRAM_ERROR_POSITION_ARB` with **−1** ("no error") —
  the accept-and-ignore `ProgramStringARB` stub can never produce a
  program error, so −1 is the honest answer, and any future recurrence
  of the upload-then-assert idiom degrades instead of aborting.
- **Leak family completed (gl_stubs.c / jka_gl.h / qgl.h):** the
  remaining ARB program entry points — ProgramEnvParameter4d/4dv/4fv,
  ProgramLocalParameter4d/4dv/4f/4fv, GetProgramEnv/ LocalParameter
  dv/fv, GetProgramivARB, GetProgramStringARB, IsProgramARB — are now
  mapped in qgl.h to leak-logging layer stubs (Get* write defined
  zeroes / empty string; IsProgramARB returns GL_FALSE). tr_init.cpp
  already `#undef`s every one (patch 01), so its pointer variables —
  and their NULL verdict — are untouched. Any recurrence through any
  entry point now names itself in the log.

Build 8 is otherwise Build 7 unchanged: same academy5 target, same
spawn + slow pan, same log structure (build8.log). Compile/link
verified, host NO_BACKEND layer check passes, title CTR-P-JK08 /
0004000004A4B700 verified in-file. Hardware verdict pending Nate's run.

# JK Build 11 addendum — Nate + log, Dec 4, 2026
STACK FIX PROVEN ON HARDWARE: "LOAD LoadWorld(maps/academy5.bsp)
done in 14608 ms" — the first completed world load in the project.
G2CHAR created 3 of 3 (Kyle/Luke/Reborn); G2COST flowing (optimised
skinning ~1.9-2.5 ms/f/character at ~1k verts/f); 1,609 frames; EXIT
CLEAN. BUT: Nate's eyes = "red smeared texture on a static like
screen"; frame avg 111.75 ms (~9 fps). The crash era is over; the
world renders WRONG (lightmap/texture path — R_LoadLightmaps ran on
hardware for the first time in this build) and SLOW. Both are the
next lane's targets.

# JK Build 12 verdict — Nate's photos + log, Dec 4, 2026
STILL CORRUPT: photos show world geometry rendering with perspective
(red/pink flat-shaded shapes) but large areas covered in multicolour
STATIC NOISE — textures sampling as noise. The mip-overflow fix did
NOT cure it. Log facts: LoadWorld done (15.2 s), clean exit, LIGHTMAP
DUMP lm0 texels plausible greys (75,75,75 / centre 98,101,80);
STATELOG unit0 tex 2097 (6 levels), unit1 tex 2080 (5 levels), tc
ranges sane. FRAMET VERDICT: the frame cost is the GHOUL2 section —
~126 ms in character windows (wall ~153 ms) while world is ~7-9 ms
and present ~13-16 ms; the earlier "present/SYNCDRAW ~100 ms"
hypothesis is DEAD. Perf and picture are now separate bugs.

# JK Build 13 verdict — Nate's photo + log, Dec 4, 2026
PARTIAL FIX. Photo (character view): upper wall/floor surfaces now
render smooth clean pale-grey/cream — NO red wash; the byte-order
fix visibly worked. The LOWER FLOOR is still multicolour static.
Log: submits collapsed as designed (lsub(g)=23), TEXSUM pairs
present, clean exit — but ghoul2 still ~126 ms/f, g2flush ~109 ms.
Build 14 lanes: Lane A (m3-noise2-lane-a.md) identified the floor
texture as tex 2097 = textures/rift/floor1b and host-proved its
content/layout/all 6 mip levels BIT-EXACT — the layer is exonerated;
the fault is at GPU sampling time (LOD past the chain vs tc fetch).
Lane B (m3-flush2-lane-b.md) convicted the fetch/convert loop in
gl_draw.c (~90 ms of g2flush, outside both old accumulators) and
shipped a bit-identical fast path. Build 14 carries both: fast
fetch + FLOORDIAG (tex 2097 forced non-mipmap for one run).

# JK Build 15 verdict — Nate's photo + log, Dec 4, 2026
FLOOR STILL STATIC. Photo (corridor view): the yellow trim band
renders across the floor and the walls are clean, but the floor
surface itself is still multicolour static — the same surviving
floor noise as Builds 13/14, unchanged by Build 15's reassert.
Log: LoadWorld done (17,535 ms), 1,643 frames, EXIT CLEAN — a
clean run, no crash, no FATAL.
FLOORLOG: pre == post == record for BOTH tex 2097 (the floor,
textures/rift/floor1b) and the control tex 2098, at every ladder
phase — data DATA-MATCH, fmt 0, size 262144 (struct == record),
dim 256x256, param wrapS=REPEAT / wrapT=REPEAT, maxLevel 5,
allocLevels 6. The C3D_Tex struct at draw time is exactly what the
layer's own records say it should be, before and after the
jkaTexReassert rewrite.
TEXLIVE: MATCH on all levels L0–L5 for both textures — the live
texture memory at draw time checksums identically to the upload
record on every level (2097: L0 68edf9ce, L1 98e1c8f3, L2
66026c51, L3 fca49996, L4 814db267, L5 753081da; 2098 likewise
MATCH L0–L5).
VERDICT ON THE TWO SUSPECT MECHANISMS: (A) struct disturbance —
DEAD. The struct fields are undisturbed at draw time; pre ==
post == record, so there was nothing for the reassert to fix and
the floor did not change. (B) memory stomp — DEAD. The texture
bytes in memory at draw time are bit-identical to what was
uploaded, on every mip level, for the floor texture and the
control alike. With staged bytes (Build 14 TEXSUM), allocation,
fetched texcoords, struct, and now live memory all proven, the
fault is downstream of texture memory — in GPU sampling /
register-block / TEV territory, which is where Build 16 looks.
LOAD BAR: LOADSTAGE lines present in the log (16 / 24 / 32 / 40 /
48 / 88 / 94 / 100%) — the load-progress bar worked log-side.
FRAMET: character windows consistent with Build 14 — wall
~78–85 ms, ghoul2 ~52–55 ms, g2flush ~35 ms (e.g. wall 82.15 /
ghoul2 54.42 / g2flush 35.13; wall 85.03 / ghoul2 54.12 /
g2flush 34.80). No perf regression from the reassert/FLOORLOG
instrumentation.
