# STAR WARS JEDI KNIGHT — M5B4 test card (the Quake-audit build)

**Install:** `jka3ds-M5B4.cia` (2,527,168 bytes) installs OVER M5B3 —
same title, version 9.0.0 (M5B3 was 8.0.0). No delete-first needed.
SD data unchanged (`sdmc:/jka/` as before).

**What this build is:** the fix order from the Quake-engine audit of
your M5B3 videos. (1) The geometry staging ring — the convicted
cause of the radiating streak fans: draws used to rewrite one shared
buffer from offset 0 while the GPU was still reading it; now every
draw appends into a ring and a fence waits before any space is
reused. (2) Single-level sampling everywhere — every texture now
samples level 0 only (the flat-yellow suspect; every other 3DS
Quake-family port does exactly this). (3) **Menu-first boot** — no
more auto-launch: the game boots to its own main menu and YOU start
the game, per the real-user-path rule. Plus two load fixes the gate
found on the way (a boot-time reserve, and freeing built textures'
CPU copies — the menu-first load initially starved on memory the
old auto-launch path never used).

**Your run (~2 minutes of play, plus the load):**
1. Boot it. You should land on the game's own **main menu** (bottom
   screen: "Menu"). Photo if it looks wrong.
2. **New Game** → pick a difficulty → NEXT → make your character →
   BEGIN. The game loads academy5 itself (intro cinematic first).
   Bottom screen shows "Loading...", then "In game".
3. **THE photo: the spawn view.** Streaks? Flat yellow? Rainbow
   noise? Whatever it looks like, that picture is this build's
   verdict — the emulator cannot see the streak problem at all, so
   only your hardware can call it.
4. Play a couple of minutes — walk around, look at walls/floors up
   close and far away.
5. START to exit (should be a clean exit back to HOME).

**Send back:** `sdmc:/jka/m4boot.log` + the spawn-view photo.

**What I'll read in the log:** `M5 LOAD STARTED (menu-initiated)` →
`M5 MAP REACHED`; `M5B4 RING at MAP REACHED` (append high-waters +
fence count); `M5B4 COPY RELEASE` (expect ~220 copies / ~27 MB
returned — that's the menu-path load fix working); CLAMP lines
(single-level pin engaging); zero "staging alloc failed".

**Known open items (not this build's test):** the bottom-screen
status text occasionally rendered mirrored/upside-down in M5B3 —
cosmetic, still open, tell me if you see it. If any visual fault
survives this build, the next build's first job is already named:
the `etc=` codec A/B (it had to wait until the staging race was
dead — an A/B with the race live proves nothing).
