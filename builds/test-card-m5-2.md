# STAR WARS JEDI KNIGHT — M5 Build 2 (M5B2) test card

**Install:** `jka3ds-M5B2.cia` (title 0x0004000004A4C200, version
7.0.0). Same title as M5B1/M4-6, higher version — FBI should
install it straight over the old one. If it refuses anyway,
delete the old JK title first and install fresh; your game
data and saves live in `sdmc:/jka/` and are not touched either
way. No SD changes needed.

## What this build is

M5B1 plus the two fixes from your M5B1 hardware run:

1. **The crash that ended the run is fixed.** The
   `Z_Malloc(): Failed to alloc 262144 bytes (TAG_TEMP_PNG)`
   shutdown was a PNG image decode dying in a fragmented heap
   after the load's upload churn — the same disease the JPEG
   workspace arena cured in M5B1, one image format over. PNG
   decodes now run through their own dedicated arena, and the
   JPEG arena was resized to match (its 16 MB was sized for
   the old phantom decode; measured peak is 4 MB). The build
   also names every large PNG decode in the log, so if anything
   like it ever happens again, the log says which file.
2. **Texture memory: the honest position.** The 100 failed
   texture inits from your run are real, and this build
   measured why they can't be fixed by just declaring a
   bigger texture heap: the build now reads the console's
   own memory-commit counter, and at the current split the
   process already commits 176.7 of the 178.0 MB the title is
   granted — a bigger declaration doesn't fit, on the
   emulator's evidence or the hardware's memory mode. A
   demand-side attempt (freeing the menu's textures before
   the level loads instead of after) was built, gated, and
   reverted: it made the count slightly worse (127 vs 100),
   because most of those images get re-created during the
   load anyway. So expect roughly the same ~100 missing
   textures on academy5 in this build — closing that fully
   needs texture compression/streaming work, which is scoped
   in the rung doc as the next render project. What this
   build must prove is that the run no longer DIES: the
   in-game stretch past where M5B1 crashed is the test.

## The test (~2 minutes of play, plus the load)

1. Boot it. The bottom screen should show the usual quiet
   status line (no console text — same as M5B1).
2. Let it auto-load academy5 and **play for a couple of
   minutes** — walk around, past the point where the last
   run died (it died ~1,900 frames in, during texture
   uploads after the load).
3. **Photo ask (the renderer eyes verdict is still open):**
   one photo of the top screen in the world, ideally the
   spawn view. M5B1's photo showed light fixtures drawing
   but world surfaces black. This build does not claim to
   fix that yet — the photo tells us whether the picture
   changed at all with the crash fix, and it is the
   comparison shot for the texture project that follows.
4. Press START to exit (should be the clean voluntary exit,
   same ladder as before).
5. Send back `sdmc:/jka/m4boot.log`.

## What I'm reading from the log

- MAP REACHED again, and how far in-game it got (frames /
  presents) versus M5B1's 1,905 / 2,018.
- Whether any `Z_Malloc(): Failed to alloc` appears — target:
  none, of any tag. The PNG arena's stats print in the zone
  dumps (M5ZARENA lines) so I can see it serving the decodes.
- The texture-init failure count (expected ~100 again — see
  above; a big change either way is information).
- The COMMIT lines at boot: the on-hardware commit reading,
  cross-checking the emulator's 176.7 MB.
- EXIT clean at the end.
