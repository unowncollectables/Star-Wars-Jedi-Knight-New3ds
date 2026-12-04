# Build 4 (Spike A smoke) crash — analysis, Dec 3, 2026

Nate's result: `build4.log` complete through GL init and every
CAPABILITY line, then nothing — no SCENE line, no FRAME line.
`crash_dump_00000019.dmp` (748 B, process "Jedi Kni...") received.
**Verdict: the layer's texture upload CPU-wrote into a VRAM texture.
VRAM is mapped read-only for the CPU by our own CIA RSF. First store
faulted. Fixed in the layer (Build 5); the RSF is not changed.**

## What the dump says (parsed + symbolicated against jka3ds_build4.elf)

Luma3DS exception dump v1.3 (0x00010003), ARM11. Register dump
(r0–r12, sp, lr, pc, cpsr, dfsr, ifsr, far, fpexc, fpscr):

- **Exception: data abort.** DFSR = 0x0000080D → fault status 0xD =
  **permission fault, section**, WnR bit set = **write**.
- **FAR (fault address) = 0x1F05DC00** — inside the VRAM range
  (OS_VRAM_VADDR 0x1F000000, 6 MB).
- **PC = 0x00114FC8 = `memcpy` + 0xA4** — the instruction is
  `str r4, [ip, #4]!` in newlib memcpy's word-tail loop (the code dump
  in the .dmp ends exactly on this instruction). LR and r12 hold
  memcpy's internal src/dst cursors (0x080109C4 heap / 0x1F05DBFC),
  which is how the register picture reconciles: this memcpy was
  copying **from heap 0x080109C0 to VRAM 0x1F05DC00**.
- **Return address on the stack: 0x00103F00 = `swizzleLevel` + 0x108**
  (gl_texture.c) — the instruction before it (0x00103EFC) is the
  per-pixel `bl memcpy` inside swizzleLevel's tile loop, with
  r0 = image-pointer + Morton offset, r2 = bpp.
- **The word being stored, r4 = 0xFF5A0000**, is texture **B**'s
  background pixel (cross texture: RGBA (0, 0, 90, 255) little-endian).
  Texture A's checker pixels would be 0xFF28C8EB / 0xFFA03C1E. So the
  crash is in texture B's upload, not A's.
- **Address math:** 0x1F05DC00 − 0x1F000000 = 0x5DC00 = 384,000 =
  400 × 240 × 4 — exactly the top-screen RGBA8 render target created
  by `C3D_RenderTargetCreate` in `jkaBackend_Init`. Texture B's
  vramAlloc landed immediately after it, and the faulting memcpy's
  destination argument is exactly 0x1F05DC00: **the very first swizzle
  store into texture B's image memory** (tile (0,0), Morton offset 0).

## Why it faulted — three independent confirmations

1. **Our own RSF forbids it.** `phase2/smoke/jka-178.rsf` carries the
   stock mapping `MemoryMapping: 1f000000-1f5fffff:r` — VRAM is mapped
   **read-only** into the process. A CPU store to VRAM is a permission
   fault by construction. (The GPU and the GX DMA engine are not
   bound by the CPU's mapping; only CPU loads/stores are.)
2. **citro3d knows and routes around it.** Disassembly of
   `C3D_TexLoadImage` (libcitro3d): it tests whether the destination
   image pointer lies in [0x1F000000, 0x1F600000); if not, it tail-calls
   memcpy; if yes, it performs a **synchronous GX texture copy**
   (`C3D_SyncTextureCopy`) instead. `C3D_TexFlush` likewise returns
   immediately for VRAM-resident textures. CPU-writing VRAM texture
   memory is simply not the citro3d way.
3. **The control case ran in the same scene_init.** Texture A
   (mipmapped → `C3D_TexInitMipmap` → **linear** heap) was uploaded
   first through the *identical* swizzle code and did not fault —
   linear memory is CPU-writable. Texture B (non-mipmapped →
   `C3D_TexInitVRAM` → VRAM) died on its first pixel. Same code, two
   residencies, one fault: residency is the variable.

## The bug (ranked causes, as investigated)

1. **[CONFIRMED] `texBuild` CPU-writes into `C3D_Tex` image memory**
   via `C3D_Tex2DGetImagePtr` + `swizzleLevel`/`memcpy` — fatal for
   any VRAM-resident texture (gl_texture.c, pre-fix). The
   caller-supplied level>0 branch of `jkaGLTexImage2D` had the same
   defect. The layer chose "VRAM-first" allocation for non-mipmapped
   textures in the M0 implementation and paired it with the upload
   style that VRAM forbids.
2. [Ruled out] Morton swizzle indexing overrunning the image — the
   faulting destination is the image base + 0, the first pixel, and
   the swizzle bounds are exact for 64×64×4 (64 tiles × 256 B =
   16,384 B).
3. [Ruled out] Shader compile/link and TEV setup — neither had run
   yet; the log ends before `scene_init` returns, and the fault is
   inside it. First draw was never reached.
4. [Ruled out] `C3D_TexInitVRAM` failure leaving a stale pointer —
   it succeeded (vramAlloc placement matches the render-target
   arithmetic exactly), and texBuild checks its return.

## The fix (Build 5)

In `gl_texture.c`, both upload sites now:

- build the finished level (Morton-tiled, or raw for sub-tile levels)
  in a **heap staging buffer** — the swizzle/downsample code is
  unchanged, it just writes to staging instead of texture memory;
- upload with **`C3D_TexLoadImage`** (citro3d-native: DMA copy for
  VRAM textures, memcpy for linear ones — correct for both);
- log, per texture: dims/format/storage/data pointer/level count, and
  per level: byte count and the upload path — so any future fault's
  FAR can be matched to a named allocation in build5.log.

Allocation policy is unchanged (VRAM-first for non-mipmapped
textures): VRAM residency is right for GPU sampling; only the upload
mechanism was wrong. The RSF mapping stays `:r` — the fix belongs in
the layer, not in loosening the process's memory permissions.

The smoke app additionally logs flush-per-line markers around the
first-frame sequence (`SCENE texA/texB upload begin/done`,
`FRAME 0 begin/presented`), so any remaining fault names its call in
`build5.log` instead of ending the log silently.
