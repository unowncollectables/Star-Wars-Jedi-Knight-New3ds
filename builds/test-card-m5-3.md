# STAR WARS JEDI KNIGHT — M5 Build 3 (M5B3) test card

**This build SUPERSEDES M5B2.** M5B2 was delivered earlier
tonight; do not test it — delete/ignore it and run this one
only. Everything M5B2 had (including its PNG crash fix) is
inside this build.

**Install:** `jka3ds-M5B3.cia` (title 0x0004000004A4C200,
version 8.0.0). Same title as before, higher version than
M5B2's 7.0.0 — FBI should install it straight over. If it
refuses anyway, delete the old JK title first and install
fresh; your game data and saves live in `sdmc:/jka/` and are
not touched either way. No SD changes needed.

## What this build is

M5B2 plus the texture fix the rung-2 arithmetic pointed at.
The ~100 black/missing textures on academy5 could not be
fixed with a bigger texture heap (the process already
commits 176.7 of its 178.0 MB grant), so this build shrinks
the textures themselves: mipmapped world textures are now
stored compressed (ETC1 — the same texture format the Jak
port uses), at roughly 1/8 the memory for plain textures
and 1/4 for ones with real transparency. Text and UI art
stay uncompressed. A second change stops the layer building
mip chains for textures that never use them (fonts,
lightmaps, 2D art were getting full chains and then being
clamped — pure waste, now recovered).

Emulator gate on this exact build: MAP REACHED, texture-init
failures **0** (was 100), total texture demand 40.2 MB (was
73.9 MB), clean exit after a long in-game soak. What the
emulator cannot prove is whether compressed textures *look*
right on the real GPU, and what the compression costs in
load time on the real CPU — those two are this test.

One honest cost to watch: compressing happens at load time,
on the console's CPU. The emulator's load got slower (it's
an upper bound, not a prediction — its CPU timing is
inflated), but the hardware load wall-clock is a real read
in this test, below.

## The test (~2 minutes of play, plus the load)

1. Boot it. The bottom screen should show the usual quiet
   status line (no console text — same as before).
2. **Time the load:** from picking the map / the auto-load
   starting, to being in-game and able to move. Just a
   rough wall-clock (phone stopwatch is fine) — menu pick
   to in-game.
3. Let it auto-load academy5 and **play for a couple of
   minutes** — walk around, past the point where the M5B1
   run died (it died ~1,900 frames in, during texture
   uploads after the load).
4. **Photo ask (the ETC1 eyes verdict — the big one):** one
   photo of the top screen in the world, ideally the spawn
   view — the same comparison framing as the M5B1 photo.
   M5B1's photo showed light fixtures drawing but the world
   surfaces black. The question this photo answers: **do
   those previously-black surfaces have their textures now?**
   If the architecture is textured, ETC1 works on hardware.
   If anything looks smeared, blocky-wrong, or rainbow,
   that's information too — say what you see.
5. Press START to exit (should be the clean voluntary exit,
   same ladder as before).
6. Send back `sdmc:/jka/m4boot.log`.

## What I'm reading from the log

- MAP REACHED again, and how far in-game it got (frames /
  presents) versus M5B1's 1,905 / 2,018 — the survival read.
- The texture-init failure count — target **0** (was 100).
- Whether any `Z_Malloc(): Failed to alloc` appears —
  target: none, of any tag (the M5B2 PNG fix rides along).
- The load wall-clock you report, against the emulator's —
  that decides whether a pre-compressed texture cache on SD
  becomes the next job.
- EXIT clean at the end.
