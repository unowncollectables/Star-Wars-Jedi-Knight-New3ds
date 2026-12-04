# Builds 8 + 10 crash — ONE shared bug: stack overflow in the world load path

Nate's evidence: Build 10 died immediately after
`LOAD RegisterMedia_LevelLoadBegin(academy5)` (build10.log, 176
lines, no world render, no G2COST) with `crash_dump_00000024.dmp`.
**Correction (Nate, Dec 4, 2026): Build 8 crashed the same way and
was never reported** — its dump (`crash_dump_00000023.dmp`, title
0x0004000004A4B700 = JK08, verified in the dump's additional data)
was uploaded for comparison. **Verdict: not an M3 regression. Both
builds die at the identical instruction, from the identical call
site, with the identical fault — a main-thread stack overflow in
`R_LoadLightmaps`, present since the M2 harness first loaded a
lightmapped world (Build 8). The world has never actually loaded
on hardware; Build 7 died earlier (R_InitShaders) and never reached
this code.**

## The two dumps, side by side (Luma3DS v1.3, ARM11, data abort)

| | Build 8 (dump 23) | Build 10 (dump 24) |
|---|---|---|
| PC | 0x00122C2C | 0x00123274 |
| = | `RB_ExecuteRenderCommands` entry (tr_backend.cpp:1604) | same function, its entry |
| faulting insn | `push {r4–r9, sl, lr}` | `push {r4–r9, sl, lr}` |
| LR | 0x00123108 | 0x00123750 |
| = | `R_LoadLightmaps` + 0x54 — return addr after `bl R_IssuePendingRenderCommands` (tr_bsp.cpp:200) | same call site, + 0x54 |
| DFSR | 0x00000805 (write, translation fault) | 0x00000805 |
| SP | 0x07FF7CE8 | 0x07FF7CD0 |
| FAR | 0x07FF7CC8 = SP − 0x20 | 0x07FF7CB0 = SP − 0x20 |

The dump code words match the ELF disassembly exactly in both
builds (Build 10: the words at file 0xAC–0xE0 are the literal pool
of `RB_SwapBuffers` followed by the `push` at
`RB_ExecuteRenderCommands`+0 — the code dump ends on the faulting
instruction). Registers are coherent in both dumps (sane heap
pointers in r0/r7/r9, identical r4/r8/r11 across builds) — this is
exhaustion, not corruption: a deterministic call chain reaching a
hard stack boundary at the same SP (±0x18) in two different
binaries.

## The mechanism

Call chain at the fault (both builds):

```
main → RunBuild → re->LoadWorld → R_LoadWorld
     → R_LoadLightmaps            (tr_bsp.cpp)
     → R_IssuePendingRenderCommands   (line 200, before the upload loop)
     → RB_ExecuteRenderCommands   → push faults
```

`R_LoadLightmaps` declares `byte image[LIGHTMAP_SIZE*LIGHTMAP_SIZE*4]`
— a **65,536-byte local**. Its compiled frame is **65,636 bytes**
(prologue: `sub sp, sp, #65536` + `#100`, identical in the Build 7,
8 and 10 ELFs). The prologue moves SP ~64 KB down without touching
memory (ARM has no stack probing), so the first store that lands
in the unmapped page below the stack is the *next callee's*
prologue push — which is why the faulting PC sits in an innocent
function (`RB_ExecuteRenderCommands`) one call below the real
cause, and why the log's last line is the innocent-looking
`LOAD RegisterMedia_LevelLoadBegin(academy5)`.

The stack these runs actually got is far smaller than the load
path needs — and far smaller than the RSF promises. `jka-178.rsf`
carries `StackSize: 0x40000` (256 KB) and the value IS present in
the built CIAs' exheader region, yet at `R_LoadLightmaps` entry
only a few KB of frames sit above it and its own 65,636-byte frame
already carries SP to within 32 bytes of the unmapped page
(SP_entry ≈ FAR + 0x20 + 65,712 ≈ 0x08007D70 in Build 10 — i.e.
the usable main-thread stack in these runs is on the order of
tens of KB, not 256 KB). Whatever governs the real main-thread
stack under this profile, the RSF field does not. The fix
therefore does not rely on it.

And `R_LoadLightmaps` is not even the worst frame on the path —
a census of `sub sp, sp, #imm` across the Build 10 ELF:

| function | frame |
|---|---|
| `R_SubdividePatchToGrid` (load: ParseMesh; render: patches) | 335,872 + 3,616 B |
| `ParseMesh` (world load) | 81,920 B |
| `R_LoadLightmaps` (world load) | 65,636 B |
| `ProjectDlightTexture2` (render) | 60,928 B |
| `ProjectDlightTexture` (render) | 36,864 B |
| `ScanAndLoadShaderFiles` (registration) | 16,384 B |

Worst nested load chain (ParseMesh → R_SubdividePatchToGrid)
needs ≈ 425 KB. This is stock Quake-3-engine stack behaviour —
unremarkable on a PC thread (1–8 MB stacks), fatal on the stack
this process actually runs with. Patching the one 64 KB buffer to
the heap would only move the fault to ParseMesh/SubdividePatch.

## Second, independent bug found on the way: FindSpawn

Build 10's log also showed `SPAWN none found` where the map data
has a spawn. Proven against the retail BSP (extracted offline
from Nate's assets0.pk3): academy5's `info_player_start` entity is

```
{ "target" "t397"  "angle" "270"  "origin" "-1408 272 728"
  "classname" "info_player_start" }
```

— **"classname" is the LAST key**. The harness's FindSpawn took
the block as classname→'}' and searched it for `"origin"`, which
structurally cannot match. (The (-1408 272 728) / angle 270 in the
harness comment came from the offline census in
m2-map-selection.md, not from a successful on-device find.)
Cosmetic — it only anchors the phase-A camera — but wrong, and
fixed in Build 11 by scanning the whole enclosing `{ ... }` block.

## The fix (Build 11)

Harness-only; the vendored renderer is untouched.

1. **The engine runs on a worker thread with a 1 MiB stack.**
   `main()` does console/log setup, then `threadCreate(WorkerMain,
   NULL, 1024*1024, mainPrio, -2, false)`; libctru allocates the
   thread stack from the process heap, so the size is honoured
   identically for the CIA and the .3dsx and does not depend on
   the RSF/exheader stack field at all. 1 MiB covers the worst
   nested chain above with >2× headroom. The main thread pumps
   `aptMainLoop()` and forwards a quit request
   (`g_exitRequested`, polled by the render loop once per frame);
   START-to-exit is unchanged, and the setjmp renderer-error
   recovery lives inside the worker, in the thread that armed it.
   If threadCreate ever failed, the worker body falls back to
   running on the main thread with a loud log line (no silent
   behaviour change).
2. **STACK watermarks in the log**: worker-entry SP and SP just
   before `LoadWorld`, so build11.log states the stack facts
   empirically instead of by inference.
3. **FindSpawn** scans the enclosing entity block (above).

Everything else is Build 10 verbatim: same world, same three
Ghoul2 characters (Kyle/Luke at their real NPC spawns, Reborn
staged), same PATCH 04 skinning A/B and G2COST instrumentation.

## What Build 11's log must show if this is right

- `STACK worker entry sp ~0x........` and
  `STACK sp before LoadWorld ~0x........` (two addresses ~1 MiB of
  stack apart in range from the thread's stack base, only a few KB
  apart from each other)
- `SPAWN info_player_start at (-1408 272 728) angle 270`
- `LOAD LoadWorld(maps/academy5.bsp) done in ... ms` — **the line
  no build has ever printed**
- `G2CHAR created 3 of 3 characters`, then FRAME summaries with
  G2COST lines in both r_g2SkinOpt modes, and a clean EXIT line.
