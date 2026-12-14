# M5B35 — implementation record (cloud build, fix for the M5B34 hardware death)

## (a) What M5B34 showed on hardware (Nathan, Dec 13, m5b34.log)

- Menus all good. COREPROBE: core 2 granted, core 1 refused;
  `ETCSPLIT worker up core=2` and SKINSPLIT on core 2.
- Zero texture failures through the world parse (285 textures built,
  no TexInit/ladder failure lines). No white-texture shape.
- M5B33's fix held: `M5B33 BSPSLOT backing retained`, BSPSLOT serves=2,
  no re-carve.
- Load start 19:47:56; renderer restart 19:49:40; world lightmaps
  19:52:12; planes 19:52:13; surfaces done 19:53:54.
- **Death:** right after `...loaded 1877 faces, 58 meshes, 134
  trisurfs`, `HUNKCENSUS fallback size=1337600 live=17550228` →
  `Z_Malloc(): Failed to alloc 1337600 bytes (TAG_HUNKALLOC)` →
  Sys_Error. The claim is R_LoadNodesAndLeafs: 20,900 nodes+leafs ×
  sizeof(mnode_t) 64 B. Hunk free 1,287,552 (largest 1,287,528), i.e.
  50,048 B short; pool `fordblks=10451280 ordblks=7797`, arena
  100,458,496 of the 100,663,296 extent, so no libc hole either. The
  TAG_SND_DYNAMICMUSIC failure after it is the unwind cascade (m5-33
  enumeration #10).
- Why B32's sizing missed it: B32 measured hunk live 11,314,068 at the
  planes. This run had 11,101,424 + the planes, then the 862,868 face
  data and ~0.57 MB of surfaces, then the nodes claim, which is not in
  m5-33's ≥1 MB enumeration at all. The yavin1 NPC GLM disk images
  (jedi_rm/hm/kdm/zf/tf, alora, rebel, luke, rosh, tavion) are ~9.45 MB
  of that live hunk.

## (b) The fix

1. **PLANESHALF** (`m2/rd-vanilla/tr_bsp.cpp`, `__3DS__` only).
   R_LoadPlanes allocated `count*2` planes (Quake 3 leftover) but fills
   and indexes only `count`: every reader takes planeNum from the lump
   (nodes, fog brush sides), and the lump already holds both planes of
   each pair. yavin1: 4,869,520 → 2,434,760 B.
2. **HUNK 18 → 20 MiB** (`m4/code/qcommon/z_memman_pc.cpp`). After the
   nodes claim, ~4.48 MB of the region is free for visibility, the light
   grid and the light grid array (~2.4 MB by M5B7's world-increment
   census). Funding: the same eager boot carve, +2 MiB from the
   youngest heap. The pool at the death point had 10.45 MB free in
   7,797 blocks; it now starts the load 2 MiB lighter, which the next
   run's mallinfo lines price.

Nothing else moves (ETCSPLIT/FASTSEL/NOMIPCHAIN from B34, B33's
BSPSLOT retention, every other slot and arena).

## (c) Build

`phase2/build-m5-35.sh`, exit 0. `jka3ds-M5B35.cia` 2,564,544 B, SHA1
`8c2a4feafa2f3ebf37d5b4777cd049bbbbbfe623`; ctrtool TitleVersion
40.0.0 (40960). Full clean rebuild. SD unchanged.

## (d) What the next run should show

1. `HUNKCENSUS serve size=2434760` where B34 had 4869520.
2. `HUNKCENSUS serve size=1337600` (nodes) from the region, no fallback.
3. No `Z_Malloc(): Failed to alloc` line before MAP REACHED.
4. If it dies later in the load: the next `HUNKCENSUS fallback` /
   `Failed to alloc` lines and the mallinfo dump name the next claim.
