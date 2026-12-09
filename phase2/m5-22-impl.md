# M5B22 — implementation record (Claude hand-back, built as-is)

**Source:** PR #1 on unowncollectables/Star-Wars-Jedi-Knight-New3ds,
branch `claude/project-thread-70yvpq`. Built per Nate's Claude rule:
his changes as they are + the Azahar gate reported alongside; no edits.

## Two heads — read this first

The rung was first built at PR head **d4648e82** (7-file delta: live
loading screen + white-bottom fix). Mid-task, Nate relayed that the
FINALIZED M5B22 carries a fourth item — **PACK16** (menu/creation art
stored 16-bit) — and the branch head had advanced to **a5931072d5f7**.
The shipped CIA below is built from **a5931072d5f7**, verbatim. The
d4648e82 build was gated first (see the gate doc, Run 1) and then
superseded; its CIA was overwritten by the rebuild, same filename.

Delta d4648e82 → a5931072 (2 files):
- `phase2/build-m5-22.sh` — header only (PACK16 description; TAG/VER
  unchanged: M5B22, VER=27648).
- `phase2/gl-layer/src/gl_texture.c` — +85: PACK16. Single-level
  (NoMip) uncompressed textures — the menu/creation/HUD class — are
  packed at build: opaque → RGB565, ≥512×512 with alpha → RGBA4,
  halving linear bytes and the retained CPU copy. Mipmapped textures
  keep the ETC1 path. Receipt: `jkaGL PACK16 rgb565=.. rgba4=..
  saved=.. bytes`. Opt-out `-DJKA_GL_PACK16=0`. This is Claude's fix
  for the blown creation screen INSTEAD of taking the 12 MB music
  arena (Nate ruled: music kept).

Full M5B22 delta vs main 57b09f01 (10 files): build-m5-21.sh +
modeldump-before-load.md + tr_model.cpp (M5B21, already live);
build-m5-22.sh; gl-layer jka_gl_platform.h (+5, bottom-only pump
decl), gl_core.c (+29, `jkaGL_PumpBottomOnly`), gl_texture.c (+85);
z_memman_pc.cpp (+5, load-pump hook in the file-read path);
jk_btm.cpp (+63) / jk_btm.h (+4) — the LOADING panel (FILES count,
TIME clock, current file) and the in-place bottom-texture update
(`s_texUploaded`; was re-created per transfer and drew white once
linear filled).

## Build

`phase2/build-m5-22.sh` (log: phase2/build-m5-22-ship.log) —
SUCCEEDED at both heads, unmodified, ship config
JK_CTRU_LINEAR_HEAP_MB=48.

**Shipped CIA (head a5931072):** builds/jka3ds-M5B22.cia,
2,569,152 B, SHA1 `065002a12b07ab35478554d15f6eab06b0d160cc`.
TMD parse-back (phase2/scratch/tmd_parse.py): title
0x0004000004a4c200, version_raw 27648 = **27.0.0**. ELF
self-identifies M5B22; the PACK16 receipt format string is present
in the binary. No SD changes.

(Superseded d4648e82 CIA was 2,568,128 B, SHA1 71bc585a… — do not
use; it is no longer on disk.)
