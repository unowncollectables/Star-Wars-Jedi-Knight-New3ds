# JK M4-7 — the NoMip clamp (cheatsheet fix), as an integration source for M5 rung 1

**Change of plan (Nate, Dec 4, 2026): there is NO separate M4-7 test
build.** This document + `phase2/m4-7-clamp.patch` are the deliverable:
the clamp, Azahar-gated in an M4-7 gate vehicle, packaged as a patch
for the M5 rung-1 crew to apply and ship inside their build. A gate
CIA exists (`builds/jka3ds-M4BOOT7.cia`, TMD version 7168 = 7.0.0,
md5 f6fbe2fb5d4b83e72377d17c677068f0) — **unpublished; Nate will
never be asked to install it.** No test card was produced.

Authority: `phase2/cheatsheet-texture-audit.md` §6 (the fix) and
`phase2/hardware-verdict-m4-5.md` (the conviction evidence). The
audit's headline: the demote-rebuild was **our layer's invention** —
upstream rd-vanilla, vitaGL, JAVITA and the Android lineage all treat
NoMip as sampler state on the existing texture. M4-7 deletes the
invention.

## 1. Integration instructions (for the rung-1 crew)

From `phase2/`:

```
patch -p1 < m4-7-clamp.patch
```

Five files change:

| File | Change |
|---|---|
| `gl-layer/src/gl_texture.c` | the clamp (§2) — 1,816 → 1,322 lines |
| `gl-layer/src/gl_core.c` | `jkaSentinelPresentHook()` call removed from `jkaBackend_Present` |
| `gl-layer/src/jka_gl_internal.h` | sentinel hook declaration removed |
| `gl-layer/include/jka_gl_platform.h` | A/B-switch + sentinel public declarations removed |
| `m4/platform3ds/client_boot.cpp` | the boot-time phase-A HLog and the frame-30 phase-B block removed (replaced by M4-7 notes) |

The patch was generated against the shared tree and **verified**: it
applies cleanly with `patch -p1` to pristine shared copies, and the
four gl-layer files come out byte-identical to the gated gate-vehicle
tree. The shared `client_boot.cpp` is the patch's baseline, so both
its hunks apply directly.

After applying, **no other call sites need changes**: a tree-wide
grep of the shared tree found the only consumers of the removed APIs
were `client_boot.cpp` (both sites patched) and `gl_core.c` (patched).
`sys_3ds.cpp` / `main.cpp` never referenced them. If your tree has
grown any new reference to `jkaGLDebugSetDemoteEnabled`,
`jkaGLSentinelArm*`, `jkaForceLinearOnce` or DEMOTECHK since, it must
be dropped — those symbols no longer exist and the link will say so.

Not in the patch (gate-vehicle identity only, do not port):
`m4/source/main.cpp` BUILD_TAG/banner and the `m4/Makefile`
TARGET/TITLE in the gate tree. `phase2/build-m4-7.sh` is included in
the staged set only as the gate vehicle's build record.

## 2. What was removed, and the clamp that replaced it

In `gl_texture.c`:

- **The demote branch in `jkaTexReassert`** — deleted whole. The
  reassert now ends with the clamp, the **only `maxLevel` write in
  the file**:

  ```c
  tex->maxLevel = filterIsMipmap(t->minFilter)
      ? (u8)(t->allocLevels > 0 ? t->allocLevels - 1 : 0)
      : 0;
  ```

  Sampler state on the existing texture; uploaded bytes never move.
- **The texParamCommon MIN_FILTER rebuild logic** — both directions
  deleted: the demote rebuild AND the symmetric "promote" rebuild
  (mipmap filter arriving on a single-level allocation). The arm now
  only records `t->minFilter`, logs one CLAMP line for the NoMip-on-
  chain case (and a note for the promote case), and applies params.
  A filter change can no longer destroy anything.
- **`demotePending`** and the deferred-demote design — struct field,
  setters, and the deferral-at-first-bind block in `jkaTexReassert`
  all gone. This is the stale-state class the audit convicted in
  tex 2056 (a pending flag from a 16×16 registration surviving a
  correct 512×512 re-registration and destroying it at bind).
- **DEMOTECHK** — the M4-5 destination-readback witness (struct
  fields `rbArmed`/`rbStagedFnv`/`rbData`/`rbTexSub`, arm sites in
  the upload path, deferred readback in the reassert): deleted. Its
  question is answered (destinations held zeros; see verdict-m4-5
  and the M4-6 impl's FNV postscript).
- **The M4-6 SENTINEL section** — arm/readback/present-hook/quads
  (~410 lines), its struct fields (`isSentinel`, `sentinelExpect*`),
  the `jkaForceLinearOnce` routing it used, the present-hook call in
  `gl_core.c`, and the declarations in both headers: deleted. Its
  verdict is a mechanism footnote now, not machinery.
- **The A/B switch** (`jkaDemoteEnabled`,
  `jkaGLDebugSetDemoteEnabled`, `jkaGLDebugDemoteEnabled`): deleted;
  there is nothing left to switch.
- In `client_boot.cpp`: the sequencer's frame-30 phase-B block and
  the boot-time phase-A HLog are gone (M4-7 notes stand in their
  place). Census arms B–E and both censuses are **untouched**.

**Retire list: STAYS.** Both remaining users are upload-path, not
filter-driven: `texBuild` retiring a replaced object on
re-registration, and `uploadStagedLevel` retiring VRAM staging
buffers. Nothing routes through a rebuild in response to a filter
parameter anymore — see the grep evidence.

**Honest cost** (from the audit): NoMip mip chains stay resident —
≈4/3 × level 0 (the font chain is 699,392 B vs 524,288 B level-0-only).
Recoverable later at LOAD time if ever needed; not in this fix.

## 3. Grep evidence (run on the final gated source)

```
1. "demotePending" across gl-layer/src, gl-layer/include,
   m4/platform3ds, m4/source:                          0 hits
2. Deleted-machinery identifiers (jkaGLDebugSetDemoteEnabled,
   jkaGLDebugDemoteEnabled, jkaGLSentinelArm,
   jkaSentinelPresentHook, DEMOTECHK, jkaForceLinearOnce,
   rbArmed, isSentinel) in code:                        0 hits
   (remaining matches are tombstone/history comments only)
3. texBuild( sites in gl_texture.c: exactly 3 — forward decl
   (447), definition (836), ONE call (1076) inside the
   TexImage2D upload path. No filter path reaches it.
4. C3D_TexDelete sites: retire OOM fallback (201), retire
   tick (220), jkaTexReset (318), jkaGLDeleteTextures
   (1314) — all lifecycle, none filter-driven.
5. "maxLevel =" writes: exactly ONE (476, jkaTexReassert,
   the clamp formula in §2).
6. Removed-API call sites in client_boot.cpp:           0
```

Binary-level confirmation on the gated ELF: `DEMOTECHK` strings 0,
`SENTINEL` strings 0, `CLAMP tex=` format strings present ×3; the
only "demote" strings left are the M4-7 note lines themselves.

## 4. Azahar gate evidence

Gate vehicle: the M4-6 tree copied to `scratch/m47-build-tree/`, the
§2 edits applied, built by `build-m4-7.sh` (frozen title
0x0004000004A4C200, TMD version parse-back **7168 = 7.0.0**, JK icon
md5 matches the programme icon). Gate: isolated `azahar-m7` user
dir, CIA-install route, 480 s run.
Evidence: `phase2/scratch/azahar-m7/evidence-20261204-233229/`
(`m4boot.log`, 1,342 lines; screenshots; azahar log).

| Criterion | Result |
|---|---|
| Boot → menu | **MENU REACHED** (frame 300, CA_DISCONNECTED, keyCatchers 0x2); ~24 fps in Azahar at settle |
| Rebuild traffic | **ZERO.** DEMOTECHK / SENTINEL / demoted / DEFERRED / READBACK / "demote ON": 0 lines. The only "demote"/"rebuild" strings in the log are M4-7's own two note lines and the CLAMP lines' "no rebuild" suffix — annotations, not machinery output |
| Clamp fires | **76 CLAMP lines.** Param-time: every NoMip registration logged, incl. tex 2048 (font, 7-level allocation) and tex 2056 (2-level). Bind-time, the two M4-5-watched textures: `CLAMP tex=2083 maxLevel=0 at first bind (allocLevels=6 minFilter=0x2601 data=0x14bc5700)` and `CLAMP tex=2056 maxLevel=0 at first bind (allocLevels=1 … data=0x1f05dc00)` — maxLevel pinned 0, data pointers are the load-time allocations; nothing moved |
| Census arms | CENSUS + CENSUS2 ARMED; arms B, C, D, E sequence complete (E's TexSub freeze window ran, texSubFrozen=600; texSubDropped=0 throughout) |
| Exit ladder | The gate's START attempt landed: EXIT requested → client loop returned, trigger=START (voluntary) → `EXIT clean` |
| Faults | FATAL / panic / EB-ERROR: **0** |

Azahar caveat (established across M4 gates): its texture storage
diverges from hardware — its top-screen menu still shows Azahar-side
sampling smear and a black splash area, while the bottom-screen
status text renders crisp. The gate proves the change is sound and
rebuild-free; it does not judge the picture.

## 5. The falsifiable prediction, restated for the rung-1 build

The audit's prediction rides the rung-1 build's first hardware card
unchanged: **phase-A's clean art AND crisp text in one
configuration** — menu text readable, splash/art clean, corner
cinematic (tex 2056) present at its real rect. If text still slabs
with maxLevel provably 0 (the CLAMP lines in the hardware log prove
it), the textslab lane's §6 suspects (emitted-words capture) are
next — but the destination-DIFF evidence class is closed: nothing
uploads at bind time anymore.

Registry: class 42's JK cell — the M4 branch's mechanism (the demote
rebuild) is removed at the source; the cell closes when the rung-1
hardware photo confirms the prediction.
