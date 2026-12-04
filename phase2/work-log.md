# JK 3DS — Phase 2 work log (Spike A: the GL layer)

**Why phase2/:** Phase 1 closed with Nate's Build 3 hardware verdict
(skinning realistic case confirmed, hybrid architecture standing).
Spike A — implementing our clean-room GL layer under rd-vanilla per
phase1/spike-a-gl-scope.md — is a new workstream with its own builds
(Build 4 onward), so it gets its own phase folder. The scope doc remains
the plan of record; this log is the running record.

## Standing inputs
- Plan: phase1/spike-a-gl-scope.md (M0–M5, 91 claimed entry points,
  capability story §3, price 5–7 wk FTE).
- Nate's ruling (recorded phase0/picaGL-decision.md + scope §1): no
  email, picaGL code never used, design study at idea level only.
- Architecture: phase1/skinning-architecture.md (hybrid CPU/GPU
  skinning; GPU skinning later behind the Ghoul2 seam — NOT through
  this GL layer; Spike A scope unchanged).

## Pass 1 — M0/M1 skeleton (this pass)
- API contract written by coordinator: gl-layer/include/jka_gl.h
  (all entry points as jkaGL* symbols), jka_gl_platform.h (host seam,
  present takes an eye parameter), qgl.h (the retarget shim — the
  entire seam with rd-vanilla).
- Coordinator's quick count: 335 qgl function defines in stock qgl.h;
  76 core defines have direct call sites in rd-vanilla; the scope's 91
  adds the ARB/EXT/NV extension set. Lane A produces the authoritative
  reconciled inventory.
- Lane A: M0 audits (index width, stencil wrap ops, LockArrays
  conditionality, clip-plane site, extension-probe table, display-list
  contents) + inventory -> gl-layer/docs/m0-audits.md.
- Lane B: layer implementation on citro3d -> gl-layer/src/, status
  table -> gl-layer/docs/implementation-status.md, libjkagl.a.
- Lane C (after B): desktop compile-check of rd-vanilla core files
  against the retargeted qgl.h; Spike A smoke build (Build 4) through
  OUR layer only; packaging (.3dsx + .cia, CTR-P-JK04 / 0x4A4B3, 178 MB
  RSF) + test card.

## Results

### Lane A — M0 audits + inventory: DONE
Full doc: gl-layer/docs/m0-audits.md; list: docs/entry-points-definitive.txt.
- Definitive link surface is **92** symbols (scope's 91 was a raw
  paren-grep count: 76 core + 16 extension − 1 overlap; grep missed
  qglArrayElement, a callback-passed symbol, and included the
  commented-out-only qglGetDoublev). Live-used set is also 91 with
  different composition. Header gap found and fixed by coordinator:
  jkaGLArrayElement added to jka_gl.h + qgl.h.
- Index width: renderer submits GL_UNSIGNED_INT, but tess batches cap
  <1,000 verts — USHORT narrowing/split is provably safe.
- Stencil wrap ops ARE used (tr_shadows.cpp:356–357, Carmack's-reverse
  one-drawcall path), coupled to the glStencilOpSeparate proc probe
  (tr_init.cpp:678): symbol exists in our retarget → one-drawcall path
  is live → wrap ops must work. Named M1-priority item.
- LockArraysEXT: fully conditional + NULL-guarded; not advertising
  GL_EXT_compiled_vertex_array means zero calls. Pin semantics CUT.
- Display lists: only list ever compiled is the dead NV-combiner glow
  list; other CallList sites are a combiner case + a never-fed stub.
  Record/replay CUT — log-once no-ops are the final disposition.
- Clip plane: the portal-view clip (tr_backend.cpp:564) — no existing
  substitute; logged fallback stands, real future item.
- BIGGEST SURPRISE: under our capability story, R_DrawElements
  resolves to the strip path (Begin + ArrayElement + End,
  tr_shade.cpp:176–197) — immediate mode is the tessellation HOT PATH;
  DrawElements is normally never called. §2.2/§2.3 priorities swap.
- GL_QUADS via DrawArrays is a live path (quicksprite) — quad→triangle
  conversion required in all submission paths.
- GetIntegerv must answer MAX_TEXTURE_UNITS/MAX_TEXTURE_SIZE
  (tr_init.cpp:476, 722) — confirmed load-bearing, already in design.
- picaGL §5.1 verification: all rows supported by Round 2 task2's doc
  except two premises — F1: task2's "ioQuake USHORT indices prove
  compatibility" does NOT transfer (rd-vanilla submits UINT);
  F2: task2's "rd-vanilla uses no display lists" premise is wrong
  (conclusion survives via the capability story). Scope amended below.
- Lane B brief amended with all of the above (message sent mid-run).

### Lane B — GL layer implementation: DONE
Full table: gl-layer/docs/implementation-status.md (101 entry points).
- Dispositions: **REAL 57 · RECORDED-emitted-at-draw 17 ·
  RECORDED-not-yet-emitted 7 · STUB-LOGGED 10 · DEAD 10.**
- libjkagl.a builds for ARM11 with zero errors/warnings; picasso
  shader .shbin generated and linked in; host compile check
  (JKA_GL_NO_BACKEND) passes; all 101 header symbols verified in the
  archive via nm.
- ArrayElement implemented as the hot path; QUADS→two-triangles real
  in all three submission paths; LockArrays bookkeeping-only and
  display lists log-once no-ops (both final, per Lane A).
- Stencil: wrap-op bits EXIST on PICA200 (GPU_STENCIL_INCR_WRAP /
  DECR_WRAP) and are emitted for real. BUT the GPU has a single
  stencil-op register — StencilOpSeparate with differing front/back
  ops is implemented by splitting the draw into two cull-separated
  passes, giving exact two-sided semantics and covering the live
  one-drawcall Carmack's-reverse path.
- Header gaps found (reported, API unchanged): no jkaGLTexEnvfv →
  GL_TEXTURE_ENV_COLOR unsettable; GL_BLEND TexEnv uses the default
  env colour (0,0,0,0); nothing in rd-vanilla's called set is blocked.
  GL_PACK_ALIGNMENT answered (=4) in GetIntegerv per audit §2e.
- Open items (in status doc): PolygonOffset RECORDED-not-emitted
  (citro3d exposes no depth-bias API — M1 item); fog LUT built from
  real renderer params + projection-derived near/far, with LUT
  indexing / framebuffer-tilt sign / clear-depth word layout on the
  hardware-verify list for the M1 state scene.

### Lane C — compile-check + smoke build: RUNNING
Desktop compile of rd-vanilla core files against the retargeted qgl.h
+ nm symbol cross-check, then Build 4 packaging (smoke app drafted by
coordinator at phase2/smoke/).
