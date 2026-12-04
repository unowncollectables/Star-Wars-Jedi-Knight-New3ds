# Night-shift floor pre-hunt — who could disturb tex 2097's C3D_Tex struct or its memory between upload and draw

Source audit only (no code changed). Scope: `phase2/gl-layer/`,
`phase2/m2/` (harness + rd-vanilla), and the stock OpenJK tree at
`~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK`.
Method: exhaustive greps for `C3D_Tex*` API calls, direct struct-field
assignments (`->data/->param/->fmt/->size/->dim/->border/->maxLevel/
->minLevel/->lodBias =`), `qglTexImage2D/qglTexSubImage2D/
qglDeleteTextures` call sites, and every `memcpy/memset/memmove` in
the load/draw path, each followed to its destination-size computation.
The Build 15 elimination chain in `m3-floorhunt-build15.md` (bytes,
allocation spans, texcoords, upload mechanics) is taken as proven and
not re-derived.

## 0. Two corrections to the hunt's framing (they constrain everything below)

1. **`sizeof(C3D_Tex)` is 24 bytes, not 32** — installed header
   `/opt/devkitpro/libctru/include/c3d/texture.h:9-42`: `data` @0;
   a single word @4 packing `fmt:4` + **`size:28` (a 28-bit
   bitfield)**; `dim` (height/width u16 pair) @8; `param` @12;
   `border` @16; `lodParam` (lodBias u16 / maxLevel u8 / minLevel u8)
   @20. `malloc(24)` rounds up in the allocator, but the struct's
   last live byte is @23. Consequences: a single aligned 4-byte
   overwrite at struct+4 hits fmt and size together; FLOORLOG's
   `size(struct)` reads the 28-bit field, so a "size" disturbance
   and an "fmt" disturbance are the same word.
2. **The struct and the pixels live in different heaps.** The
   `C3D_Tex` struct, all layer staging buffers, `cpuCopy`s, and every
   engine `RiMalloc` block are in the normal **malloc heap**. The
   mipmapped textures' image data (2097/2098 included — the
   `0x146ca900…` addresses in the logs) and the layer's vertex buffer
   are in libctru's **linear heap**. No single overflow reaches both:
   mechanism (A) struct-disturbed requires a malloc-heap writer or a
   layer/renderer API call; mechanism (B) memory-stomped requires a
   linear-heap writer (TexLoadImage addressing, a linearAlloc
   neighbour, or GPU/DMA — the last is outside this audit's trees).

Also: the layer's own per-texture records (`JkaTex`) are **not**
malloc'd per texture — they are slots in the static BSS array
`jkaTexTable[4096]` (`gl-layer/src/gl_texture.c:91`), so heap
corruption cannot move a record; it can only corrupt the malloc'd
`C3D_Tex` a record points to.

## (a) Every write path that touches a C3D_Tex after (or during) upload

Grep-verified complete for the three trees. OpenJK's stock renderer
contains **zero** `C3D_Tex` references — it reaches the struct only
through qgl → the layer. (`m2/rd-vanilla/tr_image.cpp`,
`tr_draw.cpp`, `tr_shadows.cpp` are byte-identical to OpenJK's;
`tr_backend.cpp`/`tr_init.cpp` differ only in retargeting.)

| # | Path | Evidence | When it can fire |
|---|------|----------|------------------|
| A1 | `texBuild` — the **only** `C3D_TexInit*` site. Deletes the previous texture (`C3D_TexDelete` + `free(struct)`), `malloc`s a fresh struct, `C3D_TexInitMipmap` / `TexInitVRAM`→`TexInit`, per-level `C3D_TexLoadImage`, `C3D_TexFlush`, `texApplyParams` | `gl_texture.c:497-565` (delete :506, malloc :507, init :512/:516-517, load :550, flush :562) | Initial build and every rebuild below |
| A2 | **Level-0 re-upload = full rebuild** via A1. Renderer callers: `Upload32` L0 (`tr_image.cpp:704`); `Draw_StretchRaw` (`tr_draw.cpp:80`); `RE_UploadCinematic` (`tr_draw.cpp:151`). (`RB_CaptureScreenImage`'s TexImage at `tr_shadows.cpp:543` is inside a `/* */` comment — dead.) | `gl_texture.c:607` (`jkaGLTexImage2D` level 0 falls through to `texBuild`) | Upload32: registration only in this harness. StretchRaw/UploadCinematic need cinematic/2D-raw draws — not in the world-render loop. For 2097 the log already proves exactly one creation line, so A2 never re-fired for the floor |
| A3 | **Caller mip-level upload into a live chain** — `C3D_TexLoadImage` + `C3D_TexFlush` on the existing struct; also overwrites the layer's `lvlFnv/lvlBytes` record for that level | `gl_texture.c:620-686` (load :679, flush :682) | `Upload32`'s chain loop (`tr_image.cpp:713-727`) right after L0. Levels `> tex->maxLevel` are dropped first (:649-655, the Build 12 fix — verified present in Build 15 source) |
| A4 | **Promote-to-mipmap rebuild**: `TexParameteri(GL_TEXTURE_MIN_FILTER)` to a mipmap filter on a live non-mipmapped texture → full `texBuild(t,1)` (A1: delete + realloc + re-upload) | `gl_texture.c:749-785`, promote at :773-777 | Only if a non-mipmap min filter was set on that texture *before* the mipmap one. For 2097: `R_CreateImage` binds and uploads with the layer default min filter (`GL_NEAREST_MIPMAP_LINEAR`, set at slot creation `gl_texture.c:108`), so it is built mipmapped at L0 and A4 never fires. The post-upload `TexParameterf` MIN/MAG calls (`tr_image.cpp:745-746`) go to A5 instead |
| A5 | `texApplyParams` — writes the `param` word via `C3D_TexSetWrap/SetFilter/SetFilterMipmap` (citro3d inlines that mask-and-OR only their own bitfields, `texture.h:152-168`) and **`tex->border = 0`** | `gl_texture.c:465-491` (border :490) | From texBuild, from **every** wrap/filter `TexParameter*` (so: after every `Upload32`, and `R_CreateImage`'s WRAP_S/T calls), and from the Build 15 re-assert. This is the highest-frequency post-upload struct writer in the run — but every value it writes comes from the layer's own `JkaTex` record, so it can only *restore or replicate* record values, never invent new ones |
| A6 | `jkaTexReassert` (Build 15 itself) — rewrites data/fmt/size/dim/maxLevel/minLevel/lodBias + A5 | `gl_texture.c:202-221`; called from `emitState` before the only `C3D_TexBind` (`gl_core.c:640-647`) | Every emit. Note two limits: (i) `size` is assigned through the 28-bit bitfield — 2097's 262144 fits trivially; (ii) it does **not** rewrite `param`'s type bits (`param>>28`) or any param bits outside the wrap/filter masks — a disturbance there survives the re-assert (see Suspects) |
| A7 | `jkaGLDeleteTextures` — `C3D_TexDelete` + `free(struct)` + `memset` of the `JkaTex` slot | `gl_texture.c:800-822` | Renderer-driven only: purge paths in (b). Also unbinds the name from all units first (:809-810) |
| A8 | `jkaTexReset` — A7 for every texture | `gl_texture.c:125-147` | Only `jkaGL_PlatformInit`/`PlatformShutdown` (`gl_core.c`) — outside the render run |
| A9 | `C3D_TexGenerateMipmap` | — | **No callers anywhere** in the three trees |
| A10 | `TexSubImage2D` / `CopyTexImage2D` / `CopyTexSubImage2D` | Layer: logged no-op stubs, `gl_stubs.c:95-125`. Renderer call sites exist (`tr_backend.cpp:1430,1448,1466,1914,1933`; `tr_draw.cpp:109,161`) | They write **nothing** — no struct field, no pixel. Exonerated as disturbance paths |

**Error paths inside A1/A3 (audited, no wild writes):** TexInit
failure frees the *new* struct and leaves `t->c3dTex = NULL`
(`gl_texture.c:512-518`); the promote caller ignores texBuild's
return, so `hasImage` can stay 1 with a NULL struct — but
`jkaTexBoundC3D` then returns NULL and the unit is treated as
untextured, never dereferenced. A staging-malloc failure mid-chain
(:538-540) breaks the loop with a partial chain and `hasImage = 1` —
a content hazard, not a struct hazard, and it logs.

## (b) Allocator hazards — the 2108==2048 reuse, and who else could be a victim

**Mechanism (as established by m3-noise2-lane-a.md §(a), confirmed
consistent with the source):** for non-VRAM textures,
`C3D_TexInitWithParams` allocates the image block from libctru's
linear allocator and `C3D_TexDelete` returns it; the allocator is a
first-fit free-list, so the next linear allocation of ≤ that size
reuses the block exactly. 2048's 0x55500-byte block was freed and
2108 (first post-LoadWorld texture) landed on it byte-exact.

**Which free created it — the in-run candidates, in harness order**
(`m2/source/main.cpp`): BeginRegistration (builtins + registration
textures, names from 2048) → `LoadWorld` (:375) →
`RegisterMedia_LevelLoadEnd` (:379) → `EndRegistration` →
`G2Chars_Create` (:397 — the model/skin textures, i.e. the
2108+ set of m3-ladder-mining.md:236). The frees that can occur in
that window:

- **B1 — the LevelLoadEnd image purge (prime candidate).**
  `RE_RegisterMedia_LevelLoadEnd` (`tr_model.cpp:427-443`) →
  `RE_RegisterImages_LevelLoadEnd` (`tr_image.cpp:889-927`) deletes
  every image whose name doesn't start with `*` and whose
  `iLastLevelUsedOn !=` current level — registration-era images not
  touched during LoadWorld — each via `R_Images_DeleteImageContents`
  → `qglDeleteTextures` (`tr_image.cpp:786-795`) → A7 → linear block
  freed. It sits exactly between the two allocations the alias
  joins, and it is the only *mass* free in the window.
- **B2 — a texBuild rebuild of the victim itself** (A2/A4 on the
  victim's name): frees the old block, and if the victim's new block
  is allocated *smaller or elsewhere*, the old block is next in line
  for 2108. This is the more consistent route **if** the victim is
  `*default` (lane A's identification from the log): `*`-named
  images are explicitly exempt from B1 (`tr_image.cpp:897`), and
  `R_Images_DeleteLightMaps` (`tr_model.cpp:384,397`) — the other
  purge — is gated on `eForceReload_BSP/ALL` while the harness
  passes `eForceReload_NOTHING` (`main.cpp:372`), so it is not live.
  One attribution remains open: which of B1/B2 freed the specific
  block. The mechanism class is proven either way; the victim set is
  "any texture deleted or rebuilt in that window," and per the span
  analysis 2097 is not in it (unique block, contiguous with
  2096/2098/2099, no overlap).
- `jkaTexReset` (A8) frees everything but only at shutdown.

**Could a *live* struct or record be a reuse victim?**

- **Linear blocks:** safe by construction *within the layer* — the
  same call that frees a block also drops/replaces every pointer to
  it (texBuild refreshes `dataPtr` at `gl_texture.c:521`;
  DeleteTextures zeroes the slot at :820). The renderer holds only
  tex *names* (`image_t.texnum`), never image pointers. **One
  exception, in gl_core:** the emitted-bind cache is keyed by name —
  `jkaEmittedTex[]` (`gl_core.c`, with the hazard spelled out in the
  comment above `jkaBackend_Submit`). If a texture were deleted and
  rebuilt under the same name between draws with no other
  `JkaState` change, `emitState` would be skipped and the GPU would
  keep the *previous* bind's register block — the freed block's
  physaddr, by then possibly reused by another texture. That path
  needs a mid-frame rebuild; in this harness all uploads happen at
  registration, and 2097 is never rebuilt, so it is a **latent**
  hazard, not a floor suspect. (It also cannot explain a Build 15
  log in which a FLOORLOG *post* line exists for 2097: the post
  print only runs inside the emit wrapper, i.e. after an emit
  actually happened with re-asserted values.)
- **Malloc'd structs:** texBuild frees the old struct then mallocs
  the new one (`gl_texture.c:506-508`); the allocator may hand back
  the same 24-byte block — harmless, `JkaTex.c3dTex` is overwritten
  before any use and no other owner of the pointer exists in any
  tree.
- **`texFind` open-addressing deletion break (checked, exonerated
  for the watched pair):** A7 memsets the `JkaTex` slot
  (`gl_texture.c:820`), which in open addressing orphans any name
  whose probe chain passed through that slot. Computed
  `texHash(name) = (name*2654435761u)>>20` start slots for all names
  2048–2139: **no two share a start slot**, and no `GenTextures`
  name in 1–511 collides with any of them; 2097 → slot 70, 2098 →
  slot 2602. Every live texture's probe chain is length 1, so no
  deletion in the run can orphan 2097/2098. (Latent bug for larger
  name sets; not this floor.)
- **Harness allocator:** `RiMalloc` is plain `memalign` + optional
  memset with bookkeeping in a `std::unordered_map`
  (`m2/source/ri.cpp:88-105`); `RiZFree` `free()`s even pointers it
  doesn't recognise (:107-122) — a renderer double/wrong free would
  corrupt the malloc heap the structs live in, but there is no
  evidence of either in the run. Listed for completeness; lowest
  rank.

## (c) Bulk memcpy/memset in the load/draw path — destination-size audit

| # | Site | Destination & size derivation | Verdict |
|---|------|-------------------------------|---------|
| C1 | `C3D_TexLoadImage` (citro3d) — the **only** writer into linear texture memory | Dest = `data + C3D_TexCalcTotalSize(tex->size, level-1)`, count = `C3D_TexCalcLevelSize(tex->size, level)` (`texture.h:135-145`) — **both derived from the struct's `size` field, not from the caller's byte count** | Correct by construction when the struct is right (already in the Build 15 chain). Two corollaries: a disturbed `size` *before* an upload would misplace that upload (all 2097 uploads precede any draw; FLOORLOG reads size back at bind); and the layer's caller-level path stages exactly `width*height*bpp` bytes (`gl_texture.c:672`) while citro3d copies `size>>(2*level)` bytes from it — the counts agree iff the caller's level dims halve both axes from L0, which the A3 maxLevel drop (:649) plus `C3D_TexCalcMaxLevel`'s min-axis formula (`texture.h:69-72`) guarantee for every level that survives (the chain stops at the 8×8 min-axis floor; deeper caller levels are dropped, and `R_CreateImage` fatals on NPOT so the layer's POT-padding never diverges from renderer dims). **Closed, including for rectangular chains** |
| C2 | `texBuild` staging: `malloc(lw*lh*bpp)` stage, `swizzleLevel` writes within it, `memcpy` fallback for sub-tile levels | `gl_texture.c:541-550`, swizzle :401-414 (tile ptr arithmetic bounded by w,h multiples of 8) | Closed for 2097 (square 256² chain, counts match C1 exactly at every level) |
| C3 | `drawChunks` vertex-buffer copy | Dest = `jkaVBuf`, `linearAlloc(65536 * 44)` (`gl_core.c:293`); count = `chunk * sizeof(JkaVertex)` with `chunk` clamped to `JKA_VBUF_VERTS` (`gl_core.c:865-873`) | The vertex buffer is a **linear-heap neighbour of the texture chains**, so this was the prime (B) candidate — **exonerated as written**: the clamp is exact. (The missing inter-chunk fence, LOG_ONCE at :870, is a GPU/CPU race on the vertex buffer only; it cannot write texture memory) |
| C4 | gl_draw fetch/convert: `fetchVertexFast`/`fetchComp` reads; writes into `jkaAcc`/`jkaConv` | Writes bounded by `accReserve`/`convReserve` exact sizing (`gl_draw.c:82-96, 282-290`); reads use renderer-supplied indices/pointers unchecked (`gl_draw.c:124-141, 249-267`) | Read overruns possible in principle; **no write destination beyond the reserved accumulator** (malloc heap). Cannot stomp texture pixels; cannot overflow into structs as written |
| C5 | `jkaGLReadPixels` stub memset | Dest = caller buffer, count = `width*height*bpp` from caller args (`gl_stubs.c:75`) | Only in-tree caller with a computed buffer is `RE_InitDissolve` (`tr_draw.cpp:786-789`, allocates ≥ the count) — and dissolve is **disabled in this harness** (`gbAllowScreenDissolve = qfalse`: `main.cpp` passes `qfalse` to LevelLoadBegin; gate at `tr_model.cpp:435`). Not live |
| C6 | BSP lump copies | `tr_bsp.cpp:328, 1194, 1230` — dest = `RiMalloc`'d world structs sized from the same lump `filelen` | Malloc-heap domain (struct side), fixed retail input, repeatable loads. No evidence; lowest rank |
| C7 | `R_MipMap`/`R_MipMap2`, Upload32 picmip loop | In-place on the `RiMalloc`'d pic buffer; copy-back count `outWidth*outHeight*4` ≤ allocation (`tr_image.cpp:415-456`) | Closed |
| C8 | Tess/Ghoul2 memsets & memcpys | `tr_shade.cpp:1433-1465, 1672-1717`; `tr_ghoul2.cpp:2935-2937` — dest = static `tess` arrays, counts from `tess.numVertexes` | Static/malloc domain, not the linear heap; destinations are not texture memory or structs. Destination class only — not line-audited beyond that |
| C9 | Harness copies | `pk3fs` inflate/fread bounded by `uncompSize` (`m2/source/pk3fs.cpp:136-162`); `ExtractVis` malloc+copy of `len-8` (`main.cpp:244-245`); `RiFSRead` clamps to available (`ri.cpp:355-361`) | Closed |

**Net for (c): no in-tree bulk copy was found whose destination
arithmetic can reach the linear texture heap or a malloc'd struct.**
The only linear-heap writers in the whole programme are
TexLoadImage (C1) and the clamped vertex-buffer copy (C3).

## Ranked suspects, keyed to the Build 15 decision table

**If the floor is CLEAN (mechanism A convicted retroactively):**

1. **S-A1 — `param`-word disturbance via A5's own callers.** The
   only post-upload struct writes that actually occur in this run
   are texApplyParams' param/border writes, driven by the renderer's
   post-upload `TexParameterf` sequence (`tr_image.cpp:745-758`,
   then WRAP_S/T in `R_CreateImage`). They write record values, so a
   conviction here means the *record* and the struct disagreed —
   i.e. something wrote the struct between texBuild and the first
   param call, or between the last param call and the draw. The
   pre-FLOORLOG line names the field; if the named field is
   data/size/dim, **no in-tree writer exists** (see S-A3).
2. **S-A2 — a param bit outside the re-assert's masks** (type bits
   `param>>28`, reserved bits): survives the re-assert, so if the
   floor is clean this is *not* it — but if pre **and** post both
   show `type != 0` (GPU_TEX_2D) in the raw param, this becomes the
   surviving struct suspect for Build 16.
3. **S-A3 — malloc-heap corruption with no in-tree author.** Every
   malloc-domain bulk write audited (C4, C6, C8) is bounded as
   written. A pre-FLOORLOG data/size/dim diff would therefore point
   outside these trees (citro3d/libctru internals, the worker-thread
   stack, or the G2/model loaders not line-audited here) — the
   re-assert stays as the permanent guard regardless.

**If TEXLIVE shows a DIFF (mechanism B):**

1. **S-B1 — below-the-layer linear writer.** This audit found **no**
   in-tree linear-heap writer capable of stomping 2097's chain: C1
   is struct-derived and correct, C3 is clamped, A10 writes nothing,
   and the Build 12 beyond-chain guard (A3) is present in the Build
   15 source. A TEXLIVE DIFF therefore indicts citro3d-internal
   linear allocations (command buffer / render target / GX DMA) or
   GPU-side writes — i.e. it moves the hunt below the layer, to the
   watchpoint/guard-page lane the decision table already names.
2. **S-B2 — cross-texture TexLoadImage** (a different texture's
   upload landing in 2097's chain) would require a texnum/bound-name
   mixup; the layer addresses strictly by the bound name and
   `Upload32` always binds its own image first (`GL_Bind` in
   `R_CreateImage`). No path found; keep only if the DIFF pattern
   matches another texture's level bytes.

**If TEXLIVE all MATCH and FLOORLOG pre == post == record (both clean):**

- This audit **supports** the decision table's third row (fault
  below the layer: citro3d emission / GPU state outside the texture
  block). The one layer-side residue — the name-keyed stale bind in
  (b) — is *refuted by the log itself* for any draw that produced a
  FLOORLOG post line, since that print runs only after an emit with
  re-asserted values. Remaining in-layer blind spot to carry
  forward: FLOORLOG decodes `param` but never diffs it against a
  recorded param word, so a param-only disturbance is attributable
  only by eyeballing pre vs post raw values (S-A2).

## Bottom line for the coordinator

No new in-tree suspect was found that the Build 15 instrumentation
doesn't already decide. The complete post-upload write surface is
A1–A8 (all in `gl_texture.c`, all record-driven); the 2108==2048
reuse is explained by the LevelLoadEnd purge (B1) or a victim
rebuild (B2), with 2097 provably outside the victim set; the
texFind deletion-break and the caller-level size-mismatch are both
**closed by computation/guard** for 2097/2098; and no bulk copy in
the load/draw path can reach either heap's texture objects as
written. Whatever Nate's Build 15 log shows, the author of the
disturbance is most likely *outside* the audited trees — which is
exactly what the FLOORLOG/TEXLIVE pair is positioned to prove.


---

## ADDENDUM (follow-up re-check, same night) — S-A1 + stale-bind vs the actual Build 15 log, and ELF provenance

### Which Build 15 log exists in the workspace — and which does not

**Nate's Build 15 hardware log is NOT in the workspace.** An
exhaustive filename search of all of `~/workspace` for `*build15*`
returns exactly one JK log:
`phase2/scratch/azahar-run/user/sdmc/jka/build15.log` (159,118
bytes, 1,794 lines, Dec 4 08:14) — and that is an **Azahar emulator
run's** virtual-SD log, not hardware. The hardware log the test card
asks Nate to send (`sdmc:/jka/build15.log` from his card,
`builds/test-card-build15.md`) has not arrived here. Everything
below is therefore the **emulator verdict**: it refutes the two
suspects *in Azahar*; a hardware-only disturbance (real GPU/DMA
timing, real linear-heap neighbours) would not necessarily appear
in it, so S-A1/stale-bind are **not** closed for hardware until
Nate's log lands.

### What the Azahar log actually shows (all numbers from the file)

- **FLOORLOG: 56 lines = 14 pre + 14 post for tex 2097, and 14 pre
  + 14 post for tex 2098.** A pre/post pair printed for **both**
  watched textures in **every ladder phase** — P-A (lightmap-only),
  P-B (diffuse-only), P-C (stock multitexture), P-D (tc-swapped) —
  across repeated 32 s ladder cycles (pairs follow each `LADDER …
  begin` line, e.g. log lines 1216/1224 after P-A at :1187, 1504/1512
  after P-C at :1500, 1531/1539 after P-D at :1527, and on through
  the P-B begin at :1677).
- **Every print is pre == post == record, for both textures, all
  fields:** `DATA-MATCH` (2097 data `0x146ca900`, 2098 data
  `0x1471fe00`, struct == record), `size(struct)=262144 ==
  size(record)`, `dim 256x256 == 256x256`, `fmt=0`,
  `border=0x00000000`, `lodBias=0`, `maxLevel=5`, `minLevel=0`.
- **TEXLIVE: 168 lines, zero DIFF.** All levels L0–L5 MATCH against
  the upload record for both textures at all 14 samplings
  (`grep -c DIFF` over all FLOORLOG+TEXLIVE lines = 0).

### Re-check of S-A1 (param-word disturbance via texApplyParams' callers) — REFUTED in-emulator

`param` is **constant `0x01002206` in all 28 prints for 2097**
(REPEAT/REPEAT, mag=1, min=1, mip=1) and identical pre vs post, and
the same value appears for 2098. If a post-upload `TexParameterf`
sequence (the S-A1 mechanism) had written a wrong param word, the
pre print would show it and the post print (after the re-assert's
texApplyParams) would differ. Neither happens, in any phase. S-A1
is dead in Azahar. The related S-A2 blind spot is also covered by
this log: **`type=0` (GPU_TEX_2D) in every pre and every post
print** — the param bits the re-assert does not rewrite were never
disturbed in this run.

### Re-check of the name-keyed stale-bind residue — REFUTED in-emulator

The residue predicted: a same-name rebuild between draws skips
`emitState`, so the GPU keeps a stale register block while the
struct reads clean — which would manifest as **pre prints with no
corresponding post prints** (the post print only runs inside the
emit wrapper). The log shows the opposite: **post prints exist for
both 2097 and 2098 in every armed phase** (14 post each, matching
the 14 pre each 1:1). Every watched draw in this run was preceded
by a real emit with re-asserted values. The stale-bind path did not
bite in Azahar — consistent with the audit's reasoning (no mid-frame
rebuilds in this harness), now confirmed by the log's own counts
rather than argued.

### ELF provenance — the shipped Build 15 binary does contain the fix candidate

Verified directly against the binaries on disk:

- `phase2/dist/BUILD15-M3FLOOR-178.elf` and
  `phase2/m2/jka3ds_build15.elf` — **both 14,172,316 bytes, both
  timestamped Dec 4 07:35** (same build output, two locations).
- `strings` on the ELF finds the **FLOORLOG and TEXLIVE format
  strings** verbatim (`jkaGL FLOORLOG %s unit%d tex=%u …`,
  `jkaGL TEXLIVE tex=%u L%d live=%08x recorded=%08x …`, plus the
  L0-via-structptr variant) and the **symbols `jkaTexReassert`,
  `jkaTexFloorLog`, `jkaGLDebugArmFloorLog`, `floorLogCheck`,
  `jkaFloorLogArm/PreDone/PostDone`** — the re-assert and the
  readback are compiled into the shipped binary, not just present
  in source.
- The installable artefacts in `builds/` carry the same build
  timestamp (Dec 4 07:35): `jka3ds-BUILD15-M3FLOOR-178.cia`
  (866,240 bytes) and `jka3ds-BUILD15-M3FLOOR-178.3dsx`
  (1,331,936 bytes) — i.e. the CIA the test card ships is this
  ELF's generation.

### Updated bottom line

In the only Build 15 log available (Azahar), the decision table
lands on its **third row**: struct clean, memory clean, bind
provably re-emitted with re-asserted values, in all four ladder
phases — so *in-emulator* the fault, if the floor is even static
there, sits below `C3D_TexBind`. **For hardware this remains
undecided**: Nate's `build15.log` is not in the workspace, and the
two suspects re-checked here (S-A1, stale-bind) are refuted only
for the emulator run. When the hardware log arrives, the same three
counts settle it in minutes: pre/post pair counts per texture,
any `DIFF` token, and whether `param`/`type` ever move.
