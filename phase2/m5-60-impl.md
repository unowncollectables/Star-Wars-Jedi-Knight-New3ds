# M5B60 work record (Dec 25) - not yet a build for Nathan

Work branch claude/project-thread-4pqpfq. Build script build-m5-60.sh (TAG M5B60,
VER 64512 = 63.0.0, same as M5B58-59). Main stays at M5B41. Per the coordinator,
no build is cut or announced until Nathan's m5b59.log is in or he asks.

## What changed (all on the work branch)

- MUSICAHEAD (b3344df): the playing music track is decoded a few frames ahead on
  core 2 by a worker one priority step above the skin worker, woken after each
  sound frame. One recursive lock covers every MP3 entry point (the decoder keeps
  scratch state in globals); the worker only try-locks. Since M5B41 the level
  music is one streamed track, so the worker decodes only bytes already read into
  the disk window and leaves room so ReadFromDisk cannot run past its 20000-byte
  buffer. s_jkMusicAhead 0 turns it off.
- MP3 overlap count per stream (b3344df): mp3code's nsamp (carried from one frame
  to the next) was a global shared by music and MP3 voices, so their output depended
  on decode order. It now lives in MP3STREAM.
- POSECACHE (27031f1): G2API_CollisionDetect keeps the last posed body and reuses it
  only for the same body, game time, LOD, scale, models, surface overrides and every
  referenced bone matrix equal byte for byte. Gore and model removal forget it.
  r_jkPoseCache 0 turns it off; r_jkPoseVerify 1 (test only) poses again and compares.
- Log lines (no behaviour change): SNDSPLIT, MUSICFNV, SPAWNPROF, UIMENUSPLIT,
  NPCSPLIT, CGDRAW.

## Checked in the emulator (Azahar; emulator time is not console time)

- Music: self-made 44.1 kHz stereo 128 kbps test tracks (test-only pack on the
  emulator SD). The first 1,000,000 music bytes after a start hash the same with the
  worker on and off (explore 4 runs, action 2 runs). Track change, map reload, quit:
  clean exit, worker joined. Worker never ran while skin jobs were queued. Main-core
  music time 5.4-6.0 -> 1.8-2.4 ms/frame; lock waits 0.
- The original code pads a timing-dependent bit of silence where a track loops
  (same with and without the worker), so hashes past a loop vary run to run.
- Test fight (devmap yavin1b, god, 4 saber cultists, 10 NPCs): NPC frame 15-26 ms.
  Pmove ~5, saber hit checks 3-14 (mesh collision), AI decisions ~5. Pose reuse:
  4,100+ reuses compared with a fresh pose, 0 differences; re-posing per check
  1.1 -> 0.5 ms.
- yavin1 load: 12 NPC spawns of 60-165 ms each, nearly all skin textures (now from
  the texture pack). In-game menu reload at each map load: 3.0 s, ~2.4 s of it text
  parsing (on hardware in M5B58, UI_menus was 11.0 s of the yavin1 load).
- cgame in the fight: characters 7.3 ms for 7.7 characters, 2.2 ms of it bone
  lookups; left as is, since skipping repeated skeleton setups would change the
  renderer's animation smoothing.

## Next, once m5b59.log is in

- Read EARLYKICK cost and begin waits, TEXPACK/SNDPACK hits, load and save times.
- Decide CPU vs GPU in the slow yavin1b scenes from his numbers; the new log lines
  (SNDSPLIT, NPCSPLIT, CGDRAW) go into the next build to split the CPU side further.
