# M5 Rung 0 implementation record (tag M5CM0, Dec 4, 2026)

Rung 0 of the settled M5 plan (`phase2/advance/m5-plan/m5-plan.md`
§6.1): collision + zone only, on the M4-4 client tree. No server
spawn, no `map` command, no game/cgame initialisation, no renderer
world load, and **no savegame contact of any kind** — the probe reads
no `.sav` and writes no `.sav`. Nate's 62 desktop saves are the
fixture library for a later rung, not this one.

## Rung-0 precondition — verified before building

The plan §0 precondition is the M4-3 enum flag-day. Verified on the
M4-4 base tree before any rung-0 change:

- `-fno-short-enums` is present in `phase2/m4/Makefile` (CFLAGS line)
  and in all harness Makefiles the audit named (m2, smoke, smoke5,
  smoke6, smoke9).
- DWARF re-check of the shipped M4-4 objects: `q_shared.o` — every
  `DW_TAG_enumeration_type` has `DW_AT_byte_size 4` (including
  `EPointType`, the audit's named witness, 1 → 4); `ojk_saved_game.o`
  — zero 1-byte enums.
- The rung-0 build's own objects were re-checked after the build:
  `q_shared.o` enum sizes [4,4,4,4], `ojk_saved_game.o` nine enum
  types all 4, `cm_probe.o` all 4.

## What was built

- New `phase2/m4/platform3ds/cm_probe.cpp`: `M5_CMProbe()`, called
  from `client_boot.cpp` after `Com_Init` returns and before the
  `Com_Frame` loop, compiled in only under `-DM5_CMPROBE` (added to
  `M4DEFS` for this build). Sequence, all `HLog` lines with
  `osGetTime()` deltas:
  1. STACK watermark.
  2. `CM_LoadMap("maps/t1_inter.bsp", qfalse, &checksum, qfalse)` →
     `M5 CM t1_inter checksum=… ms=… cmodels=… entities=… bytes`
     (cmodels = `CM_NumInlineModels()`, entities = `strlen(
     CM_EntityString())`), an origin point-contents/leaf/cluster
     sanity line, then `M5 CMZONE peak after CM load t1_inter`
     followed by a `zone_details` console dump via
     `Cbuf_AddText` + `Cbuf_Execute` (the plan's named route; the
     dump's own "The zone peaked at …" line is the numeric payload).
  3. `CM_ClearMap()`.
  4. The same load + zone dump for `maps/academy5.bsp`, left
     resident — exactly the CM state `SV_SpawnServer` would produce.
  5. STACK watermark.
- Retag: `TARGET jka3ds_m5cm0`, `BUILD_TAG "M5CM0"`, build script
  `phase2/build-m5-0.sh` cloned from `build-m4-4.sh`.
- ELF content check: all `M5 CM` / `M5 CMZONE` / probe strings are
  present in `phase2/dist/M5CM0.elf` — the shipped binary is the
  build this doc describes.

## Current-rules compliance (Nate, Dec 4, 2026)

1. **Full hardware.** The RSF the CIA is packaged with
   (`phase2/m4/jka-178.rsf`, unchanged from M4-4) declares
   `SystemModeExt: 178MB`, `CpuSpeed: 804MHz`, `EnableL2Cache: true`,
   `CanAccessCore2: true`. The guest log's own line confirms the
   grant took: `APPMEMALLOC limit = 186646528 bytes (178.0 MiB)
   verdict = MATCHES 178MB PROFILE`. The probe's zone numbers are
   therefore read against the full 178 MB ceiling, not a subset —
   that is the framing rung 1's memory question inherits.
2. **Proper resolution.** No conflict found. The GL layer creates
   its render target at the top panel's native size
   (`gl_core.c`: `JKA_SCREEN_W 400`, `JKA_SCREEN_H 240`,
   `C3D_RenderTargetCreate(240, 400, …)` → `GFX_TOP`), and the
   client's window seam reports exactly that mode back
   (`sys_3ds_window.cpp` `WIN_Init`: vidWidth 400, vidHeight 240,
   fullscreen) — requested mode = granted mode, 1:1, no internal
   downscale. The bottom screen carries no scaled render target in
   this line: it is the libctru console on `GFX_BOTTOM`
   (`main.cpp` `consoleInit`), i.e. the panel's native 320×240
   surface. One adjacent known limit, not a resolution conflict:
   the layer caps individual textures at 256×256
   (`MAX_TEXTURE_SIZE`), which downscales large textures (the M4-2
   splash finding) — texture fidelity, tracked in the M4 line, not
   framebuffer resolution.
3. **Frozen identity + no config swapping.** Title
   `0x0004000004A4C200` / UniqueId `0x4A4C2` / CTR-P-JKM4, parsed
   back from the shipped CIA's TMD; title version **5120 → 5.0.0**
   in the major field per the M4-3 convention. The probe is baked
   in at build time (`-DM5_CMPROBE` + the client's baked command
   line) — no config file changes behaviour. No audio work in this
   rung; the registry class-49 constraint (audio never
   frame-coupled) is noted here as binding on the future NDSP lane,
   unchanged.

## Azahar gate (Gate 0) — PASS, with two recorded notes

Evidence: `phase2/scratch/azahar-m4/evidence-20261204-193548-m5/`
(guest `m4boot.log`, 1,369 lines; CIA-install route, isolated dir,
display :96 — the install landed as content `2f88acec.app` +
`00000005.tmd`, i.e. the version-5 TMD). Every REQUIRED line from
`azahar-gate-m5-1.md` Gate 0 is present, in order; no FORBIDDEN
line appears (no `EB-ERROR`, no `M4 FATAL`, no `CM_LoadMap:` error,
no `Failed to load`):

- Line 1: `JKA3DS tag=M5CM0 …`; line 4: `APPMEMALLOC limit =
  186646528 … MATCHES 178MB PROFILE`.
- Line 1090: `--- Common Initialization Complete ---`.
- Line 1093: `M5 CM t1_inter checksum=1253122924 ms=142 cmodels=2
  entities=6512 bytes`; sanity line 1094 (leaf 6).
- Line 1095 + dump: `M5 CMZONE peak after CM load t1_inter` →
  zone live 25,148,138 B (23.98 MB, 1,154 blocks), **zone peak
  41,245,184 B (39.33 MB)**.
- Line 1134: `M5 CM academy5 checksum=-761081992 ms=197 cmodels=1
  entities=5603 bytes` (checksum printed as signed int; non-zero).
- Line 1136 + dump: zone live after academy5 26,045,041 B
  (24.84 MB, 1,153 blocks); peak unchanged at 39.33 MB — academy5's
  CM load did not raise the boot peak.
- STACK watermarks at lines 1092/1174 bracket the probe; SP is
  essentially unchanged across both CM loads (0x08110837 →
  0x08110836) — no measurable stack-depth concern on this path.
- Line 1231: `M4 MENU REACHED state=CA_DISCONNECTED frames=300
  fps=13.6 keyCatchers=0x2`.

**Note 1 — the 5603 vs 5604 entity bytes.** The gate's hard
expected value for academy5 is 5,604; the probe printed 5,603.
Verified against the retail BSP in `assets0.pk3`: the entity lump
is 5,604 bytes **including its trailing NUL**; the probe measures
`strlen(CM_EntityString())`, which is 5,603. Same string, two
measurements (t1_inter: lump 6,513, strlen 6,512 — identical
relationship). The data is byte-exact; no action.

**Note 2 — no `EXIT clean` line.** The end-of-run START injection
again did not land a guest exit under Azahar (the known window-
focus quirk; the run was kill-ended after MENU REACHED and 300+
frames). Per the gate doc and the M4-3 precedent this is a
PASS-with-note; exit behaviour is the hardware card's payload.

**Memory framing for rung 1 (against the full 178 MB grant):**
menu + both CM loads peak at 39.33 MB of zone — ~22% of the
186,646,528 B ceiling — leaving ~147 MB of headroom for the
game/cgame zone consumers rung 1 adds. CM load times here are
Azahar-clock (142 ms / 197 ms) and indicative only.

## Deliverables

- `builds/jka3ds-M5CM0.cia` (1,391,040 B) + `builds/jka3ds-M5CM0.3dsx`
- `builds/test-card-m5-0.md` (repo copy: `phase2/test-card-m5-0.md`)
- Push staged, NOT pushed: `~/workspace/repo-push/jk-m5-rung0.paths`

---

## Hardware run — 2026-12-04 (log `m4boot-8260f3b0.log`, 2,053 lines)

Nate's run of the shipped M5CM0 CIA on hardware. The CM probe, the
menu, and the M4-4 inheritance all reproduce; **the exit does not
occur** — see the Gate 0 note status at the end.

**CM probe on hardware — both maps, checksums exact:**

- Line 1093: `M5 CM t1_inter checksum=1253122924 ms=174 cmodels=2
  entities=6512 bytes` — checksum identical to the Azahar gate;
  174 ms vs the gate's 142 ms.
- Line 1134: `M5 CM academy5 checksum=-761081992 ms=359 cmodels=1
  entities=5603 bytes` — checksum identical; 359 ms vs the gate's
  197 ms (hardware ~1.8× the emulator clock on this load; a delta,
  not a defect).
- Zone peak **41,245,184 B (39.33 MB) after both loads — byte-
  identical to the gate's peak** (lines 1132, 1173). Academy5's load
  again did not raise the boot peak. Stack watermarks unchanged
  across the probe (sp ~0x08110837 → ~0x08110836, lines 1092/1174).
- LOADSTAGE ladder complete 8→24→40→72→88→100; line 1228:
  `M4 MENU REACHED state=CA_DISCONNECTED frames=300 fps=12.4
  keyCatchers=0x2`. No fatal errors. The two error-shaped lines are
  both expected and non-fatal: the `Sys_LoadSPGameDll("jagame") ->
  NULL` stub dispatch and the client's resulting `ERROR: Failed to
  load jagame library / DROPPED` (rung 0 deliberately has no game
  DLL; the session ran minutes past it), and a `glGetError() =
  0x500` during renderer-info print.

**Eyes (Nate's two videos of this run), tied to the log:**

- Menu state matches M4-4's: gold slab bars at item positions,
  corner block top-left. Bottom console shows this build's M4-4
  inheritance firing on hardware: texture 2160's NoMip demote
  (DEFERRED line 1805, demoted at first bind line 1819) and
  `M4-4 ARM E OFF: cinematic freeze window ended
  (texSubFrozen=924)` (line 1829 — the frozen count 924 then holds
  in every later report to end of file). Video frame counters
  (frames=1487→1786, fps ~12–13.6, texSubApplied=153/155,
  dropped=0) all match the log's periodic reports.
- **The coherent scene window is identified by the census.** The
  videos show an actual picture — dark architecture, bright sky —
  in a window left-of-centre, not gold noise. The log's submit
  census carries exactly one large textured submit in the menu
  frame, recurring in every capture (CENSUS #1/#18/#35/#52):
  **tex 2056 (the ja01 cinematic texture) at rect
  (107,150)-(448,342)** in client UI coordinates — roughly the
  left-centre half of the panel — with texture mean
  (0.114, 0.124, 0.137), a dark average consistent with the
  pictured scene. So the cinematic submit is landing at a real
  size with real content in this build; what Nate filmed is that
  submit. (In the M4-4 verdict §9b the same texture was the small
  corner block; the corner block is also present in the videos —
  the census does not separately name a second 2056 rect, so which
  submit the corner block is remains as §9b left it.)

**Gate 0 Note 2 status: NOT CLOSED by this run.** The card's
payload was the exit; the log contains none. Full input census
(34 `IN:` events): A×9, DPAD-UP×8, DPAD-DOWN×8, B×7, X×2 —
**START×0**. No START event, no shutdown ladder, no `EXIT clean`,
no SKIPPED lines, no teardown brackets. The file ends mid-menu at
line 2053 with the periodic report `M4 frames=2840 elapsed=219335
ms fps=12.9 … texSubApplied=313 texSubDropped=0
texSubFrozen=924`. Nate navigated the menu (D-pad, A into items,
B back, X twice) but never pressed START, so the class-44 ladder
still has no hardware data point since M4-3 (M4-4's log likewise
had no exit). The note stays open and rides the next M5-line run
that actually exits; it is not a rung-0 failure — the probe and
menu payloads are complete — but it must not be recorded as
verified.
