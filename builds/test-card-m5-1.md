# Test Card — STAR WARS JEDI KNIGHT — M5 rung 1, the ONE combined build (tag M5B1)

**Build:** `builds/jka3ds-M5B1.cia` (2,521,024 B, md5
d6a9865e5563d9911da55fe80d3539a7). This is the single combined build:
the M4-7 clamp fix + linear texture destinations as the default
policy + the JPEG/heap fix that lets academy5 actually load, all on
the frozen title (0x0004000004A4C200 / CTR-P-JKM4 — installs over
the M4/M5-rung-0 title, as always).

**Version honesty:** the package was built with `-ver 5136`
(5.1.0 intended), but this makerom drops the minor field — the
TMD inside the shipped CIA reads back **5.0.0** (parsed from the
shipped file itself, title 0x0004000004A4C200). FBI will show 5.0.0.
That is a packaging quirk of the toolchain, not an older build:
the build tag inside the log is `M5B1`.

**Azahar gate: PASSED in full on this exact binary before this
card was written.**
Gate 1A (academy5 load): `M5 MAP REACHED state=7 (CA_ACTIVE)`,
post-load zone 21,255,888 B (20.27 MB) in 4,277 blocks, zone peak
34,239,151 B (32.65 MB), sound census 936 CG_S_REGISTERSOUND
calls, voluntary START exit clean.
Gate 1B (bad-map probe, same tree): `Can't find map
maps/no_such_map_xyz.bsp` → menu reached → 2,611 frames alive →
clean START exit. Texture accounting in the gate log: **0 VRAM
texture builds, all linear** (the M4-6 run had 29 VRAM builds);
168 CLAMP lines, zero demote/rebuild traffic.
**Known degradation, stated plainly:** academy5's texture set
wants ~60 MB of linear memory; this build's linear heap is 48 MB
(the largest that fits the emulator-proven 144 MB total), so
**100 texture allocations fail during the load** and those
surfaces will render unbound/black. The load completes and the
world renders; some textures will be missing. Closing that gap
needs either the bigger hardware memory grant (the real 3DS
allows ~186 MB; the emulator caps us at 144) or a texture-policy
change — both are next-rung decisions, not silent omissions.

### Setup (same as always)
1. Install `jka3ds-M5B1.cia` (FBI).
2. Game data already on SD: `sdmc:/jka/base/` with
   `assets0.pk3`–`assets3.pk3`.

### The test (~2 minutes)
1. Launch **Jedi Knight 3DS**. It boots **straight into the
   academy5 map** (baked `+map academy5`). The load takes a while
   on hardware — give it up to ~2 minutes before calling it hung.
2. **Three verdicts, in order:**
   - **Menu/renderer photo:** on the way in you'll pass the menu
     art. One photo of the top screen (menu or in-world, whichever
     you get) is the renderer verdict: the clamp fix predicts clean
     art AND crisp text in one configuration, and the ja01
     cinematic texture present at its real rect. Gold rectangles /
     slab text = the prediction failed; say so.
   - **In-world:** a 3D view of the academy (even dark/partial) =
     MAP REACHED on hardware. The log carries the numbers either
     way.
   - **Bottom screen:** should show ONE live status line only —
     no scrolling console. (Full log is in the file, as always.)
3. **START** — should exit cleanly to HOME (the exit ladder; it
   has now exited clean in every gated run).

### What to report back
- The photo (if you took one) + what the in-world view looked like.
- Clean exit, or a hang/crash (and where)?
- Send the log either way: `sdmc:/jka/m4boot.log`. **The log is
  the payload**: `Server: academy5`, `M5 MAP REACHED`, the zone
  dump after it, the `M5 SOUND CENSUS` line, and anything starting
  `EB-ERROR`, `M4 FATAL`, or `Z_Malloc`.

### Known-expected quirks in this build
- No sound yet (still baked off; NDSP is a later rung — the census
  proves the game *asks* for 936 sounds during the load).
- You can't walk around yet — controls are still the menu
  controls; moving/playing is a later rung.
- Textures now live in linear memory by policy (the VRAM upload
  path is convicted broken on hardware — M4-6 verdict); if a
  specific texture looks wrong, note which and where. The 100
  failed texture allocations above are the expected source of
  black/unbound surfaces in this build.
