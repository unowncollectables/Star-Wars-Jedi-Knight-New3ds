# M5B25 — implementation record (Claude hand-back, built as-is)

**Source:** PR #1 on unowncollectables/Star-Wars-Jedi-Knight-New3ds,
branch `claude/project-thread-70yvpq`, head **da660d91** — a single
commit past the M5B24 head f36a9ee6:
"M5B25: FAILEDCOPY (free the CPU copy of a failed texture build,
~30 MB) + BOTTOMFIX (bottom panel used the top screen's 400-wide
framebuffer math)".
Built per Nate's Claude rule: his changes as they are + the Azahar
gate reported alongside; no edits.

## Delta f36a9ee6 → da660d91 (3 files, checksum-verified)

Every file in the PR (13) was fetched at BOTH heads via
get_file_contents (text in resource.text) and blob-SHA-compared —
the B45 stale-fetch process, applied in full. Exactly three files
differ; the other ten (build-m5-21/22/23/24.sh,
jka_gl_platform.h, z_memman_pc.cpp, jk_btm.cpp, jk_btm.h,
tr_model.cpp, modeldump-before-load.md) are blob-identical at
both heads. build-m5-25.sh does not exist at the old head (added).

| File | Status | md5 (remote = placed) |
|---|---|---|
| `phase2/build-m5-25.sh` | added, 150 lines | `36bf0d115c96a1dba3a9dd36a7cb23b2` |
| `phase2/gl-layer/src/gl_core.c` | modified (+8/−3) | `db30c5fc4477b995d7d4ffb1028bdbf5` |
| `phase2/gl-layer/src/gl_texture.c` | modified (+21) | `ee0915ba71854d14f104f5586ef53f40` |

Base check: the local live-tree copies of gl_core.c (md5
`b4183923c27b67ea29e97e584e2acdc4`) and gl_texture.c (md5
`b2c7d1dc9ea0d55400641039ec56bb76`) are byte-identical to the
f36a9ee6 fetches — the delta applied on exactly the base it was
written against. No mismatches. Fetched copies + the old-head
bases are preserved in `phase2/scratch/m5b25-fetch/`.

## The two changes (Claude's, from Nate's M5B24 hardware run)

**FAILEDCOPY** (gl_texture.c). M5B24's hardware load died on the
same 65,581 B request as M5B17–B19 with the heap at 98.8 of
100.6 MB used and only ~7.5 MB of it the game's own: 181 textures
had failed to build (VRAM out) and each kept its full CPU pixel
copy in main memory forever (~30 MB) — the release path only ran
for successful builds. A failed build now frees its copy at the
failure; the texture stays registered and draws as an unbuilt
texture exactly as before. Receipt (throttled, every 32nd):
`jkaGL FAILEDCOPY freed=%u bytes=%u (latest tex=%u %dx%d)`.

**BOTTOMFIX** (gl_core.c). The bottom panel's reflection/clamp
math hardcoded the TOP screen's 400-wide framebuffer. The bottom
target is 320 wide, so on hardware the panel landed 80 fb rows
off — mirrored, with a 20% right strip of uncleared target memory
(Nate's M5B24 photo). A hardware-only bug; Azahar never showed
it. `jkaScrW()` now returns 320 while the bottom hook draws,
400 otherwise; three call sites use it.

Everything else is M5B24 whole (GLMHUNK, the always-open-frame
load pump, MODELDUMP, PACK16 + its double-free fix) on the
M5B19 base. The 12 MB music arena is untouched — the
reallocation call is still Nate's, and Claude wants M5B25's
distance first.

## Build

`phase2/build-m5-25.sh` (log: phase2/build-m5-25-ship.log) —
SUCCEEDED, unmodified, exit 0, ship config
JK_CTRU_LINEAR_HEAP_MB=48. Environment note: the service restart
that interrupted the first attempt also wiped /opt/devkitpro;
the script ran with its own documented override,
DEVKITPRO=$HOME/workspace/toolchain/devkitpro (the workspace
pinned toolchain), and no script line was changed.

**Shipped CIA:** builds/jka3ds-M5B25.cia, 2,569,152 B, SHA1
`54b5306dec47c6268b3044a82b91fedc15befeb4`. TMD parse-back
(phase2/scratch/tmd_parse.py): title 0x0004000004a4c200,
version_raw 30720 = **30.0.0** — installs over 29.0.0. ELF
self-identifies M5B25 and carries the FAILEDCOPY receipt
string. No SD changes.
