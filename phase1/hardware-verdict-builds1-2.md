# JK Builds 1-2 hardware verdicts — Nate's logs, Dec 3, 2026

Build 1 (probe): PERFECT. APPMEMALLOC MATCHES 178MB PROFILE; all 4 retail
pk3s found in sdmc:/jka/base (1,225,008,939 B total); NDSP ok; READY 462 ms;
alive after suspend (21.1 s elapsed); EXIT clean.

Build 2 (skinbench): COMPLETED, BENCH DONE, EXIT clean. Per-NPC TOTAL is
~6.5 ms/frame (Kyle 6.503, Reborn 5.407 at native verts; ~6.5-7.0 scaled to
3,000 verts): SKEL only ~0.28 ms/NPC; RENDER ~3.2 and COLLIDE ~3.0 ms/NPC
dominate. Linear scaling: 8 NPCs = 52.1 ms (Kyle). This is FAR above Round
2's model (~2.2 ms skinning + 1-2 ms collide for 6-8 NPCs TOTAL). Open
question for the next pass: how much is the bench's naive reference
implementation (all 82 surfaces, full blends, scalar, no culling/LOD) vs
the engine's real Ghoul2 path (surface culling, LOD, visible-only), and
how much argues for GPU skinning in our renderer. The crowd cliff is real;
its true size is now the analysis task.
