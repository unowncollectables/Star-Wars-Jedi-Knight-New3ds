# JK Azahar repro lane — night shift 1 (Dec 4, 2026, ~02:54–03:20 EST)

Question: does Build 15's floor static reproduce in plain Azahar, so the
floor hunt gets a fast loop? Short answer: **the static does NOT
reproduce in Azahar — but the Build 15 `tex2d=0` STATELOG anomaly DOES,
and the harness boots and renders the world in emulation once you boot
it the right way (installed CIA → NCCH, not the .3dsx).**

## Verdicts

| Question | Verdict |
|---|---|
| Does Build 15 boot in Azahar? | **YES, via the CIA route** (see below). Via .3dsx: **NO — libctru heap panic before main()**, root-caused, not a harness bug. |
| Does the world render? | **YES.** academy5 loads (all LOADSTAGE steps), characters placed, ladder phases P-A→P-D cycle indefinitely, FRAME counter past 5357 (guest t=170 s) in run 4. |
| Does the floor show static in emulation? | **NO.** Captured frames (character view, multiple ladder phases) show floor areas as flat black / a solid gold band, phase-dependent — no per-pixel noise anywhere. Hardware's full-static floor is not reproduced by Azahar's HLE GPU. |
| FLOORLOG / TEXLIVE in emulation? | Identical shape to hardware: pre == post == record for tex 2097 (floor) and 2098 (walls); TEXLIVE MATCH on all levels L0–L5 for both. Mechanisms (A) struct-disturbed and (B) memory-stomped stay dead in emulation too. |
| Build 15's new anomaly (`STATELOG unit0 tex2d=0` for the floor batch, where Builds 13/14 showed 1)? | **REPRODUCES in Azahar** — same `tex2d=0` on unit0 for tex 2097 while unit1 shows `tex2d=1`. This one is investigable in the fast loop. |
| Emulator log complaints? | Benign only: no audio device (cubeb), `ptm:sysm ConfigureNew3DSCPU` unimplemented (stubbed, guest continues), update-checker/Vulkan-probe noise. No GPU errors. |

Interpretation: with the layer, the texture record, and the texture
memory all proven identical in both environments, and the *state*
anomaly (tex2d=0) reproducing in emulation while the *visual* static
does not, the static itself most plausibly lives below Azahar's HLE
model — hardware PICA / citro3d emission behaviour, as the floorhunt
decision table's third row anticipated. The tex2d=0 desync, however,
is now a fast-loop target: it reproduces in ~10 min of wall time with
full build15.log evidence, no hardware round-trip needed.

## The .3dsx panic (root cause, proven)

Booting `jka3ds-BUILD15-M3FLOOR-178.3dsx` in Azahar dies ~0.6 s in:

- Azahar log: `Debug.Emulated <Critical> svc.cpp:Break: Emulated
  program broke execution! Reason: PANIC`, exception dialog PC
  `0x0016DBB8`, LR `0x0016D614` (screenshot:
  `scratch/azahar-run/evidence-20261204-080232/shot-1.png`).
- `arm-none-eabi-addr2line` on `phase2/dist/BUILD15-M3FLOOR-178.elf`:
  PC = `svcBreak`, LR = `__system_allocateHeaps`
  (libctru `allocateHeaps.c:42`) — the
  `__ctru_heap_size + __ctru_linear_heap_size > remaining` panic.
- The harness declares 96 MiB heap + 48 MiB linear heap = 144 MiB
  (`phase2/m2/source/main.cpp:179-180`). The CIA's rsf grants that via
  `SystemModeExt: 178MB` on New 3DS hardware. Azahar's homebrew (3dsx)
  loader grants only the standard commit limit, so 144 MiB > remaining
  → panic before `main()`, before any log file is created. The
  subsequent unmapped Read32s at `0x10000000` in the Azahar log are
  just Azahar's exception dump walking regions.
- This is an environment mismatch, not a Build 15 defect. Do not chase
  it as one.

## The working route: install CIA, boot the installed NCCH

Azahar's CLI cannot boot an installed title by name, but it boots an
NCCH `.app` file directly, and the installed title carries its
exheader — so Azahar honours the 178 MB system mode and the heap
panic disappears.

```sh
RUN=~/workspace/jedi-knight-3ds-port/phase2/scratch/azahar-run
# one-time: install into the run dir's virtual NAND/SD (CWD = run dir)
cd "$RUN" && ~/workspace/toolchain/azahar/azahar.sh \
  -i ~/workspace/jedi-knight-3ds-port/builds/jka3ds-BUILD15-M3FLOOR-178.cia
# → "Installed CIA successfully."; NCCH lands at
#   $RUN/user/sdmc/Nintendo 3DS/000…0/000…0/title/00040000/04a4be00/content/3b828d6c.app
# boot it (script stages config + sdmc:/jka/base pk3 symlinks itself):
~/workspace/jedi-knight-3ds-port/phase2/scratch/azahar-jk.sh \
  "$RUN/user/sdmc/Nintendo 3DS/00000000000000000000000000000000/00000000000000000000000000000000/title/00040000/04a4be00/content/3b828d6c.app" \
  --seconds 420 --keys "m:4"
```

For a new build: `azahar -i` the new CIA first (its own title slot),
then boot its `.app`. The .3dsx sibling is a dead end in Azahar for
every 178-profile build — expect the same panic on all of them.

## Runbook (fast loop for later tests)

- Script: `phase2/scratch/azahar-jk.sh` (adapted from Sam's
  `~/workspace/sam-3ds-port/tools/azahar-sam.sh`). Stages:
  portable `user/` dir in `phase2/scratch/azahar-run/`, config copied
  from the known-good B2W2 config (`is_new_3ds=true`, OpenGL/llvmpipe),
  `sdmc:/jka/base/assets0-3.pk3` as symlinks to
  `~/workspace/user-data/jka/base/` (no 1.2 GB copy), dspfirm.cdc
  copied if present. Display :97, GL shims on LD_LIBRARY_PATH.
- Timing: Azahar runs at ~25% speed (status bar: App ~7-8 FPS in the
  character view). Guest timeline: load ≈ 2 min wall, pan/cut ≈ 1 min,
  first full ladder cycle done by ≈ 5 min wall. `--seconds 420` is a
  good default; 600 s worked but the host Azahar was killed right at
  the end of run 4 (concurrent Azahars from the Sam/Jak lanes +
  ~600 MB RSS each — memory pressure, not a guest crash; build15.log
  ends mid-cycle with no error).
- Evidence per run: `azahar-run/evidence-<ts>/` — `build15.log` (the
  harness log from the virtual SD; the primary evidence),
  `azahar_log.txt`, `shot-mid.png` (t/2), `shot-1.png`, `shot-2.png`
  (after optional `--keys`). START = `m` exits the harness.
- Screenshot caveat: X grabs show whatever window is on top — a
  leftover Azahar from an earlier run on the same display polluted
  run 4's `shot-mid.png` with run 3's exception dialog. Check
  `xctl list :97` / process cmdlines before trusting a grab; the
  healthy run's window title reads `Azahar 2127.0.1 | Jedi Knight 3DS`.
- Azahar ignores SIGTERM; the script kills by launched PID. Leftover
  Azahar processes do happen (run 3's binary survived its script) —
  kill leftovers by exact PID after checking `/proc/<pid>/cmdline`,
  never `pkill -f` (the pattern matches your own shell — done it,
  SIGKILLed myself).

## Emulator inventory (what was already on this machine)

- **Plain Azahar 2127.0.1**: `~/workspace/toolchain/azahar/azahar.sh`
  (official AppImage, extracted; runs under Xvfb — no FUSE in this VM).
  GL shims `~/workspace/toolchain/azahar/glshim/`, XTEST injector
  `~/workspace/toolchain/azahar/xctl`, syslibs stash alongside.
- Sam lane's working harness `~/workspace/sam-3ds-port/tools/azahar-sam.sh`
  + baseline doc (Build 14 Sam boots to menu in plain Azahar) — this
  lane's script is a direct adaptation.
- Lotus (Jules' fork) trees exist under `~/workspace/toolchain/lotus*`
  with B2W2 run dirs — **not used**: per project steer, plain Azahar is
  primary and lotus anomalies are harness-suspect.
- No system-installed citra/lime3ds; nothing on PATH.

## Run history tonight

1. `evidence-20261204-075707` — .3dsx boot; Azahar died during startup
   (launcher-session teardown collateral); superseded by run 3.
2. `evidence-20261204-080043` — failed launch: stale `/tmp/.X11-unix/X97`
   socket from run 1's kill made the script skip starting Xvfb; Qt
   "could not connect to display :97". Script fixed (xdpyinfo check +
   stale-socket cleanup).
3. `evidence-20261204-080232` — .3dsx boot, clean capture of the heap
   PANIC (exception dialog screenshot + azahar_log with register dump).
4. `evidence-20261204-080903` — **CIA/NCCH boot, full success**:
   1,996-line build15.log (LOADSTAGE 16→100%, FLOORLOG/TEXLIVE all
   MATCH, STATELOG tex2d=0 reproduced, ladder cycling, FRAME 5357 @
   guest t=170.4 s, FRAMET shape matching hardware's counters),
   live screenshots `shot-live.png`, `live-a/b.png` + top-screen crops
   (`crop-*.png`) showing the rendered character view with no static.

## Files

- Script: [azahar-jk.sh](sandbox://workspace/jedi-knight-3ds-port/phase2/scratch/azahar-jk.sh)
- Run 4 evidence: [evidence-20261204-080903](sandbox://workspace/jedi-knight-3ds-port/phase2/scratch/azahar-run/evidence-20261204-080903) (build15.log, azahar_log.txt, screenshots + crops)
- Run 3 panic evidence: [evidence-20261204-080232](sandbox://workspace/jedi-knight-3ds-port/phase2/scratch/azahar-run/evidence-20261204-080232)
- No existing project files were modified; all scratch lives in
  `phase2/scratch/`.
