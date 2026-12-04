# M3 floor hunt — Build 15: the last two readbacks + bind-time re-assert

Build 14's verdict (Nate's photo + build14.log): corridor walls render
with correct, detailed wood-panel textures; the floor (tex 2097 =
textures/rift/floor1b) is still full static. FLOORDIAG forced tex
2097's min filter to LINEAR (non-mipmap) for the whole run and the
floor did not change ⇒ **LOD/mip path exonerated**. This doc records
the Build 15 elimination chain, the two mechanisms that were still
unread, and how Build 15's log decides Build 16.

## The elimination chain (all proven, not argued)

| Link | Evidence |
|---|---|
| Texture bytes at upload | TEXSUM on device == host for conv + staged0 + caller L1–L5 (build14.log lines 365–384). Host recovery of every level through the layer code: 100.00% (m3-noise2-lane-a.md). |
| Allocation | Full-log span analysis: 2097 = [0x146ca900, 0x1471fe00), exactly one 256² RGBA8 6-level chain (0x55500), contiguous with 2096/2098/2099, no overlaps. The only overlap in the set is the known 2108==2048 freed-block reuse (victim: *default, not the floor). |
| Creation history | Exactly one creation line for 2097; no promote/rebuild anywhere in the log (forensics lane, Build 15 prep). |
| Texcoords at the GPU | **STATELOG's tc ranges are computed from the submitted JkaVertex array itself** (gl_core.c stateLogSubmit iterates `verts[i].tc[u]`), i.e. AFTER the layer's fetch — fast path and generic path both. The floor batch's fetched tc0 = s [−1.0156, 2.9141], t [−1.0000, 2.5000] == BSP face 0's authored st exactly. The fetch path (brief hypothesis 3) is exonerated by the log's own numbers, not by inspection. The brief's premise that "the walls' coords are in-range" is also factually wrong (296 of 316 temple wall faces have out-of-range st and render correctly), so out-of-range coords per se were never a viable discriminator. |
| Vertex submission | drawChunks memcpy's the JkaVertex array into the linear vertex buffer; BufInfo permutation 0x3210 over loaders pos3/col4/tc2/tc2 == JkaVertex layout (44 B). Walls + Ghoul2 characters traverse the identical path correctly. |
| Shader | vshader.pica is a pure passthrough (MVP on CPU, colour + both texcoords mov'd untouched). |
| Upload mechanics | C3D_TexLoadImage for linear textures is a plain memcpy of the level's byte size to data + C3D_TexCalcTotalSize(size, level−1) (citro3d disassembly) — destination/size correct by construction. |

## The two things no build had ever read back

citro3d's `C3Di_SetTex` (libcitro3d.a disassembly) builds the
texture-unit register block for a draw **entirely from the C3D_Tex
struct**: { border, dim, param, type(param>>28), physaddr(data)>>3 }
plus the fmt nibble. TEXSUM checksummed the layer's *staging
buffers*, never the struct and never the texture memory after
upload. So two mechanisms survived every previous build:

- **(A) Struct fields wrong at draw time** — data pointer, dim,
  size, or param (wrap/filter) disturbed after upload (the struct
  is a 32-byte malloc'd heap object; the 2108==2048 alias proved
  allocator reuse is live in this codebase). A wrong dim/data
  produces exactly the observed symptom: correct average texcoords,
  per-pixel garbage addressing, one texture affected.
- **(B) Memory contents wrong at draw time** — the uploaded bytes
  overwritten between upload and draw (a stomper writing into the
  linear heap). TEXLIVE-visible.

## What Build 15 ships

1. **Bind-time re-assert (the fix candidate)** — `jkaTexReassert()`
   (gl_texture.c), called from emitState for both units immediately
   before `C3D_TexBind`: rewrites the C3D_Tex's data, fmt, size,
   dim, maxLevel/minLevel/lodBias, and (via texApplyParams) the
   wrap/filter param word + border, all from the layer's own
   JkaTex records (dataPtr + per-level records captured at upload).
   If (A) is the mechanism, the floor is fixed this run and the
   FLOORLOG pre/post pair shows which field was wrong.
2. **FLOORLOG** — at every ladder phase (armed with STATELOG), the
   first submissions binding tex 2097 (floor) or tex 2098 (walls,
   the known-good control) dump the full struct: data struct-vs-
   record, fmt, size struct-vs-record, dim struct-vs-record, param
   raw + decoded wrapS/wrapT/mag/min/mip/type, border, lodBias,
   maxLevel, minLevel — **pre** (as found at submit) and **post**
   (after the emit's re-assert).
3. **TEXLIVE** — on the pre print, FNV-1a checksums of every level
   read back in place from the recorded base pointer vs the upload
   record (plus L0 via the struct's own pointer if it differs).
   Decides (B) in the same log.
4. **FLOORDIAG removed** — experiment concluded; 2097 is back to
   its stock mipmap configuration so the fix is tested honestly.
5. **Load progress bar** (Nate's Dec 4 ask, all ports): the
   harness draws a stage bar through the GL layer at RunBuild's
   real stage boundaries (16/24/32/40/48/88/94/100%; LoadWorld is
   the 48→88 long pole), LOADSTAGE lines in the log. Also noted:
   Nate's companion rule (no manual config-file swapping for
   level/content selection) — the JK harness already complies
   (academy5 is compiled in; there is no config file).

## Reading Nate's Build 15 log (Build 16 decision table)

- **Floor clean** → (A) convicted retroactively; the pre FLOORLOG
  line for 2097 names the disturbed field. Keep the re-assert
  (it's cheap and makes bind state authoritative); close the hunt.
- **Floor static + any TEXLIVE DIFF** → (B): a stomper writes the
  floor's memory after upload. Next lane: identify the writer
  (watchpoint-class instrumentation / guard pages around the
  chain, or relocate world textures to a dedicated arena).
- **Floor static + TEXLIVE all MATCH + FLOORLOG pre == post ==
  record values for both textures** → the struct and memory are
  both right at draw time; the fault is below the layer (citro3d
  emission / GPU state outside the texture block — e.g. the
  texture-unit enable/addressing registers citro3d does not emit
  per-bind). Next lane: register-level capture or a minimal
  two-texture repro outside the engine.
- **2050 residual** — tex 2050 (8×8, levels=1, bound on unit1 in
  P-B; almost certainly *whiteImage) has never had its CONTENT
  checksummed (below the TEXSUM size gate). A non-white 2050 would
  tint/modulate, not produce static, so it is not a floor suspect;
  it stays on the record only in case the P-B attribution is ever
  revisited.
