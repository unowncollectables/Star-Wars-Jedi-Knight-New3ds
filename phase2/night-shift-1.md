# JK Night Shift 1 — Dec 4, 2026

Coordinator start: 02:41 EST (Nate's order). Sam-style autonomous mode:
no check-ins, quick Azahar tests authorized (~1 min, targeted), hardware
remains the final verdict. Build 15 (M3 floor re-assert + load bar) is in
Nate's hands; his build15.log + floor photo had NOT landed at shift start.

## Queue state at start
1. FLOOR — waiting on Build 15 hardware evidence. FLOORLOG pre/post +
   TEXLIVE decide: struct disturbed (name the field; find the writer or
   keep re-assert on evidence) vs memory stomped (hunt the writer via
   allocation map) vs both clean (fault below layer; register capture /
   minimal repro). Decision table: m3-floorhunt-build15.md.
2. PERF — character view ~72 ms/f after Build 14 (from build14 FRAMET:
   ghoul2 ~52-56, g2surf ~17-19, ldrawT ~13.8, lfetchT ~17.3 @100%
   fast path, g2flush ~34). Target class: pan's ~22 ms/f. FRAMET is
   the scoreboard; no claim without counters.
3. M4 — harness -> real OpenJK client boot toward its own menu/main
   loop on our GL layer; worker-thread 1 MiB stack + load-bar stages
   carry over. Data: ~/workspace/user-data/jka -> sdmc:/jka/base/.
4. HOUSEKEEPING — numbered builds, CIA + card in builds/, push
   code/docs per build (snapshot method), work log updated.

## Iterations
- 02:41 shift opened. Lanes dispatched in parallel: floor pre-hunt
  (source audit for C3D_Tex struct writers / allocator hazards ahead
  of Nate's log), perf audit (FRAMET-driven, code-level), M4 scoping
  (OpenJK client boot path vs harness divergence map).
- M4 SCOPE LANDED (night-shift-m4-scope.md): menu reachable with no
  map/server/cgame — CL_Init -> CL_InitRef -> CL_StartHunkUsers
  starts renderer, sound, UI in that order; UI statically linked in
  SP engine. M4-1 milestone = real openjk_sp on the worker thread
  through Com_Init/CL_Init to its own main menu on our GL layer,
  load bar at named stages, >=300 Com_Frame iterations in
  CA_DISCONNECTED, D-pad/A nav, clean exit. 11 of 23 seams missing
  (platform sys set, 3 static-link DLL dispatches, real OS FS layer
  — pk3fs must NOT be stretched, HID input queue, null sound +
  OpenAL/EAX excision, console backend, UI first-proof at 400x240,
  StringEd, persistence, net stubs, cinematic suppression).
  R1 RISK: Com_Error throws int; renderer built -fno-exceptions with
  longjmp ri.Error — an Error bridge is a mandatory M4-0 design
  item with a host test. Stack watermarks must bracket Com_Init too
  (1 MiB was sized for the renderer load path only).
- PERF PLAN LANDED (night-shift-perf-plan.md): Build 14 frame closes
  with no unexplained mass (g2flush 34.3 ~= ghoul lfetch 16.3 +
  ldraw 13.2 + shade 3.3 + lemit 0.4). Top candidate: INDEXED
  UNIQUE-VERTEX submission — 23,925 indexes reference only 6,497
  unique verts (3.68x refetch) + a second 1.05 MB memcpy in
  drawChunks; batches are batch-local (<1,000 verts) so a u16 index
  buffer via C3D_DrawElements is safe; est -21 ms (lfetchT
  17.3->~4.6, ldrawT 13.8->~5). #2: r_lodbias=1 A/B preseed, -8..-16
  (fidelity trade, flagged). #3: fetch micro-fix (fetchVertexFast
  NOT inlined in the Build 14 ELF — real bl per index; ~182 KB
  source working set vs 32 KB L1D) + fetch directly into VBuf.
  Stage collapsing and flush repositioning closed DEAD with
  evidence. Honest ceiling: provable stack lands low-30s ms, not
  22 — pan floor is ~19-22 (present ~11) before any character.
  Implementation lane dispatched for #1+#3 as an UNNUMBERED
  candidate (floor verdict owns the next build number when Nate's
  Build 15 log lands).
- 02:53 Nate: shift window confirmed to 07:00 EST; crew size MAXIMUM.
  BUILD 15 VERDICT FILED from his log+photo: floor STILL static;
  FLOORLOG pre==post==record (2097+2098); TEXLIVE MATCH L0-L5 both
  textures => mechanisms (A) and (B) BOTH DEAD. LOADSTAGE present.
  NEW ANOMALY: Build 15 STATELOG shows unit0 tex2d=0 for the floor
  batch where Builds 13/14 showed tex2d=1 (tevStage treats tex2d=0
  as unusable->passthrough; whether cause, extra regression, or
  measurement change is lane F2's question).
  CREW AT MAXIMUM — lanes now running: floor pre-hunt (closing),
  perf implementation (indexed unique-vertex candidate), F1 floor
  shader-script trace, F2 tex2d/state-desync audit, F3 TEV/vertex-
  attribute audit, Azahar repro setup, M4-0 error-bridge design +
  host test, docs (verdict filing + morning-report skeleton).
- DOCS LANE DONE: Build 15 verdict filed in hardware-verdict-build7.md
  (+ work-log entry): floor still static; FLOORLOG pre==post==record;
  TEXLIVE MATCH L0-L5 (2097+2098); (A)/(B) DEAD; load bar log-side
  OK; LoadWorld 17,535 ms, 1,643 frames, EXIT CLEAN. Morning-report
  skeleton created at night-shift-morning-report.md (floor section
  filled; perf/M4/builds/test sections placeholdered for 07:00).
- PERF IMPL DONE (night-shift-perf-impl.md): indexed unique-vertex
  submission + fetch force-inline/single-unit + fetch-direct-into-
  VBuf implemented in gl-layer (gl_draw.c/gl_core.c) + harness A/B
  (indexedOpt alternates per window; FRAMET gains lfetchUniq).
  HOST VERIFICATION BIT-EXACT across 10 scenarios (indexed streams
  expanded and cmp-identical; dedup live: 3,000 idx -> 880 unique).
  Unnumbered candidate CIA built (scratch/perf-candidate/). Expected:
  lfetchT 17.3->~5, ldrawT 13.8->~5, character wall ~72->~48-51.
  NOTE: changes are IN THE SHARED TREE (default ON, A/B-switchable);
  the next numbered build carries them unless the floor lane needs
  isolation — A/B windows preserve attribution either way.
- F2 TEX2D VERDICT (night-shift-floor-tex2d.md): REAL REGRESSION,
  Build 15's LoadScreen disables GL_TEXTURE_2D on both units
  (main.cpp:271-274) and restores neither; renderer never re-enables
  unit0 (GL_SetDefaultState is one-shot at init; DrawMultitextured
  re-enables unit1 only) => unit0 tex2d=0 / unit1=1 in all 13
  STATELOGs. tevStage passthrough => tex 2097 NEVER SAMPLED in any
  Build 15 phase: the re-assert's visual test is VOID (FLOORLOG/
  TEXLIVE struct+memory verdicts stand). Nate's photo (t=90.7s) is
  a P-D window: stage1 samples the LIGHTMAP atlas at diffuse-range
  coords -> tiled atlas mosaic ~= the static he photographed.
  BUILD 16 FIX #1 (queued): LoadScreen save/restore tex2d per unit
  (or stop disabling). Builds 13/14 P-B static remains F1/F3's case.
- F1 SHADER VERDICT (night-shift-floor-shader.md): DEAD END, closed
  with evidence — all 68 .shader files extracted (5,868 blocks);
  floor1b AND the wall shader temple_basicwall3 both have ZERO
  script blocks; both are the same implicit shader (lightmap stage
  + diffuse stage, CollapseMultitexture -> one multitexture stage),
  identical in every stage property. Remaining non-shader diffs:
  source image 512^2 vs 1024^2 (both -> 256^2 RGBA8), floor is
  first-created world diffuse, its lightmap index set, grazing +Z
  geometry. Suspects stay at GPU sampling/TEV for the batch (F3).
- M4-0 ERROR BRIDGE DONE (night-shift-m4-errorbridge.md + host test
  in scratch/m4-errorbridge/): census 80 renderer error sites, all
  funnelled to ri.Error (12 FATAL / 67 DROP / 0 DISCONNECT); only
  two catch(int) sites (Com_Init — fatal after catch; Com_Frame —
  recoverable). Nuance: Com_Error throws ONLY for DROP/DISCONNECT;
  FATAL shuts down in place, so the bridge intercepts all classes.
  Design: ri.Error = EB_RendererError (-fno-exceptions TU) formats
  a record, logs to SD, longjmps to a setjmp pad inside Com_Init/
  Com_Frame's try scopes; an exceptions-enabled dispatch TU then
  calls the real Com_Error on a clean stack. HOST TEST PASS: naive
  wiring -> terminate/abort 134, error lost; bridge -> all three
  classes land with code+message intact, exit 0. M4-1's last
  design blocker is cleared.
- PRE-HUNT ADDENDUM landed with a WRONG caveat: it claimed Nate's
  hardware build15.log was absent (its filename search missed
  ~/workspace/user/files/build15.log). COORDINATOR RE-VERIFIED
  DIRECTLY on the hardware log: TEXLIVE DIFF count = 0; param has
  exactly ONE variant (0x01002206) across the whole run; FLOORLOG
  26 pre + 26 post, ALL DATA-MATCH. => S-A1 (param disturbance),
  S-A2 (unrewritten param bits, type=0 throughout) and the stale-
  bind residue are refuted ON HARDWARE, not just in emulation.
  Decision table row 3 stands: struct + memory + bind all correct
  at draw time; fault is below the texture block (citro3d emission
  / GPU state) or in the batch's attribute/TEV path (F3's brief).
  Side datum: the Azahar lane has a full emulator run logged
  (scratch/azahar-run/.../build15.log, 1,846 lines) — its visual
  verdict on the floor is pending its report.
- AZAHAR LANE DONE (night-shift-azahar.md): Build 15 boots in
  Azahar ONLY via the CIA route (azahar -i install, boot the .app;
  the .3dsx panics in __system_allocateHeaps — 144 MiB harness
  heaps need the CIA's 178MB exheader; environment mismatch, not a
  bug). World renders, ladder cycles, log evidence identical to
  hardware. FLOOR STATIC DOES NOT REPRODUCE in emulation (floor =
  flat black / gold band, phase-dependent) => static is hardware-
  level, below the layer (decision-table row 3). The tex2d=0
  anomaly DOES reproduce in emulation => LoadScreen fix is
  verifiable in a ~10 min Azahar loop (scratch/azahar-jk.sh).
  Build 16 integration lane dispatched: LoadScreen fix + F3's
  conviction (when it lands) + perf candidate already in tree.
- BUILD 16 BUILT (integration lane ended without its report; state
  recovered from the tree): CIA + test card in builds/, LoadScreen
  tex2d save/restore fix in m2/source/main.cpp, build-build16.sh
  present. Card's framing is right: Build 15's floor verdict was
  VOID (diffuse never sampled); P-B in Build 16 is the first honest
  floor test. Missing housekeeping (push, Azahar verify, work-log)
  dispatched to a completion lane. F3 still running.
- F3 ATTRIB VERDICT (night-shift-floor-attrib.md): attribute/TEV
  path EXONERATED with citro3d disassembly evidence — JkaVertex
  44B (tc0 @28, tc1 @36), loaders FLOAT 3/4/2/2, BufInfo perm
  0x3210 = LSB-first identity, shader dual passthrough, TEV
  pairing hardware-fixed (no texcoord-index field exists to get
  wrong). Chunk/base-offset hypotheses dead at 144/108 verts.
  RESIDUE: STATELOG's identical tptr[0]==tptr[1] is arithmetically
  impossible via the fetch paths given the differing tc ranges —
  a client-pointer bookkeeping / log-attribution question (Build
  12's log had DISTINCT tptrs). BUILD 17 INSTRUMENTATION ITEM:
  STATELOG prints clientActiveUnit + texCoordArray[u] + fetch path.
  FLOOR HUNT STATUS: every layer-side domain is now exonerated;
  if Build 16's P-B (sampling provably on) still shows static, the
  fault is below the layer — register capture / minimal repro.
- M4-1 LANE DISPATCHED (real client first boot attempt).
