# STAR WARS JEDI KNIGHT — M5B6 test card (the BSP-slot build)

**Install:** `jka3ds-M5B6.cia` (2,529,216 bytes) installs OVER
M5B5 — same title, version **11.0.0** (M5B5 was 10.0.0). No
delete-first needed. SD data unchanged (`sdmc:/jka/` as before).

**What this build is:** the structural fix for where M5B5 died.
Your M5B5 run proved the menus and character creation work, and
then the load died on the *same* 8.15 MB level-file read as
M5B4 — the dedicated arena M5B5 gave it had fragmented from the
inside (8 MB in use, biggest hole 1 MB), because your created
character's model files had moved in and pinned holes all
through it. M5B6 takes that one read out of every allocator:
the level file now gets its own private 18 MB slot that nothing
else can touch (sized from a census of every map in the game —
the biggest, taspir2 at 18.0 MB, fits, so this covers every
level, not just the first). The file-read arena shrinks to 5 MB
for the smaller reads, and it now logs every serve and free with
sizes, so if anything ever crowds it again the log names the
tenant. Everything else is M5B5 carried whole (ETC1 textures,
the staging ring, the backdrop checksum witness, the preview
counter).

**Your run (~2 minutes of play, plus the load):**
1. Boot it. You should land on the game's own **main menu**.
2. **New Game** → pick a difficulty → NEXT → make your character
   → **BEGIN**. This is the moment M5B4 and M5B5 both died — the
   load should now go through to the first mission.
3. **THE photo: the spawn view.** Streaks? Flat yellow? Rainbow
   noise? This verdict is still owed from M5B3 — no menu-path
   run has reached a spawn view yet, so this picture is the one
   that calls the staging-ring + single-level fixes.
4. Play a couple of minutes — walk around, look at walls/floors
   up close and far away.
5. START to exit (should be a clean exit back to HOME).

**Send back:** `sdmc:/jka/m4boot.log` + the spawn-view photo.

**What I'll read in the log:** `M5B6 BSPSLOT init OK` at boot;
`M5 LOAD STARTED (menu-initiated)`; **`M5B6 BSPSLOT serve
size=8153501 (renderer BSP read)`** — the exact request that
killed M5B4 and M5B5, served by the slot this time — followed by
`M5B6 BSPSLOT release`; `M5 MAP REACHED`; the per-serve
`M5ZARENA filesystem serve/free` accounting through the load;
`TEXSUBCHK … MATCH/DIFF` lines for the backdrop texture;
`previewDraws=` in the status reports.

**Known open items (not this build's test):** the character
preview pane will likely still be empty — the counter proves its
draws reach the renderer; the fix is a later build's job. The
bottom-screen mirrored-text anomaly from M5B3 is still
open/cosmetic — tell me if you see it.
