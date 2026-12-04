# JK Build 14 — test card (character speed fix + the floor experiment)

**Build:** `jka3ds-BUILD14-M3FETCH-178.cia` (CTR-P-JK14, 178 MB profile)
**What this is:** Build 13's academy again — same spawn pan, same cut
to Kyle/Luke/Reborn at ~20 s, same 4-phase ladder cycling — with two
targeted changes aimed at Build 13's two leftovers: the slow
character view and the floor that still renders as static.

1. **The character view should be much faster.** Build 13's log
   showed the missing time was *not* draw calls (that storm was
   already fixed) — it was the graphics layer re-assembling every
   vertex component-by-component, ~24,000 times a frame, with a
   division per colour channel. That path is now a direct copy for
   the layout the game actually uses (proven byte-identical output
   on a PC first). Expect the character view to drop from ~150 ms
   per frame toward a few tens of ms. It won't be full speed yet —
   skinning and the world still cost what they cost — but it should
   feel obviously smoother than Build 13.
2. **The floor is a deliberate experiment this time.** The noisy
   floor texture was traced to one file (`textures/rift/floor1b`),
   and every byte of it — all six mip levels — was verified perfect
   on a PC. So the corruption happens when the GPU *samples* it,
   not in the data. Two suspects remain: the GPU reading past the
   end of the texture's mip chain on a grazing-angle floor, or the
   texture-coordinate fetch for that one batch. In this build, that
   one texture is forced to a plain non-mipmapped filter. **The
   floor is the verdict:**
   - Floor clean (or clearly changed) → it's the mip/LOD path.
   - Floor static exactly as before → it's the coordinate fetch.
   Either answer names the real fix for Build 15. The floor may
   look slightly softer/sharper than the walls this run — that's
   the experiment, not a new bug.

The log also carries widened texture checksums (TEXSUM now covers
the floor texture and every mip level) and the new fetch counters,
no eyes needed for those.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside the
earlier builds.

## Protocol (~3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 14**.
2. **Loading takes a while** (~15 s of world load). Bottom screen
   shows progress.
3. Watch the spawn pan, then the character view. **One photo of the
   floor in the character view** is the key shot this time (the
   ladder phases still cycle there: P-A ≈ 32–40 s, P-B ≈ 40–48 s,
   P-C ≈ 48–56 s, P-D ≈ 56–64 s — a floor photo in any phase
   counts; P-C is the most representative).
4. Press **HOME** (suspend), resume.
5. Press **START** to exit.

## Send back

- `sdmc:/jka/build14.log`
- One line, roughly: **floor: clean / changed / same static? /
  character view: felt faster than Build 13? / characters
  recognisable, outfit colours right? / HOME + resume ok? /
  clean exit?**

## Notes

- The idle is a subtle 2-frame breathing loop — "standing still
  with a slight sway" is correct, not a frozen model.
- If the whole picture (not just the floor) looks different from
  Build 13, say so — the fetch change is supposed to be invisible,
  and the log's new counters will say whether it even engaged.
