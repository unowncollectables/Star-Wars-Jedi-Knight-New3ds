# STAR WARS JEDI KNIGHT — M5B14 test card (19.0.0)

**Install:** `jka3ds-M5B14.cia` (title 0x0004000004A4C200,
version 19.0.0 — same title as M5B13, it installs over it).
**Data:** `sdmc:/jka/base/` as before — nothing new to copy.
**One run**, Academy, real-user path: boot → menu → NEW →
difficulty → NEXT → character creation → BEGIN → the intro
plays → the load. Play a few minutes once you're in. Then
exit however the run ends. Send back the Ghost Packet (or
`m5b14.log` + `m5b14-witness.log` from `sdmc:/jka/`).

What I'm reading for, in order:

1. **The Witness, on its own.** JK/14 should appear in the
   app by itself. Broadcast carrying it is fine; silence is
   not. And one line I've waited three builds to read: the
   first cold-boot attempt-1 `W31NETERR` line — it finally
   prints a real errno (M5B13's formatter threw it away).
2. **The sub-band serve.** No `filesystem arena miss …
   - libc fallback` line for any in-band read, and the
   524,3xx menu-frame files serve from FSSLOT by name.
   That's the wall that killed M5B13 — this is it, passed.
3. **MAPGLA serve** — the yavin1 GLA by name; BSPSLOT CM
   serve + release.
4. **Phase 6 entry:** `LIGHTMAPDUMP … count=14`, and NO
   `(renderer BSP read)` serve line — if that line appears
   at all, that's a finding by itself.
5. **Hunk receipts:** `HUNKCENSUS serve size=4869520`
   (planes), then `size=1337600` (lightgrid); HUNKREGION
   `fallbacks=0`; the new MISCMODELS serve lines printing.
6. **MAP REACHED** — ninth asking. This is the one the
   whole build is aimed at.
7. **Music serve:** yavin1's set — 8 serve lines, 5,207,548 B
   total, and **zero** `MUSIC arena miss` lines in the run.
   The `LINEAR free=` readings around it re-price the
   margin the 12 MiB arena was funded against.
8. **In-game instruments — all eight, or the gate fails:**
   FRAMET windows, G2COST, SKINFRAME + at least one in-game
   SKINCHK MATCH set, LOGICT, TEXFRAME, RE counters,
   FRAMEHIST, witness in-game waypoints live. The
   async-begin A/B and the `r_lodbias` windows ride the
   same log by themselves. While you play: ZR/ZL, C-stick
   look, pad movement (G1–G3's gameplay half) plus the new
   ones — R = Force power, L tap = saber cycle / L hold =
   crouch, D-pad cross = weapon/Force selection, SELECT
   tap = quicksave / hold = quickload, START = ESC now
   (no more hard exit). Each prints a first-fire line; just
   using them once is the receipt.
9. **Exit:** W31END in the witness log **and exactly one
   SNDSHUTDOWN line**. If the run dies on an allocator
   error, look in the log's TAIL — after the
   `M4 client exit via Sys_Error:` line. Zero SNDSHUTDOWN
   lines on such a death means the funnel didn't land —
   that's the falsifier, tell me plainly.
10. **Bottom-screen photos (H1–H3):**
    - **Menu:** header + M5B14 tag, strip reading
      `Main menu`, the dim KEYS pill bottom-right, the dot
      solid blue while the app shows JK/14 streaming.
    - **Load:** strip + headline live, counts moving, no
      percentage during the texture phase, **no pill**,
      dot pulsing.
    - **In-game:** header gone, strip showing the map
      name, dot solid.
    - **Sit test:** a minute each in menu and in-game —
      bottom screen static, no flicker, no felt cost to
      the top screen.

**Second boot — independent of the load leg (the etc=
arm B, owed since M5B13):** put an empty file at
`sdmc:/jka/etc-ab-armb`, boot to the same menu and
character-creation screens, and photo the creation pane +
the menu backdrop. Decision rules: the backdrop is the
control — if it differs between arms, the run is void.
Pane clean in B + static in A convicts the ETC reading;
static in both acquits ETC for the pane; clean in both
closes the ETC question entirely. Delete the marker file
afterwards.
