# JK Build 10 — test card (M3: Ghoul2 characters in the world)

**Build:** `jka3ds-BUILD10-M3GHOUL2-178.cia` (CTR-P-JK10, 178 MB profile)
**What changed vs Build 8:** the academy5 world from Build 8, now with
**real character models standing in it** — the engine's own Ghoul2
system (the code that renders every NPC in the game), driven through
the same G2 API calls the game itself makes:

- **Kyle** — at his actual academy5 spawn (the map's NPC_Kyle entity)
- **Luke** — at his actual academy5 spawn (NPC_Luke)
- **Reborn** — staged next to Kyle (academy5 has no Reborn spawn; he
  only appears in the intro dialogue, so there's no "real" spot)

All three play the retail idle animation (BOTH_STAND1). The camera
runs Build 8's spawn pan for the first 20 seconds, then cuts to the
character group and sways slowly in front of them. Also new under the
hood: per-character skeleton/skin timings in the log, and an A/B of
the optimised skinning path (the log alternates it every 10 s — you
don't need to do anything about that).

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside Builds 8/9.

## Protocol (~2–3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 10**.
2. **Loading takes a while** (shader scripts + map + textures +
   character models). Bottom screen shows progress; give it up to
   ~a minute before judging.
3. First ~20 s: the familiar spawn pan (Build 8's view — sanity check
   that the world still renders as before).
4. At ~20 s the camera cuts to the characters. Watch ~40 s: you
   should see **Kyle and Luke standing facing each other-ish, with a
   Reborn (dark hood/robes) beside Kyle**, all subtly idling. The
   camera sways slowly.
5. Press **HOME** (suspend), resume.
6. Press **START** to exit.

## Send back

- `sdmc:/jka/build10.log`
- One line: **characters visible? / recognisably Kyle, Luke, a
  Reborn? / standing on the ground (not floating/sunk)? / textures on
  the models look right or broken? / HOME ok? / resume ok? /
  clean exit?**

## Notes

- If the character view shows a wall or empty room instead of the
  trio, that's a camera-placement miss, not a rendering failure —
  the log's `G2COST` lines will still prove the models skinned every
  frame; say what you saw and the camera gets re-aimed next build.
- The idle is a subtle 2-frame breathing loop — "standing still with
  a slight sway" is correct, not a frozen model.
- Model textures load at r_picmip 1 like the world (slightly soft is
  expected).
- The `G2COST` log lines carry each character's skeleton + skinning
  cost (ms/frame) and which skinning path was active — that's the
  Phase-1 skinning architecture being priced on real hardware.
