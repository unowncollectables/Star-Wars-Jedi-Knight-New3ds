# M5B39 (44.0.0) - load-time cuts from the M5B37 hardware stamps

Built Dec 16 on top of M5B38. Not run on hardware yet.

## What the M5B37 log showed
- Reading from the pk3s ran at roughly 0.8 MB/s: the 11.8 MB `_humanoid.gla`
  took 13-17 s and each ~1.3 MB player model about 6 s. minizip reads through
  newlib `FILE`, whose default buffer is about 1 KB, so a big read became
  hundreds of small card reads.
- At the menu-to-level switch (MODELDUMP) every model was freed, then the
  humanoid GLA and five of the six `jedi_*` models were read again in the level.
- A 35-38 s gap with no log lines sits between the end of renderer init and the
  first menu line. M5B38's LOADSTEP timers (kept here) name which init step it is.

## Changes
- **PK3READ** (`m4/minizip/ioapi.c`, now a real file, was a symlink to OpenJK):
  read-only zip streams get a small wrapper. The `FILE` is unbuffered; reads of
  8 KB or more go to the card in one call; smaller reads come from a 32 KB
  read-ahead window. Seeks are logical and only reach the card when the
  position really changes. Write streams pass straight through.
- **MODELKEEP** (`m4/rd-vanilla/tr_model.cpp`): at MODELDUMP, model binaries
  that live in pin-free memory (the BIGSLOT block or the hunk arena, checked by
  the new `JK_ZoneIsPinFree` in `z_memman_pc.cpp`) are kept; the rest are freed
  as before. At level-load end, unused kept models are freed by the stock
  `RE_RegisterModels_LevelLoadEnd(qtrue)` pass before the normal one.
  Log line: `M5B39 MODELKEEP kept=... keptbytes=...` and `levelend freed=...`.
- **GLMHUNK cap** raised from 10 MiB to 11.5 MiB so all six player models fit
  in the hunk arena and can be kept.

## Expected effect (not measured)
Up to about 13-17 s saved by not re-reading the GLA, about 20+ s from not
re-reading the player models, and every other pk3 read should be several
times faster.

## Risks
- Keeping models holds hunk memory across the switch; if the level then runs
  short, the log will show hunk failures near MODELKEEP.
- The read wrapper changes how every pk3 byte is read; a bug there would show
  as pk3 open or unzip errors early in boot.
