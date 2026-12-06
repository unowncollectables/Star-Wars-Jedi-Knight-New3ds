# STAR WARS JEDI KNIGHT — M5B5 test card (the load-fix build)

**Install:** `jka3ds-M5B5.cia` (2,528,704 bytes) installs OVER
M5B4 — same title, version **10.0.0** (M5B4 was 9.0.0). No
delete-first needed. SD data unchanged (`sdmc:/jka/` as before).

**What this build is:** the fix for where M5B4 died. Your menu run
worked end-to-end (menus → character creation → BEGIN) and then
the load itself failed: one 8.15 MB read for the level file
couldn't find a contiguous home — 18 MB was free, but in 8,022
fragments, with your created character's ~24 MB of models resident
(the old auto-launch path never carried those). M5B5 gives large
file reads their own dedicated 13 MB arena (the same trick that
fixed the PNG and workspace classes), so a big read always has a
clean room waiting. Two instruments ride along: a checksum
witness on the menu backdrop texture (the rainbow static from
your M5B4 photo — it re-reads the texture after each update and
logs whether the copy landed), and a counter on the character-
preview pane's draws (your empty preview: the model IS loaded —
this build logs whether its draws reach the renderer).

**Your run (~2 minutes of play, plus the load):**
1. Boot it. You should land on the game's own **main menu**.
2. **New Game** → pick a difficulty → NEXT → make your character
   (same flow as M5B4) → **BEGIN**. This is the moment M5B4 died —
   the load should now go through to the first mission.
3. **THE photo: the spawn view.** Streaks? Flat yellow? Rainbow
   noise? This verdict is still owed from M5B3/M5B4 — your M5B4
   run never got in-game, so this picture is still the one that
   calls the staging-ring + single-level fixes.
4. Play a couple of minutes — walk around, look at walls/floors
   up close and far away.
5. START to exit (should be a clean exit back to HOME).

**Send back:** `sdmc:/jka/m4boot.log` + the spawn-view photo.

**What I'll read in the log:** `M5ZARENA filesystem arena init OK`
at boot; `M5 LOAD STARTED (menu-initiated)`; **`M5ZARENA
filesystem serve size=8153501 (BSP-class read)`** — the exact
request that killed M5B4, served by the arena; `M5 MAP REACHED`;
the ring line at reach; `TEXSUBCHK … MATCH/DIFF` lines for the
backdrop texture; `previewDraws=` in the status reports.

**Known open items (not this build's test):** the character
preview pane will likely still be empty — this build only proves
where its draws stop (the log says they reach the renderer; the
fix is the next build's first job if your run confirms it). Reads
bigger than 10 MB (a few later levels) still use the old path —
documented limit, fixed structurally later. The bottom-screen
mirrored-text anomaly from M5B3 is still open/cosmetic — tell me
if you see it.
