# JK Build 11 — test card (M3 characters + the world-load stack fix)

**Build:** `jka3ds-BUILD11-M3STACKFIX-178.cia` (CTR-P-JK11, 178 MB profile)
**What this is:** Build 10 again — academy5 with **Kyle, Luke and a
Reborn standing in it** (engine's own Ghoul2 models, retail idle
animation, camera pans the spawn for 20 s then cuts to the trio) —
with the crash fixed. **Builds 8 and 10 died of the same bug**: a
stack overflow inside the world loader (one function in the
original engine wants a 64 KB scratch buffer on the stack; the
whole load path wants ~425 KB; the stack the process actually gets
is far smaller). Build 11 runs the engine on its own thread with a
**1 MB stack**, so the world can finally load end-to-end. A
camera-anchor bug is fixed too — the spawn point should now be
found, so the opening pan starts at the real player spawn.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside the
earlier builds.

## Protocol (~2–3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 11**.
2. **Loading takes a while** (shader scripts + map + textures +
   character models). Bottom screen shows progress; give it up to
   ~a minute before judging.
3. First ~20 s: the spawn-point pan (the world rendering is the
   first checkpoint — no build has ever shown it on hardware).
4. At ~20 s the camera cuts to the characters. Watch ~40 s: you
   should see **Kyle and Luke standing facing each other-ish, with
   a Reborn (dark hood/robes) beside Kyle**, all subtly idling.
   The camera sways slowly.
5. Press **HOME** (suspend), resume.
6. Press **START** to exit.

## Send back

- `sdmc:/jka/build11.log`
- One line: **world visible? / characters visible? / recognisably
  Kyle, Luke, a Reborn? / standing on the ground (not
  floating/sunk)? / model textures right or broken? / HOME ok? /
  resume ok? / clean exit?**

## Notes

- The log is the real verdict for the fix: it should contain
  `LOAD LoadWorld(...) done` (a line no previous build ever
  printed), `SPAWN info_player_start at (-1408 272 728)`, and
  `G2CHAR created 3 of 3`. If it crashes again, send the new Luma
  dump as well — the STACK lines in the log will show exactly how
  much stack the load path used.
- If the character view shows a wall or empty room instead of the
  trio, that's a camera-placement miss, not a rendering failure —
  the log's `G2COST` lines will still prove the models skinned
  every frame; say what you saw and the camera gets re-aimed.
- The idle is a subtle 2-frame breathing loop — "standing still
  with a slight sway" is correct, not a frozen model.
