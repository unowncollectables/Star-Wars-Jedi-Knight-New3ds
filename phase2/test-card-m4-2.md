# Test Card — M4-2: Row Flip + Cinematic Fix (tag M4BOOT2)

**Build:** `builds/jka3ds-M4BOOT2.cia` (UniqueId 0x4A4C1) — M4-1's
real OpenJK client, plus the three convicted fixes: texture row
flip (M4-only), a real TexSubImage2D so the menu background video
animates, and console serialisation. ~2–3 minutes.

## Setup (one-time, same as before)
1. Install `jka3ds-M4BOOT2.cia` (FBI). It sits beside M4BOOT —
   separate title, no clash.
2. Game data already on SD: `sdmc:/jka/base/` with
   `assets0.pk3`–`assets3.pk3` (same folder as always).

## The test
1. Launch **Jedi Knight 3DS (M4BOOT2)**. Gold load bar walks, bottom
   screen logs. Boot ~15–40 s.
2. When the main menu comes up, watch these four things:
   - **Splash / logo: is it the right way up now?** (M4-1 showed the
     JEDI ACADEMY logo frame upside down / mirrored. This build
     flips texture rows at upload — your screen is the verdict on
     whether that was the whole story.)
   - **Background video: is it ANIMATING now?** (M4-1 froze on the
     first frame — the texture-streaming stub. This build really
     uploads every frame.)
   - **The yellow/gold bar** across the menu picture: **does it move
     or change with the video, or does it stay frozen** while the
     rest animates? (Tells us whether that bar is part of the video
     or a separate still layer.)
   - **Menu labels + button art:** do the menu item labels show, and
     is any text on the menu buttons the right way up?
3. **START** — should exit cleanly to HOME, no crash dump, no hang.

## What to report back
- Logo upright or still flipped?
- Video animating or still frozen?
- Yellow bar: moves with the video or frozen?
- Menu labels visible? Button text upright?
- Clean exit, or a hang/crash (and where)?
- Send the log either way: `sdmc:/jka/m4boot.log` (same name as
  M4-1 — this build overwrites it). Lines that matter most:
  `M4 MENU REACHED`, `M4 LABELS-PROBE ARMED`, the `CLIPLOG` /
  `STATELOG` lines right after it, the last `M4 frames=` line (it
  now carries `texSubApplied=`), and anything starting `EB-ERROR`
  or `M4 FATAL`.

## Known-expected quirks in this build
- No sound (still baked off; NDSP is M4-4).
- The flip is deliberately M4-only for now: if the menu world looks
  right here, the same flip gets judged for the harness builds
  separately — don't compare against Build 16's world view.
- First boot is slower (menu load ~10 s of engine time).
