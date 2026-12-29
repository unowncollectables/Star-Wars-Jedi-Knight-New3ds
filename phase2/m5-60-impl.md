# M5B60 work record (Dec 25) - the build for Nathan

Work branch claude/project-thread-4pqpfq. Build script build-m5-60.sh (TAG M5B60,
VER 64512 = 63.0.0, same as M5B58-59). Main stays at M5B41. Built Dec 25 16:43Z
after Nathan's 15:38Z ask ("push the fps and ms and stutter for us then up the
sensitivity or take the control scheme from my sam port"). He played M5B58, so
M5B59's pieces (EARLYKICK, TEXPACK, SNDPACK, WRITEBUF) reach a console for the
first time in this build.

## Second half (Dec 25 afternoon): stutter and aiming

- STICKTURN (sys_3ds_input.cpp): M5B13-59 moved the view a fixed step per
  frame at full C-stick push (36 mouse units = 3.96 deg at sensitivity 5), so
  turning was ~67 deg/s at 17 fps and slower when the frame rate fell. Now in
  game: rate x time since the last read, signed-square curve over the travel
  past the deadzone (full push = reading 136), fractions carried, gap capped
  at 100 ms. in_stickTurnRate 180 = deg/s at full push at sensitivity 5; the
  game's own Options > Controls > Mouse/Joystick > Mouse Sensitivity (cvar
  sensitivity, 2-30) scales it (2 = 72 deg/s, 30 = 1080). Menus keep the old
  per-frame cursor. Sam's stylus aim styles were not taken: Jedi's bottom
  screen is the weapon/Force grid and SELECT is quicksave/quickload; no button
  moved.
- LOGWRITER (harness_log.cpp): M5B58 hardware: 4415 ms in 87 log flushes
  (~51 ms each), on the game thread, up to every 2 s in play (every button
  change logs a line). Lines now go to a 64 KB front buffer; a writer thread
  (same core, one priority below) writes it at most every 2 s. Urgent lines
  and a full buffer still write on the logging thread. LOADPROF line shows
  how much a logging thread waited.
- UNZDUP (unzip.c + files.cpp): a "unique" pk3 open (music streams, video,
  S_FileExists) ran unzOpen, which re-reads the pk3's end twice in 1 KB steps
  to find its directory: ~110 ms per open in the emulator. Now a copy of the
  open pk3's state with its own file stream. S_FileExists uses
  JK_FS_FileExistsQuick. MUSICREWIND: a track looping onto itself seeks its
  open file to 0. Music loop pause (emulator, 12 s test track): 290 -> 29 ms.
  yavin1b load 32.1 -> 28.8 s (emulator).
- MKDIRCACHE (sys_3ds.cpp): folders seen to exist are not mkdir+stat'ed again
  before each file write (FS_Rmdir forgets the list). Save file open 184 -> 33 ms
  after the first (emulator).
- SLOWFRAME (client_boot.cpp, common.cpp, sv_savegame.cpp): a frame over 70 ms
  and 1.8x the running average gets one line (at most one per 30 frames, with
  a count of those skipped): game, server, client (scene, sound), GPU wait,
  frame-cap sleep, input+commands, untimed; renderer sections; file reads,
  image work, shader parse, sound and model registration, log waits, save
  writes. FRAMEHIST fixed: it divided osGetTime ms by 1000.
- KICKAB: 3rd, 9th and 15th 10 s windows of play run with r_jkEarlyKick 0;
  "M5B60 KICKAB" lines say which.
- Log lines kept: MUSICLOOP (one per loop), SAVESPLIT/SAVECREATE (one per
  save), SNDSLOW (sound loads over 40 ms in play, first 64), UIPARSEPROF.

### Emulator findings this round (not console numbers)
- Autosave at level entry ~500 ms -> ~360 ms: file create 218 -> 61-118 ms;
  writing the level ~250 ms (entity data, not changed).
- First play of some sounds 40-260 ms each (bird ambience, footsteps, saber
  hum), nearly all CPU in loading, little file reading. SNDPACK saves them at
  the next level load, so later plays read them ready; first plays are unchanged.
- Menu reload at map load (ingame 3.1 s emulator): tokens 39 ms; item keywords
  background 677 ms (326 menu pictures), action 305, asset_model 314,
  model_g2skin 247, mouseEnter/Exit 290. Not cut this round.
- Character movement (Pmove ~4.5 ms for 10 NPCs) not cut this round.
- Final fight check (devmap yavin1b, 4 saber cultists, 10 NPCs): clean exit,
  KICKAB windows ran, EARLYKICK cost 0.48 ms/frame (emulator), log waits 4 ms
  over the whole run.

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
