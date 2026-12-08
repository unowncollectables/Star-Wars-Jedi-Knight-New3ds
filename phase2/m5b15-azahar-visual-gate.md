# STAR WARS JEDI KNIGHT — M5B15 Azahar visual gate

**Binary gated:** `builds/jka3ds-M5B15.cia` (20.0.0, TMD
parse-back verified), installed into a fresh virtual SD and
booted as the installed NCCH, plain Azahar 2127.0.1 — the
real user path, per the standing gate standard.
**Evidence:** `scratch/azahar-m5b15-visual/evidence-runB-014253/`
(manual run 1), `evidence-runA2-055627/` (clicktest runs +
the two deterministic death logs), `evidence-runB2-060804/`
(manual run 2). Harness: `scratch/azahar-m5b15-visual/`
(gate.sh + drv.sh).

## Verdict — HOLD. The gate does not clear.

| Stage | Result |
|---|---|
| 1. Boot → menu legible | **PASS** (`stage1-menu.png`, `a2-stage1-menu.png`: logo + NEW/LOAD/CONTROLS/SETUP legible; MENU REACHED) |
| 2. NEW → difficulty select | **PASS** (`stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI/JEDI KNIGHT/JEDI MASTER/BACK/EXIT/NEXT legible; reached by keyboard A and by clicktest tap) |
| 3. Creation driven THROUGH NEXT | **DRIVEN — then DIES mid-load.** NEXT activates by touch for the first time in the programme (see F4/F3 proofs below); the character menu's assets stream in (`models/players/jedi_tf/face.png`, IMAGESLOT serves) — and the load then dies deterministically at a memory wall (see "The wall"). No creation frame could be captured: the menu never presents before the fatal allocation. |
| 4. yavin1 load leg | **NOT EXERCISED** — blocked at stage 3's load. |
| 5. In-game frames | **NOT EXERCISED** — blocked at stage 3's load. |

**The build is NOT delivered.** The ship condition (clear
through stage 5, or name an Azahar-unexercisable stage with
its exact reason) is not met: the stage-3 blocker is **not
proven emulator-only** — see "The wall" for why it may be
real on hardware too.

## F4 — CONVICTED and FIXED (the gate's headline)

The M5B14 gate's hypothesis (seam estimate desync) was
incomplete. A gate-only probe twin (M5B15U, prints inside
`_UI_MouseEvent`/`_UI_KeyEvent`) caught the mechanism
red-handed on a live NEXT tap:

```
UIPROBE mouse d=(-3576,-3640) cursor=(0,0) menu=newgamefirstMenu focus=medbut rect=(225,243,190,40)
UIPROBE key=141 down cursor=(0,0) menu=newgamefirstMenu focus=medbut rect=(225,243,190,40) type=1
```

`Sys_QueEvent` **merges consecutive SE_MOUSE events**
(upstream `sys_event.cpp`, the build's copy byte-identical):
two deltas queued in one frame fuse into their sum. The
first M5B15 tap queued its −4096 slam and its +520/+456
target delta in the same `IN_Frame` (TapBegin + TapService);
they fused to (−3576,−3640), the cursor sat at (0,0) when
the click was hit-tested, and nothing fired. The same merge
is sufficient to explain M5B14's total click death (any
positioning delta sharing a frame with another seam mouse
emission lands off-target).

**Fix:** the staged tap queues strictly **one stage per
`IN_Frame`** (slam → exact delta → A_MOUSE1 down → up), and
`Com_Frame`'s `IN_Frame → Com_EventLoop` alternation drains
each before the next queues. Touch-down queues nothing.

**Proof (final ship binary):**
- Clicktest run A2: step 1 tap (101,224) → difficulty
  (submit census jumps, difficulty textures load); step 2
  tap (520,456) → character assets stream
  (`jedi_tf/face.png` et al.). Two consecutive
  touch-activated menu transitions — the chain the last two
  rungs could not produce once.
- Manual run B2: a human-driven tap on NEXT produced the
  same transition (TAP lines + `jedi_tf` serves).

## F3 — CONVICTED (M5B14) and FIXED

Fix = arbitration, not relocation (the all-menu census in
`m5-15-impl.md` §2 proves no in-strip slot is free of some
menu's controls): the pill owns no touch hitbox outside the
KEYS surface; SELECT toggles KEYS in non-game states.

**Proof (manual run B2, ship binary):**
- SELECT → `JKBTM state=KEYS` (log line 1035); SELECT
  again → `JKBTM state=MENU` (line 1037).
- A tap at tp (272,228) — the centre of the OLD pill
  hitbox, inside NEXT's rect — produced a staged tap with
  `target=(544,456)`, **no** KEYS toggle, and the creation
  transition (character assets). Under M5B14 this exact tap
  toggled KEYS and went nowhere (gate F3).

## The wall — stage 3's load dies on memory, deterministically

Three reproductions (two clicktest, one manual), same
shape: the creation asset load dies at
`Z_Malloc(): Failed to alloc 225963 bytes (TAG_FILESYS)`
(arm A) with the shutdown census reading
**`LINEAR free=2176`** (of 48 MiB) and total commit
185,843,712 B. The etc= arm-B boot dies earlier at the
367,619 B `jedi_tf/face.png` read (arm B builds RGBA8 by
design — it is not a footprint reduction and acquits
nothing).

What the logs establish:
- Post-carve linear free is **11,363,328 B** (MAPGLA
  11,534,336 + IMAGESLOT 8,388,608 + MUSIC 12,582,912
  carved from 48 MiB). Boot → menu → difficulty → creation
  consumes all of it.
- The FSSLOT served **once** in the arm-A run; **21
  busy-fallbacks (17.9 MB) and 27 arena misses (25.9 MB)**
  — 43.7 MB of FILESYS reads took the libc/zone route.
  The container built for exactly these reads is
  effectively not functioning for this load profile
  (single-slot contention: "a band read already holds the
  slot"), and the fallback route's allocations are where
  the zone dies.
- **Why this is not filed as emulator-only:** M5B13 —
  whose layout left ≈24 MB post-carve linear free (no
  music carve) — completed creation on Nate's hardware
  (its run died later, in the yavin1 load). M5B14's music
  carve halved that headroom, and M5B14 never reached
  creation anywhere (gate-blocked at input, never
  delivered). The creation leg's appetite was therefore
  never measured against the M5B14+ layout until this
  gate. Whether the residual is Azahar texture inflation
  (15 ETC→RGBA8 fallbacks counted — too few to carry the
  whole 11 MB) or a real layout/container defect is
  **undecidable from the emulator seat**, and the
  M5B13-vs-M5B14 arithmetic points the wrong way to wave
  it through.

**Routed next step (not this rung):** a layout/container
lane — (i) make the FSSLOT actually serve the menu/creation
band (multi-slot or re-entrant band reads), and/or
(ii) re-price the music arena against the creation leg's
measured appetite (the M5B14 funding paper's fallbacks),
then re-gate. This is a real fix with its own brief, not a
passenger on an input rung.

## F1 — menu backdrop rainbow confetti: STILL OPEN

Present in every frame of every run of this gate
(`stage1-menu.png` and all difficulty frames), identical
in character to M5B14's F1. The etc= arm-B boot — the
designed discriminator — is **inconclusive for F1**: arm B
died at the same memory wall before any backdrop
comparison could be drawn, and arm A/B backdrop frames are
indistinguishable confetti. F1 remains an open finding;
its discriminator must be re-flown on a build that
survives the menu (the wall fix above unblocks it).

## F2 — bottom screen pure white in Azahar

The bottom screen is pure white in every Azahar frame of
this gate, as in M5B14. This rung's counters separate the
draw path from the presentation: the periodic frame line
reads **`btmDraws=9 btmTransfers=9`** at the menu (draws
fire on state changes; the count is stable across a long
menu idle, as designed) — the module DOES draw and DOES
transfer in Azahar.

**DECIDED — emulator-side presentation artifact.** The
`btmframe` twin (M5B15F, the bottom hook forced to draw
every frame) ran the menu with
**btmDraws = btmTransfers = 101,213** over 101k frames
(and 2,781/2,781 in the screenshot run,
`evidence-runF-071325/f-menu-bottom.png`): the bottom
screen is **still pure white**, while the top target —
same citro3d transfer machinery, drawn every frame in
both builds — presents correctly in the same emulator.
Draw cadence is acquitted, the draw+transfer path is
proven live by counters, and the only remaining seat is
Azahar's presentation of the bottom target, which never
lands. F2 is therefore filed **emulator-only**, with the
proof above. Hardware has never seen this UI either
(M5B14/M5B15 undelivered); the standing H1–H3 photo items
remain the first real-world reading whenever a JK build
next ships.

## Named partials / environment notes

- The bottom-state discriminator printed its known F5
  artifact again (a spurious `JKBTM state=CREATION` during
  menu idle, runs B/B2) — advisory only, as filed at
  M5B14.
- Environment (F6 class): the runtime killed several
  background jobs mid-gate (SIGTERM); two Azahar instances
  coexisted briefly and one screenshot caught the wrong
  (game-list) window; one late keypress leaked into
  Azahar's list filter after the guest died. All gate
  conclusions above rest on log lines + frames that were
  verified against the live window at capture time.
- The witness streamed its file channel throughout
  (`JK/15 W31HEAD … build=JKA3DS-M5B15`); the network leg
  in Azahar reports `errno=13 (Permission denied)` on the
  first send — the M5B14 NETERR fix printing honestly, as
  designed (Azahar soc:U; not a build defect).
