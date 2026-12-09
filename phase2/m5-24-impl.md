# M5B24 — implementation record (Claude hand-back, built as-is)

**Source:** PR #1 on unowncollectables/Star-Wars-Jedi-Knight-New3ds,
branch `claude/project-thread-70yvpq`, head **f36a9ee6** — a single
commit past the M5B23 head c60aca3b:
"M5B24: GLMHUNK (pin-class model reads from the idle hunk region) +
load pump that works with the always-open frame".
Built per Nate's Claude rule: his changes as they are + the Azahar
gate reported alongside; no edits.

## Delta c60aca3b → f36a9ee6 (3 files, checksum-verified)

Every file in the PR was fetched at BOTH heads via
get_file_contents (text in resource.text) and blob-SHA-compared —
the B45 stale-fetch process, applied in full. Exactly three files
differ; the other nine PR files (build-m5-21/22/23.sh,
jka_gl_platform.h, gl_texture.c, jk_btm.cpp/h, tr_model.cpp,
modeldump-before-load.md) are blob-identical at both heads.

| File | Status | md5 (remote = placed) |
|---|---|---|
| `phase2/build-m5-24.sh` | added, 150 lines | `65ed3c1757b8dedad2889b25d3a3beb1` |
| `phase2/gl-layer/src/gl_core.c` | modified (+13/−1) | `b4183923c27b67ea29e97e584e2acdc4` |
| `phase2/m4/code/qcommon/z_memman_pc.cpp` | modified (+33) | `8beba504ab064ca14a15d553151411e8` |

Base check: the local live-tree copies of gl_core.c (md5
`a35c76dc7050654ebe4fdeb913388576`) and z_memman_pc.cpp (md5
`115093a4a2f49265662bfef5a364de93`) are byte-identical to the
c60aca3b fetches — the delta applied on exactly the base it was
written against. No mismatches. Fetched copies + the c60 bases are
preserved in `phase2/scratch/m5b24-fetch/`.

## The two changes (Claude's, from Nate's M5B23 hardware log)

**GLMHUNK** (z_memman_pc.cpp). M5B23's hardware death was a
pin-class read — `models/players/jedi_tf/model.glm`, 1,303,181 B —
with 14.2 MB free in 9,341 libc blocks and the 13.6 MB hunk region
~90% empty (peak 2.9 MB). Pin-class reads (model disk images,
morphed in place to level-lifetime MODEL_GLM/GLA pins) now try the
hunk arena first in Z_Malloc: `JK_GLMHUNK_CAP` caps GLM pins at
10 MiB of hunk live payload so they can never starve the region's
own HUNKALLOC traffic; a miss or the cap falls back to the libc
route exactly as in M5B23 (the M5B19 FSSLOT fallback line, amended
to note "hunk miss/cap"). Serve receipt:
`M5B24 GLMHUNK serve size=%d name=%s hunklive=%d`. MODELDUMP
still frees the pins at the next map change.

**Load pump** (gl_core.c, `jkaGL_PumpBottomOnly`). The client
keeps a frame OPEN at all times (Present re-opens; the LoadScreen
interleave does the same), so during a load `jkaInFrame` is 1 and
the M5B22/23 pump — which refused to run with a frame open —
never presented (`loadpumps=0` on hardware AND in Azahar;
Claude's bug, self-convicted in his M5B23 analysis). The pump now
presents the open frame (the bottom hook fires inside Present
when dirty) and re-opens it, the same interleave
M4_LoadStage performs mid-boot.

Everything else is M5B23 whole (MODELDUMP, PACK16 + its
double-free fix, the bottom-screen pair) on the M5B19 base. The
12 MB music arena is untouched.

## Build

`phase2/build-m5-24.sh` (log: phase2/build-m5-24-ship.log) —
SUCCEEDED, unmodified, exit 0, ship config
JK_CTRU_LINEAR_HEAP_MB=48.

**Shipped CIA:** builds/jka3ds-M5B24.cia, 2,569,152 B, SHA1
`8eb44e00ae96ea5526c45cc26e1d0d9ce398974a`. TMD parse-back
(phase2/scratch/tmd_parse.py): title 0x0004000004a4c200,
version_raw 29696 = **29.0.0** — installs over 28.0.0. ELF
self-identifies M5B24 (dist/M5B24.elf carries the M5B24
COREPROBE/CENSUS strings). No SD changes.
