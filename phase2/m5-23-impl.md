# M5B23 — implementation record (Claude hand-back, built as-is)

**Source:** PR #1 on unowncollectables/Star-Wars-Jedi-Knight-New3ds,
branch `claude/project-thread-70yvpq`, head **c60aca3b** — a single
commit past the M5B22 head a5931072:
"M5B23: fix PACK16 double free (M5B22 hardware boot crash)".
Built per Nate's Claude rule: his changes as they are + the Azahar
gate reported alongside; no edits.

## Delta a5931072 → c60aca3b (2 files, checksum-verified)

Fetched via get_file_contents at the pinned head (text in
resource.text) and md5-compared before placement — the B45
stale-fetch process, applied in full:

| File | Status | md5 (remote = placed) |
|---|---|---|
| `phase2/build-m5-23.sh` | added, 150 lines | `fb4c7331dd4b9ef01cda84b2df93f8c2` |
| `phase2/gl-layer/src/gl_texture.c` | modified, +7 | `b2c7d1dc9ea0d55400641039ec56bb76` |

Base check: the same file fetched at a5931072 (md5
`9fb798af564ca50ab67d09a978817f45`) is byte-identical to the live
tree's copy — the delta applied on exactly the base it was written
against. No mismatches. The remote diff old→new is exactly the
+7 lines below, nothing else.

## The fix (Claude's root cause of the M5B22 park/crash)

In `texBuild` (gl_texture.c), `levelSrc` was captured from
`t->cpuCopy` at the top of the function; `texMaybePack16` then freed
and replaced that buffer. The upload read freed memory, and the
function tail (`if (levelSrc != t->cpuCopy) free(levelSrc)`) freed
the old buffer a second time — heap corruption; the M5B22 hardware
boot died in printf on a %s of 0x20202020 (Nate's Luma dump). The
fix is one line after the pack call, plus its comment block:

```c
levelSrc = t->cpuCopy;
```

Everything else is M5B22 whole (MODELDUMP, the bottom-screen pair,
PACK16) on the M5B19 base. The 12 MB music arena is untouched.

## Build

`phase2/build-m5-23.sh` (log: phase2/build-m5-23-ship.log) —
SUCCEEDED, unmodified, exit 0, ship config
JK_CTRU_LINEAR_HEAP_MB=48. The run shared the VM with a concurrent
Sam build; two mid-build "exit 2" reports from the exec harness
were spurious (the build's process tree was verified alive and
compiling after each) — the script's own exit line is 0.

**Shipped CIA:** builds/jka3ds-M5B23.cia, 2,569,152 B, SHA1
`c8188af6c23ba340fe052dd520953cd84bb71db7`. TMD parse-back
(phase2/scratch/tmd_parse.py): title 0x0004000004a4c200,
version_raw 28672 = **28.0.0** — installs over 27.0.0. ELF
self-identifies M5B23. No SD changes.
