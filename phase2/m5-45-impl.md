# M5B45 implementation record (50.0.0)

Base: M5B44 (1911e0e). Build script: phase2/build-m5-45.sh.

## M5B44 on hardware (Nathan, Dec 18; log m5b44.log, Luma dump crash_dump_00000050.dmp)
- Boot, menu and the full yavin1 load: map reached about 186 s after boot started loading. No JPEG skips, no memory failures.
- In game: the opening text crawl (menu/video/tc_english.tga, music/cinematic_1.mp3, the 7 MB unpack that killed M5B41 now streams), then the intro video at about 12 fps.
- Luma crash the moment the cutscene ended. Dump: ARM11 core 0, data abort, DFSR 0x5, FAR 0x174, PC 0x299b98 in CFxScheduler::AddScheduledEffects (FxScheduler.cpp:1403), r7 (effect->mEntNum) = -1, so cg_entities[-1].gent was NULL and gent->ghoul2 faulted.
- Cause: SScheduledEffect::mBoltNum is a plain char. ARM's char is unsigned, so "mBoltNum = -1" stores 255 and "mBoltNum == -1" never matches. Every delayed, non-bolted effect went down the bolted branch with entity -1. On x86 char is signed, which is why stock OpenJK never hits it.

## Changes
- Makefile: -fsigned-char for every engine and renderer file, matching the x86 builds OpenJK is tested on. Checked in the disassembly: the compare is now ldrsb + cmn #1.
- FxScheduler.cpp vendored: range and NULL guards on the bolted-effect entity and the looped-effect entity.
- client_boot.cpp: the in-game A/B windows (async FrameBegin, r_lodbias/r_lodscale every 10 s) are behind JK_INGAME_AB, off by default. The r_lodbias change made the engine rewrite openjk_sp.cfg to the SD card every 10 s in play.
- Texture cache off by default (cvar renamed r_texcache_on, default 0). M5B44 saved 2.5 MB in 47 s (~55 KB/s) on Nate's card even with direct FS writes, then hit the write budget. bad=444 at level end (stale or unreadable files) is unexplained; with the cache off it costs nothing.
- SDPROBE: one 128 KB write and read at boot, logged with LOADPROF. Azahar: 3.9 MB/s write. On hardware this tells us whether the card itself is slow.

## Checked
- Builds clean (same warning count as M5B44).
- Azahar with no game data: boots, probe runs, commit 177.3 of 178 MiB, clean exit on "Couldn't load default.cfg".
- Not checked: anything past the cutscene on hardware.
