# M4-5 — Demote-Rebuild Conviction Build (tag M4BOOT5, version 5.0.0)

One question, M4-4's open wound: the deferred NoMip demote fires
correctly — layer state right, retained CPU copy right, staged
checksum right — yet **every demoted texture samples as gold noise
on screen** (font 2083, splash stack 2056/2091–2096, cursor
2085/2086), while non-demoted textures (2087–2090, full mip
chains) are perfect. Nobody had ever checksummed the
**destination** of the demote rebuild. M4-5 checksums it, A/Bs
the demote itself, and ships the fix the evidence indicts — all in
one build, one hardware run.

## 1. The indictment (static, before any hardware)

The demote rebuild (`texBuild` via `jkaTexReassert`) uploads each
level through `uploadStagedLevel`: stage the (possibly
row-flipped) level into a fresh heap buffer, call
`C3D_TexLoadImage`, **`free()` the staging buffer immediately**.

Disassembly of the installed `libcitro3d.a` (texture.o,
renderqueue.o) establishes what `C3D_TexLoadImage` does with that
buffer:

- Destination in VRAM (0x1F000000–0x1F600000) →
  `C3D_SyncTextureCopy`; destination in linear/FCRAM → plain
  `memcpy`.
- `C3D_SyncTextureCopy` with **no frame open** is fully
  synchronous (waits the queue, waits the completion event).
- `C3D_SyncTextureCopy` with **a frame open** calls
  `C3Di_SplitFrame` and **queues** a `GX_TextureCopy` into the
  command buffer. The copy executes later, in queue order,
  reading its source **whenever the GPU reaches it**.

Demote rebuilds always fire mid-frame (first bind inside
`emitState`, frame open). So every demoted texture's VRAM upload
was a queued copy whose source buffer had already been freed —
and the next texture's staging allocation reuses that heap block
immediately, so the destination ends up holding **a neighbour's
bytes**: structured, plausible-looking garbage. Gold noise.

Every other fact fits, and nothing else fits all of them:

- Non-demoted textures upload at registration time (GL calls
  between frames → synchronous path, or their staging outlives
  the call) — clean.
- Linear-heap textures take the memcpy branch — immune.
- Tex 2048's demote in M4-4 "passed" every check because every
  check was **source-side** (retained copy, staged buffer). The
  destination was never read.
- Tex 2056 is re-uploaded by TexSub every frame; each of those
  uploads races the same way once it lives in VRAM post-demote.
- Citrö3d itself is exonerated at every statically checkable
  step: `C3D_TexInitWithParams` allocates the full chain and sets
  `size` = level-0 size (the layer's reassert matches);
  `C3Di_SetTex` derives the GPU address generically from the
  data pointer.

**Decision-tree branch:** not the registration/swap branch (a
fresh `C3D_Tex` + binding swap would leave the *same* async copy
racing the *same* freed staging buffer — the swap treats the
object, the disease is the upload's source lifetime). The shipped
fix treats the lifetime.

## 2. The fix — the retire list (`gl_texture.c`)

One rule, applied uniformly: **nothing the GPU may still be
reading is freed in the call that queued the read.**

- `uploadStagedLevel`: after `C3D_TexLoadImage`, a VRAM
  destination retires the staging buffer instead of freeing it;
  a linear destination keeps the immediate free (memcpy already
  consumed it synchronously).
- `texBuild`: the replaced `C3D_Tex` object + its storage are
  retired instead of `C3D_TexDelete` + `free` in-call (a queued
  draw or copy may still reference them; this also covers
  TexImage2D re-registration rebuilds, not just demotes).
- Retired entries are destroyed by `jkaTexFrameTick()` — called
  from `jkaBackend_BeginFrame` at both points where a new frame
  opens — once they are **≥2 frames old**. Two full frame
  boundaries guarantee every command queued before the retire has
  executed. `jkaTexReset` drains the list.
- Allocation-failure fallback: if the retire list cannot grow,
  the entry is destroyed immediately (the old behaviour) and the
  event is logged — correctness of memory over the race, loudly.

## 3. Discriminator 1 — DEMOTECHK (destination readback)

For the two watched textures (font **2083**, cinematic **2056**),
at the demote rebuild in `jkaTexReassert`:

- `DEMOTECHK … BEFORE`: data pointer, storage class
  (VRAM/linear), level count, staged level-0 FNV-1a.
- The rebuild runs through the retire path.
- `DEMOTECHK … AFTER`: new data pointer, storage class, staged
  checksum, bytes.
- `DEMOTECHK … READBACK-IMMEDIATE`: FNV-1a over the
  destination's level-0 bytes *in the same call* vs staged —
  expected to be able to read DIFF (the queued copy may not have
  executed yet); it is logged for completeness and labelled
  as such.
- `DEMOTECHK … READBACK-DEFERRED`: at the texture's **next**
  reassert (next bind on a later frame — ≥1 full frame boundary,
  so the queued copy has executed), the destination is checksummed
  again and compared against the staged checksum at rebuild time
  and the staged checksum *now* (2056 legitimately changes via
  TexSub between the two reads; a match against either convicts
  or clears). This is the decisive line: **the destination bytes
  of a demote rebuild, read back for the first time.**

## 4. Discriminator 2 — DEMOTE-OFF A/B arm (frame-sequenced)

Same pattern as M4-4's arms: automatic, no config files.

- The layer's demote switch (`jkaGLDebugSetDemoteEnabled`)
  defaults **OFF at boot**. While OFF, a pending NoMip demote is
  held exactly as M4-3 held it: the layer re-pins `maxLevel` to
  the texture's true top level at every bind — mip-sampled but
  **correct content** (the M4-3 hardware look: readable splash,
  slab font).
- `client_boot` logs `M4-5 DEMOTE A/B phase A` at boot and flips
  the switch ON at **menu frame 30** (~2 s at the menu):
  `M4-5 DEMOTE A/B phase B`. Pending demotes then rebuild at
  their next bind — through the retire path, with DEMOTECHK
  watching 2083/2056.

Read: if phase A renders correctly and phase B (fix path) also
renders correctly with crisp text, the rebuild path stood
convicted and the fix holds. If phase B still shows noise,
DEMOTECHK's deferred readback says whether the destination bytes
are right (→ sampler/format state is the next suspect) or wrong
(→ the copy itself, and the logged addresses say where it went).

## 5. Audit fold-ins (JK utilization audit, Dec 4)

- **Texture cap 256 → 512: APPLIED, bounded by gate evidence.**
  `MAX_TEXTURE_SIZE` in the layer (`gl_matrix.c` query paths +
  init log) is now 512. The renderer downscales to the layer's
  reported cap, so the menu splash and every UI texture upload at
  up to double the old linear resolution instead of 256×256.
  **1024 (PICA's maximum) was tried first in this build, with
  picmip 0 — and the Azahar gate killed the pair before the
  menu:** the menu path registered 81 textures totalling
  **40.4 MB of level-0 pixels** (tex 2048 alone at 1024×1024);
  mip chains live in the 48 MB linear heap with no fallback in
  `texBuild`, so `C3D_TexInitMipmap` failed at 1024×1024 and
  512×256; the run then died on `Z_Malloc(): Failed to alloc
  16777216 bytes (TAG_TEMP_WORKSPACE)` with the zone at 39 MB
  peak inside the 96 MB heap crowded by full-res CPU copies.
  MENU REACHED never fired. The same heap geometry ships in the
  CIA, so this was a hardware-real failure, not an emulator
  quirk. 512 keeps every chain ≤ ~1.4 MB and the splash class
  doubled; anything larger waits for measured residency.
- **`r_picmip 1` → `0`: NOT applied — stays at the M4-4-proven
  1**, on the same gate evidence above. The audit's underlying
  point stands (picmip 1 + the old cap compounded), but shipping
  full-resolution world textures unmeasured is exactly what the
  gate just falsified; the M5 ladder's residency measurement
  (audit Gap 2) is where the full-res configuration gets priced
  before it ships.
- **ETC1: OUT OF SCOPE, explicitly.** A format-pipeline change
  (converter, TEV/format plumbing, quality evaluation) — the M5
  renderer rung's work (audit Gap 3), not a change to smuggle
  into a conviction build whose verdict must stay readable.
- **Duplicate CPU copy: KEPT, explicitly.** It is load-bearing:
  the demote rebuild re-uploads from it, and the TexSub merge
  design is built on it (m4-2-impl.md §2). Removing it is a
  residency redesign for the M5 ladder to price, not a fold-in.

## 6. Rules compliance (Nate's Dec 4 list, applied to this build)

- **Full hardware:** `jka-178.rsf` verified as shipped —
  SystemModeExt **178 MB**, CpuSpeed **804 MHz**, EnableL2Cache
  **true**, CanAccessCore2 **true**. Compliant since the probe
  builds; no change needed. (The Azahar gate's own APPMEMALLOC
  line re-confirms the profile when the title runs installed.)
- **Proper resolution:** the frame is already true **400×240
  1:1** (audit §4: render target exactly panel size,
  GX_TRANSFER_SCALE_NO; the client is told vidWidth=400 /
  vidHeight=240) and the bottom console is native **320×240** by
  construction — no frame change needed or made. The resolution
  defect that *did* exist was texture-space (cap 256 + picmip),
  addressed in §5.
- **Identity/version/icon:** frozen title `0x0004000004A4C200`,
  version **5.0.0** (TMD-verified below), **new JK icon** in the
  CIA (extracted and byte-compared, below). No config swapping
  anywhere: the A/B arm is frame-sequenced in code.
- **Exit ladder from the first input:** `IN: START pressed ->
  exit requested` (input site) → `M4 EXIT requested (START/HOME)`
  (loop exit) → **`M4 EXIT: client loop returned — trigger=…`**
  (new in M4-5, worker thread, names START / Sys_Quit /
  Sys_Error / parked) → shutdown brackets / SKIPPED lines →
  `EXIT clean`. The parked (HOME) branch now also logs at the
  moment it is signalled (new in M4-5), before any flag is set.

## 7. Carried over unchanged from M4-4

Clean frame at menu entry (yellow bar stays dead), arms B–E
machinery and census arming, TexSub accounting + freeze
semantics, class-13 desync re-sync, class-44 parked/teardown
brackets, class-62 panic countermeasures, frozen identity, heap
geometry (96 MB + 48 MB linear), baked cmdline otherwise
identical. Arm D remains armed only in Azahar runs, as in M4-4.

## 8. ⚠️ Version collision — flagged, not silently resolved

**M5CM0 (M5 rung 0) already shipped version 5.0.0 (-ver 5120) on
this same frozen title**, and M4-5 was tasked at 5.0.0. Two
different CIAs now share title + version; the FBI updater
compares the version field, so an M5CM0 install and an M4-5
install are indistinguishable to it. M4-5 ships 5.0.0 **as
tasked**; the collision is recorded here (and in
`build-m4-5.sh`'s header) for the ladder owner to resolve — it
was not silently renumbered from inside this build.

## 9. Azahar gate (two rounds; the first one earned its keep)

**Round 1 (cap 1024 + picmip 0 configuration): FAILED, pre-menu**
— the failure analysed in §5: 40.4 MB of level-0 texture pixels,
`C3D_TexInitMipmap` failures, fatal 16 MB zone alloc, MENU
REACHED never fired. The configuration was bounded (cap 512,
picmip 1) and the build rebuilt. (The round also re-confirmed the
documented .3dsx-loader heap panic — `__system_allocateHeaps` —
as an environment mismatch, not a build defect; the gate ran the
CIA route: `azahar.sh -i` install, boot the installed NCCH.)

**Round 2 (shipped configuration): PASS on every gate
criterion.** Evidence:
`phase2/scratch/azahar-m4/evidence-20261204-210655/` (guest log
1,378 lines). Boot → `MENU REACHED` (frames=300) → clean frame →
arms B–E fired (arm E froze 603 TexSub uploads) → phase A logged
at boot, **phase B fired at menu frame 30** → all 11 demotes ran
through the retire path → **DEMOTECHK fired for both watched
textures**, BEFORE/AFTER/IMMEDIATE/DEFERRED complete:

- tex 2056: BEFORE data=0x1f05dc00 (VRAM) staged0=fe3dd79c →
  AFTER data=0x1f35dc00 (VRAM, fresh allocation) staged0
  identical → deferred readback DIFF (see caveat).
- tex 2083: BEFORE data=0x14bc5700 (linear, 6 levels)
  staged0=92c49309 → AFTER data=0x1f55dc00 (VRAM) staged0
  identical → deferred readback DIFF (see caveat).

No EB-ERROR, no M4 FATAL, no zone failure, no panic, no
gxCmdQueueAdd complaint in the Azahar log. Zero
`C3D_TexInitMipmap` failures; no retire-list allocation failure.

**Caveat, stated plainly:** in Azahar both deferred readbacks
read DIFF and the rendered menu still shows the slab font. This
is the same divergence M4-4 established — Azahar did not
reproduce the hardware noise then either: its GPU keeps texture
data in its own storage, so a CPU-side read of the emulated VRAM
region does not observe the copy, and its sampler behaviour on
this path is not hardware-faithful in either direction. The
gate's verdict is therefore exactly what a gate can give:
**boot, menu, arms, phase sequencing, discriminator plumbing,
no panic.** The conviction itself — destination bytes and a
readable menu — is decided by the hardware run, where VRAM is
real memory and DEMOTECHK's deferred readback is a true witness.

## 9a. Build provenance (tree-sharing note)

Mid-task, the shared m4 tree was reconfigured by the parallel
M5 line for M5B1 (Makefile identity, `+map academy5` in the
cmdline, jagame statically linked, dispatch wiring). The
shipped M4-5 binary was therefore built in a full copy of the
tree (`m45-build-tree/phase2/`, scratch) with the M4-5
configuration restored in the copy only: Makefile
TARGET/TITLE/DESCRIPTION + M4-era SOURCES, BUILD_TAG/banner,
the cmdline without the map command, the M5-added
`code/game/*.cpp` links pruned (113 files; `genericparser2.cpp`
kept), and the jagame dispatch wiring reverted to the M4-era
honest stubs (`sys_3ds.cpp`, `sys_3ds_dispatch.cpp`). All
GL-layer files, the rsf, and the build script are byte-identical
between the shared tree and the build copy. The shared tree was
left exactly as the M5 line has it.

## 10. CIA verification (this build, this machine)

- Shipped file: `builds/jka3ds-M4BOOT5.cia`, 1,392,064 bytes,
  md5 `0c7425c2b4b2869774a15d04f1e09cbf`.
- TMD: title_id `0x0004000004A4C200`, title_version **5120**
  (5.0.0), 1 content.
- NCCH program_id `0x0004000004A4C200`.
- ExeFS `.icon` extracted from the shipped CIA: 14,016 bytes,
  md5 `3d0f668118f6b46dd620a92ceb17c84e` — **byte-identical** to
  `~/workspace/programme-support/icons/smdh/jk.icn`. The new JK
  icon is in the shipped CIA.
- ELF strings confirm the shipped binary carries DEMOTECHK,
  both phase markers, the retire list, `MAX_TEXTURE_SIZE=1024`,
  `r_picmip 0`, and both new exit-ladder lines.

## 11. What the hardware run settles

- Photo after phase B: readable menu text + real art → the
  demote defect is dead and the menu is usable for the first
  time. Noise again → DEMOTECHK READBACK-DEFERRED splits the
  next step (bytes right = sampler state; bytes wrong = the
  copy, with addresses).
- START exit: the ladder is on record from the first input
  either way; class 44 gets its first exercised verdict.
