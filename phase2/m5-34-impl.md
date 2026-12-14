# M5B34 — implementation record (cloud build, load speed on top of M5B33)

Built by a cloud Claude thread on Dec 14, not by Ghost. Nathan's call on
Dec 13: skip the separate M5B33 test and build on from it; faster loading
is a priority; keep the music. M5B34 is M5B33 whole plus three load-speed
changes. No memory decision moves.

## (a) What changed

1. **ETCSPLIT** (`gl-layer/src/etc1_codec.c`). The ETC1 encoder is the
   bulk of the texture share of a level load (m5b31-lane7-load-cost.md:
   ~3.2 s per texture average, 5–7 s at 512²) and ran single-threaded on
   the engine client's core. Levels of ≥ 1024 blocks (128×128 px) are now
   split by block row: the caller encodes the top half while a persistent
   worker encodes the bottom half. The worker sits on the boot census's
   proven core (`g_jkCoreGranted`, core 2 first, then core 1), the same
   choice SKINSPLIT and the witness sampler already make, at the caller's
   priority, 64 KiB stack. Output bytes are identical to the serial encode
   (same blocks, same encoder, disjoint destinations). No proven core, a
   failed `threadCreate`, or `-DJKA_ETC1_NOSPLIT` keeps it serial.
   Receipt: `jkaGL: M5B34 ETCSPLIT worker up core=N ...` once, on the
   first large encode.
2. **FASTSEL** (`etc1_codec.c`). Per-subblock modifier selection: when
   no candidate colour clamps, the best modifier per pixel is picked by
   exact thresholds on the luma delta (the same optimum the full search
   finds); when any candidate clamps, the exact 4-way search runs over
   precomputed colours. Error is always computed exactly. Host test set
   (8 photo textures at 256² and 512², 2 synthetic): RMSE equal or
   better on every image (e.g. 6.189 vs 6.211, 2.247 vs 2.248);
   callgrind instruction counts 10–56 % lower per encode (520M vs 691M,
   484M vs 538M, 486M vs 561M, 137M vs 308M). `-DJKA_ETC1_EXHAUSTIVE`
   restores the old search.
3. **NOMIPCHAIN** (`m4/rd-vanilla/tr_image.cpp`, Upload32). Since B31
   every texture is allocated single-level and each caller level > 0 is
   converted and then dropped at the GL layer door ("upload dropped —
   exceeds allocated mip chain"). Under a mipmap texture mode (the
   default, `r_textureMode GL_LINEAR_MIPMAP_LINEAR`) the CPU chain is now
   skipped; the deferred build still fires with the mipmap class at the
   MIN_FILTER statement in `done:`, so the built texture is the same
   object. Under a non-mip texture mode the old chain still runs,
   because there its level-1 arrival is what makes the texture ETC.

## (b) Build

`phase2/build-m5-34.sh` = build-m5-33.sh with TAG M5B34, VER 39936
(39.0.0), and two script fixes the cloud tree needed: `link()` also skips
dangling links (a re-run died on `m4/code/shared`), and
`shared/qcommon/safe/*.h` are linked into `m4/safeq` so
`ojk_safe_files.cpp` finds its `"files.h"`.

Toolchain: `phase2/tools/cloud-toolchain.sh` — devkitARM (gcc 16.1.0,
binutils 2.46, devkitPro newlib), libctru, citro3d, rules, crtls, host
tools, zlib 1.3.1, libpng 1.6.47, libjpeg-turbo 3.1.0, makerom/ctrtool,
all from source because pkg.devkitpro.org answered 403 here and Docker
Hub refused the devkitarm image (pull rate limit). This is NOT Ghost's
toolchain: compiler and library versions differ from his machine.

Proof run: M5B33 built unchanged from main with this toolchain (exit 0;
CIA 2,563,520 B vs Ghost's 2,573,248 B; TitleVersion 38.0.0 by ctrtool).

**M5B34:** exit 0. `jka3ds-M5B34.cia` 2,564,544 B, SHA1
`b4689b4e9108b820a60ad803831e657fc86fa16a`; ctrtool: title
0004000004a4c200, TitleVersion 39.0.0 (39936) — installs over 38.0.0.
ELF self-identifies M5B34; `etcSplitWorker`, `evalSubblockFast` and the
real `g_jkCoreGranted` are in the symbol table. SD unchanged.

## (c) Not done here

- **No Azahar gate.** The cloud can't fetch assets0.pk3/assets1.pk3
  (the Drive connector stops at 10 MB), so boot→menu→creation→BEGIN→MAP
  REACHED was not run. M5B33's own falsifiers (m5b33-gate-note.md) also
  stand for this build.
- **No hardware timing.** The two-core and FASTSEL gains are measured on
  the host only; the ARM11 numbers come from the device.
- Bigger load win still open: the SD-side converted-texture cache
  (lane 7 option A) for repeat loads.

## (d) What the device run should show

1. Everything m5b33-gate-note.md asks (zero Z_Malloc failures, BSPSLOT
   served or absent-by-design, MAP REACHED), unchanged.
2. `ETCSPLIT worker up core=2` (or core=1) once, early in the first load.
3. Worldload time for yavin1 well under B30's 585 s.
4. Texture census near 0 failures; textures look the same as B33's
   would (ETC output is byte-identical to the serial path; FASTSEL is
   equal-or-better per block).
5. Music plays.
