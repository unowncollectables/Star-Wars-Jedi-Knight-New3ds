# M5B22 — Azahar visual gate (CIA boot)

Harness: phase2/scratch/azahar-m5b22-visual/ (installs the CIA,
boots the installed .app — CIA-boot rule satisfied, same as M5B21).
Two builds were gated: the rung changed heads mid-task (see
m5-22-impl.md). Both results are reported; neither is hidden.

## Run 1 — head d4648e82 (NO PACK16): gate travelled the full path

Evidence: scratch/azahar-m5b22-visual/evidence-20261209-023445/

- Stage 1 menu — PASS. Legible menu, clean backdrop, M5B22 tag on
  the bottom panel.
- Stage 2 difficulty — PASS.
- Stage 3 creation — PRESENTS, top screen blown out exactly as
  M5B21 (white panel, empty appearance boxes): 79 TexInit failures
  pre-BEGIN in the log (Claude's M5B21 count: 77 — same seat).
  **Bottom screen FIXED**: M5B21's stage-3 frame is pure white on
  the bottom; M5B22's shows the dark bottom-UI panel with tag and
  KEYS pill. Zero "texture 1: C3D_TexInit 512x256 failed" lines —
  the white-bottom fix's own receipt.
- Stage 4 saber — REACHED, presents (same white panel seat).
- BEGIN receipts: `JK MODELDUMP … freed=19848006` (byte-identical
  to M5B21); `BSPSLOT claim-sized carve taken … size=8153500`;
  `JKBTM state=LOADING`. Load in progress when the run was stopped
  for the rebuild; its death/arrival was not observed. (The run's
  full engine log was not preserved — the gate script clears it on
  the next boot. Frames and the receipts above stand.)

## Runs 2+3 — head a5931072 (FINAL, with PACK16): GATE FAIL at boot

Evidence: scratch/azahar-m5b22-visual/evidence-20261209-025418/
(run 2) and evidence-20261209-030203/ (run 3).

**Two consecutive CIA boots park at the identical point.** The
engine log stops at 188 lines, last line `...skipping ARB glow
shader init`, ~45–50 s after boot — immediately before the
HUNKCENSUS serve that follows that line in M5B21. The Witness
sampler (own thread, still alive) convicts the seat:

```
wp=BEGINFRAME(6) engwp=NONE engframes=0 frames=4 draws=12 gxq=0/65536
```

Four frames ever presented, zero engine frames completed; the main
thread never returns from the first frame-begin after the early
texture uploads. Deterministic across both boots — not a flake,
not contention (a Sam gate ran concurrently throughout Run 1 and
the M5B21 gate without this).

**The last presented top frame is the PACK16'd logo texture
rendered scrambled** — mirrored, vertically striped glyphs
(stage1-menu.png in both evidence dirs). The packed 512×512
RGB565 texture (the first PACK16 receipt: tex=2048) is being
sampled with a layout that does not match how it was stored.

**Claude's own log receipts, read plainly:**
- PACK16 fired: `jkaGL PACK16 rgb565=17 rgba4=0 saved=531328
  bytes` by the park point.
- `C3D_TexInit failed` count: **0** (vs 79 in Run 1 at the same
  stage, 77 in M5B21). The memory half of item 4 works exactly as
  he said — nothing fails to allocate any more.
- But the art that now allocates renders garbled, and the engine
  parks before the menu. Stages 2–5 unreachable; MODELDUMP /
  BSPSLOT / loadpump receipts untestable in this build; the live
  FILES/TIME load panel could not be re-verified (Run 1's bottom
  frames show the panel UI but the load was cut short).

## Verdict

Final M5B22 (a5931072): **GATE FAIL — parks in early init in
Azahar, menu never presents; PACK16 art renders scrambled.**
The regression is isolated to the PACK16 delta by Run 1: the same
rung without it travelled menu → difficulty → creation → saber →
BEGIN → load. Emulator caveat stands as always (Azahar is not
hardware; Nate's hardware is the verdict) — but a deterministic
two-boot park at one line is a build property, not gate noise.
The CIA ships per the Claude rule, with this note alongside.
