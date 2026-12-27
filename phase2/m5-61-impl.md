# M5B61 record (Dec 27, 2026)

Build: jka3ds-M5B61.cia, title version 63.0.1 (64513), HOME menu title
"Jedi Academy 3DS M5B61", build number large on the bottom screen outside play.
Built on M5B60 (work branch 9c86279). Every change is listed at the top of
build-m5-61.sh.

## The M5B60 freeze
m5b60.log stops right after MAP REACHED and MEM in game on yavin1b (from the
auto_yavin1b save), no EXIT, PARKEXIT or LASTWORDS line. Nathan: "It froze".
The same path plays on in the emulator (with test music), so the cause is not
reproduced. Two parts ran on a console in a level for the first time at that
moment: EARLYKICK (GPU start mid-frame) and MUSICAHEAD (music decode on core
2). Both are off by default (r_jkEarlyKick 0, s_jkMusicAhead 0, not archived).
HANGWATCH names the stage the game thread is stuck in if it ever stalls again
(log + <tag>-watch.txt), checked with jk_teststall.

## Emulator checks (Azahar; numbers are emulator-only)
- Save, quick save/load, kill and reload from auto, yavin1 <-> yavin1b: clean,
  fails=0. Graphics memory free in play 4.5-9.8 MB, back up on each load (the
  low readings are the hunk's LINSPILL overflow, not a leak).
- Texture pack first load: 10 MB per save point (558 ms emulator), the rest at
  the next load; 512 KB writes.
- SURFBOX: 95% of Ghoul2 surfaces skipped in saber point traces, verifyhits=0
  over ~79k skipped; saber hit check 0.45 -> 0.22 ms.
- PATCHBOX: verifydiffs=0; small gain (patches cost little in yavin1b).
- Per-brush clock reads (first PATCHBOX build) made traces ~20x slower; removed.
- 4 saber cultists fight: game logic 41-57 ms a frame, traces 22-33 ms.
- Controls with in_jkTestSticks: a light push walks ~1/3 as far as a full push;
  small C-stick push ~17 deg/s, full push ~200 deg/s, more when held.
- Bottom screen: icons draw from the game's files, weapon and Force taps
  select, short tap on QUICKLOAD does nothing, a 0.7 s hold loads.
- The emulator shows the bottom panel 16 rows higher than the console
  (M5B27 photo); the in-game panel keeps its content between rows 16 and 216.

# M5B62 record (Dec 27, 2026)
Build jka3ds-M5B62.cia, title 63.0.2 (64514), HOME menu "Jedi Academy 3DS M5B62". M5B61 + VRAMTEX:
- After each level load the GL layer counts, over 90 frames, which textures are drawn in at least half
  of them; then, between two frames, those never sub-updated and holding no CPU copy are copied into
  VRAM, biggest first, while VRAM lasts (256 KB kept). Textures from an earlier level drawn in under a
  quarter of the frames are copied back to linear first (GPU copy engine; CPU never reads VRAM).
  The texture pack skips VRAM textures; a sub-update to one is refused. r_jkVramTex 0 = off.
- Bottom render target has no depth buffer now (+300 KB VRAM).
- Emulator: yavin1b moved 54 textures, 4.6 MB, in 8 ms; linear free in play 9.9 -> 14.6 MB; yavin1
  then yavin1b swapped 25/15 out and 68/24 in. Same picture before/after. Fight: clean exit.
  The emulator can't time the GPU: the console log's FRAMET gpudraw before vs after the
  "VRAMTEX moved" line is the measure.
- Watch: libc in-use grew 0.6-2 MB over three 90 s fights with VRAMTEX on (flat in two runs without);
  zone grew 0.27 MB in the measured stretch, no failures. Unproven either way; console MEM lines will show.
