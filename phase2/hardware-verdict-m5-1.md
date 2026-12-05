# JK M5B1 (combined build) — hardware verdict

**Run:** Nate, Dec 4, 2026 (log `m4boot-b041daee.log`, 5,236 lines).
Build: builds/jka3ds-M5B1.cia — the ONE combined build: M4-7 clamp +
linear texture destinations + the libjpeg enum-ABI fix + the
TAG_TEMP_WORKSPACE arena + quiet screens, loading academy5 through
the client's own `+map` path. Gate record: `m5-1-impl.md` follow-up
section (Gate 1A + 1B PASS on this binary in Azahar). Install note:
the first install attempt was refused as a version downgrade
(installed M4-6 = 6.0.0 vs this build's 5.0.0); Nate deleted the old
title and installed clean — data/saves unaffected (impl addendum).
That item is closed and is not part of this verdict.

**Headline: MAP REACHED on hardware.** The real client booted,
dispatched the static jagame, spawned the server, loaded academy5
through its own path, and reached CA_ACTIVE — then ran in-game
until an unrelated 256 KiB allocation failure ended the session
through Sys_Error (orderly host shutdown, EXIT clean). The
renderer configuration the whole M4 line fought for — clamp +
all-linear — is log-verified live on hardware. The sampled
picture itself is **eyes-open**: Nate sent no photo for this run,
and by class-42 discipline a correct log is not a picture.

## 1. The load — gate numbers, reproduced on hardware

- Boot clean: `APPMEMALLOC limit = 186646528 … MATCHES 178MB
  PROFILE` (line 4). LOADSTAGE ladder 8 → 24 → 40 → 72 → 88%
  (line 1062, common initialization complete). No MENU REACHED
  and no 100% line — this build boots with `+map academy5`
  baked, so the menu is not on the path (identical shape to
  Gate 1A).
- DISPATCH: `Sys_LoadSPGameDll("jagame")` → static jagame,
  dllEntry / vmMain resolved on the game handle (lines
  1082–1084).
- **`M5 MAP REACHED state=7 frames=4` (line 4896)** — CA_ACTIVE
  on hardware, with the STACK watermark line after it (4897).
- Post-load zone dump (4898–4941): **live 21,255,734 B
  (20.27 MB) in 4,327 blocks; peak 34,238,997 B (32.65 MB)**.
  Gate 1A on the same binary: 21,255,888 B / 4,277 blocks /
  34,239,151 B. Deltas: −154 B live, −154 B peak, +50 blocks —
  the load is deterministic to within one small block's
  bookkeeping. The completed-load peak (32.65 MB) sitting
  BELOW rung 0's CM-probe-only 39.33 MB is now confirmed on
  hardware as well as at the gate.
- **Sound census: 936** CG_S_REGISTERSOUND calls (line 4942) —
  byte-exact with the gate (null backend, `s_initsound 0`, as
  designed for this rung).
- In-game life after the load: status reports climb to
  frames=1905 at elapsed 220,151 ms with real world traffic
  (final windows: ~15,363 submits, ~1.28M verts, fetchVerts
  matching); `presents=2018` at shutdown. Reported fps climbs
  monotonically 0.8 → 8.7 across the reports — the early
  reports are load-contaminated and the run ended before any
  steady state, so **no in-world fps claim** is filed from
  this run.

## 2. Renderer — clamp + linear, first hardware reading

- **CLAMP lines: 171** (gate: 168). The M4-5-watched font
  texture is among them: line 4947 — `CLAMP tex=2083
  maxLevel=0 at first bind (allocLevels=6 … data=0x14ac1700)
  — load-time bytes untouched, no rebuild`. The clamp pins
  the sampler on the load-time allocation, exactly as
  designed; nothing is re-uploaded.
- **VRAM builds: 0.** The storage census of the whole log is
  394 texture-build lines, **every one `storage=linear-mipmap`**;
  the token VRAM appears nowhere in the run. M4-6's run had
  29 VRAM builds through the route M4-6 convicted; this build
  has no live VRAM route at all, so the M5-line VRAM witness
  item is moot unless a VRAM path is ever reintroduced.
- **Rebuild/demote traffic: zero events.** The only two
  demote/rebuild grep matches in 5,236 lines are the boot
  annotation (line 13) and the CLAMP line's own "no rebuild"
  wording (4947). The demote design is gone from the run, not
  merely unused.
- **TexInitMipmap failures: exactly 100 on hardware** — the
  same count as the emulator gate. **The disclosed
  degradation is NOT an emulator-model artefact.** The
  shipped 96/48 split declares a 48 MiB linear heap in the
  build itself; the hardware grant (186,646,528 B) does not
  enlarge the app's own declared linear heap, so the span
  saturates at the same place with the same ~100 small
  textures failing init (first at tex 2215, line 2369). Those
  surfaces render unbound. Closing this is now a concrete
  next-rung item with the impl record's two named routes:
  the 96/64-class heap split (a hardware-first experiment —
  this run proves the hardware side is where it must be
  tried, since Azahar's 144 MiB ceiling cannot host it) or
  GL-layer texture-demand reduction.
- TexSub: `texSubApplied=0 texSubDropped=0 texSubFrozen=0`
  in every status report — there is no cinematic traffic on
  this boot path (com_bootlogo 0, direct map boot), so
  dropped=0 is satisfied trivially; nothing was submitted.
- Tail behaviour worth one line: the session's late texture
  traffic includes the layer's beyond-chain mip drops
  (tex 2566–2568, levels past the allocated chain dropped
  with a log line) — pre-existing layer behaviour, visible
  here in the post-load texture stream, not a new defect.

## 3. How the session ended — Sys_Error, not a crash, not START

The run did **not** end voluntarily: there is no START input
and no exit ladder anywhere in the log. After the last status
report (line 4975), amid continuing post-load texture uploads,
the engine hit:

- Line 5177: **`Z_Malloc(): Failed to alloc 262144 bytes
  (TAG_TEMP_PNG)`** — a 256 KiB temp allocation. The failure
  zone dump shows live 21,350,100 B in 3,353 blocks with the
  peak unchanged at 34,238,997 B: the zone was nowhere near
  exhausted. Z_Malloc wraps libc malloc, so this failure is
  heap-side (main-heap state at that instant), and the log
  names no requester beyond the tag — TAG_TEMP_PNG is the
  PNG loader's temp tag, but no filename or callsite is
  printed. **Recorded as a named next diagnostic, not a
  conviction:** filename/callsite inside the PNG temp path
  at ≥256 KiB + a mallinfo snapshot at the failure — the
  same instrument that convicted the JPEG branch.
- During CL_Shutdown the same allocation failed again
  (`SYS-ERROR: (Repeat)`, line 5229), Sys_Error propagated,
  and the client loop returned with `trigger=Sys_Error`
  (5233). The host then shut the GL layer down in order
  (`M4 host: GL layer shutdown begin/done`) and wrote
  **`JKA3DS tag=M5B1 EXIT clean` as the file's last line
  (5236)**.
- So: no svcBreak, no panic, no truncated tail — an engine
  error the host absorbed into an orderly shutdown. Class
  44's voluntary path remains M4-5-proven and was not
  exercised here; this run adds the error-exit data point,
  and the parked branch is still unexercised.

**Crash dumps 00000032/33 (uploaded in the same batch):** this
log contains no dump reference and ends with the full
shutdown ladder + EXIT clean marker. A crash severe enough
to produce a Luma dump would not have written those lines.
On this log's evidence the two dumps do **not** belong to
the M5B1 run; the Sam verdict crew is parsing them against
the batch's other runs.

## 4. Scoreboard for the rung

| Item | Gate (Azahar) | Hardware |
|---|---|---|
| MAP REACHED / CA_ACTIVE | yes | **yes (4896)** |
| Zone live / peak | 21,255,888 / 34,239,151 B | 21,255,734 / 34,238,997 B |
| Sound census | 936 | **936** |
| CLAMP lines | 168 | 171 |
| VRAM builds | 0 | **0** |
| Rebuild traffic | 0 | **0** |
| TexInitMipmap failures | 100 | **100 — real, not an emulator artefact** |
| Exit | voluntary START, clean | **Sys_Error (TAG_TEMP_PNG alloc), host EXIT clean** |
| Z_Malloc failures | 0 | 1 tag, 2 firings (session + shutdown repeat) |
| Photo / eyes | n/a | **none sent — eyes-open** |

## 5. What this verdict does and does not settle

Settled: rung 1's payload exists on hardware — the client's
own map load completes into CA_ACTIVE with gate-matching
memory and census numbers; the clamp + linear renderer
configuration is live and rebuild-free; the JPEG fix and the
workspace arena held through a full load (no TEMP_WORKSPACE
failure anywhere in the run — the tag that killed the
original gate never fires).

Open, in order: (1) the **eyes verdict** — menu legibility
and in-world texture appearance under clamp+linear wait on
Nate's photo of a run of this build (no retest ask: it folds
into the next run's passing checks); (2) the **100 failed
texture inits** — heap-split experiment or demand reduction,
next rung; (3) the **TAG_TEMP_PNG alloc failure** — filename
+ mallinfo diagnostic, named above; (4) in-world steady-state
fps, unmeasured here.

## Addendum (Dec 4, 2026) — eyes evidence: Nate's photo of this run

§5 item (1) said no photo was sent; one was. Photo:
`78E66976-…-photo-CBAC0D62-….jpg` (Nate's Mario-edition unit,
in-game during this run — the bottom screen's status line reads
"In game - academy5", the HStatus quiet-screen path naming the
CA_ACTIVE state exactly as designed; the photo therefore predates
the §3 Sys_Error ending).

**What the top screen shows:** a mostly black in-world frame. A
diagonal dotted line of small bright lights recedes up-left in
correct perspective; one bright white square sits mid-frame (a
second at the screen's top-left corner); yellow-lit geometry
shows at the lower right. No textured architecture is visible
anywhere in the frame — no wall, floor or trim surface reads as
sampling a texture.

**What it establishes:**
- The client is rendering real in-world geometry from a 3D
  viewpoint (the light strip's perspective recession is not a
  menu or 2D state), with some bright/emissive-class elements
  drawing.
- The quiet-screen contract holds in-game: one status line,
  nothing else on the bottom screen.
- Textured world surfaces are absent in this frame, which is
  *consistent with* the §2 failed-init cost — it does not by
  itself prove that explanation (below).

**What it cannot establish:**
- Per-surface attribution. This build logs no per-frame bound-
  texture census, so no individual black surface in the photo
  can be tied to a specific failed texture.
- Whether textures that DID initialise sample correctly in-world.
  The M4-6 lesson was about VRAM *destinations*; this build is
  all-linear, so a sampled-black fault here would be a different
  mechanism — and this single dark viewpoint cannot separate
  "surface's texture never initialised" from "initialised but
  sampled black" from "genuinely dark/unlit surface". The bright
  elements cut both ways: they prove some textured/bright
  content lands, but light fixtures are exactly the class most
  likely to draw through emissive or fallback paths.
- Anything about other viewpoints, later frames, or feel.

**The failed set, from the log (rung-2 census):** all 100
TexInit failures sit in one window inside LoadWorld (tex
2215–2328, log lines 2369–2653; MAP REACHED is line 4896) —
i.e. they are the *load set*, predominantly the world's own
textures, not the menu set (built earlier, all OK) and not the
post-load streamed set (tex 2329+, which succeeded in reused
space). Composition: 6× 512×512, 2× 256×256, 63× 128×128,
11× 64×64, 8× 32×32, 10 smaller — 14.54 MiB of mip chains, the
128×128 class dominating by count as world surfaces at picmip 1
do. Cumulative texture storage built by MAP REACHED: 57.88 MiB
in 381 textures against a 48 MiB linear span.

**Falsifiable prediction for the rung-2 photo.** Rung 2 targets
TexInit failures = 0. In the same spawn view, the architecture
that is black here — walls, floor, trim — should then read as
textured Yavin academy surfaces, while the elements that already
draw (the light strips, the bright squares, the yellow-lit trim)
stay as they are. If rung 2's run logs 0 failures and the same
view is *still* black architecture, failed-init does not explain
this photo, and in-world sampling under the all-linear policy
becomes the open investigation in its own right. The comparison
is deliberately whole-frame: it needs no per-surface census to
judge.
