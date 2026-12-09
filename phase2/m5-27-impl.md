# M5B27 — implementation record (Claude hand-back, built as-is)

**Source:** PR #1 on unowncollectables/Star-Wars-Jedi-Knight-New3ds,
branch `claude/project-thread-70yvpq`, head
**fea1e62fcb06116126314f247eb69233460165e4** — two commits past
the M5B25 head da660d91: `9e1de3bd` "M5B26: WSMUSIC (large
workspace miss borrows the idle music arena) + BOTTOMFLIP
(bottom panel vertically flipped on hardware)" and `fea1e62f`
"M5B27: rename fallback for any errno (autosave/config rename
failures on sdmc)". Built per Nate's Claude rule: his changes
as they are + the Azahar gate reported alongside; no edits.
**M5B26 was not built separately** — Claude's instruction is
explicit that M5B27 includes it whole, and this build is the
first compile of both rungs.

## Delta da660d91 → fea1e62f (5 files, checksum-verified)

Every file in the PR (16) was fetched at BOTH heads via
get_file_contents (text in resource.text) and blob-SHA-compared
— the B45 stale-fetch process, applied in full across both
rungs. Exactly five files differ; the other eleven
(build-m5-21…25.sh, jka_gl_platform.h, gl_core.c,
gl_texture.c, jk_btm.h, tr_model.cpp,
modeldump-before-load.md) are blob-identical at both heads.

| File | Status | md5 (remote = placed) |
|---|---|---|
| `phase2/build-m5-26.sh` | added, 31.0.0 (superseded, not built) | `695673418c0887c4ab098eeceea36a66` |
| `phase2/build-m5-27.sh` | added, TAG=M5B27 VER=32768 | `1eed34ef131019813e300b7f093b467b` |
| `phase2/m4/code/qcommon/files.cpp` | modified (+7) | `e3726287b08a83d8555ac30bdb30d8c5` |
| `phase2/m4/code/qcommon/z_memman_pc.cpp` | modified (+23) | `66458623430d9e0a5b779b0a2b33348b` |
| `phase2/m4/platform3ds/jk_btm.cpp` | modified (+10/−4) | `8b4849eaaa8564f482801cf72d5b6c02` |

Base check: the local live-tree copies of the three modified
files are byte-identical to the da660d91 fetches (files.cpp
`9710af03…`, z_memman_pc.cpp `8beba504…`, jk_btm.cpp
`c2e0d17c…`) — the delta applied on exactly the base it was
written against. No mismatches. Fetched copies + the
verification report are preserved in
`phase2/scratch/m5b27-fetch/` (report.json, new/ tree).

## The three changes (Claude's)

**WSMUSIC** (z_memman_pc.cpp, B26). M5B25 finished the whole
yavin1 load on hardware (autosave attempted, state PRIMED,
763 s) and died at the very end on a 7,158,538 B
TEMP_WORKSPACE request — the cinematic_1.mp3 decode scratch —
bigger than the 5 MiB workspace arena, with the libc heap
holding only a 3.7 MB largest hole (96.9 of 100.6 MB in use).
The music arena (12 MiB) held 5.3 MB live with a 7.3 MB hole.
A large workspace miss (≥ JK_IMAGESLOT_MIN) now borrows the
music arena's free span before falling to libc; the scratch
lives for a single call and is freed back by the same
pointer-discriminated free path. Receipts:
`M5B26 WSMUSIC workspace request size=%d served from the
music arena …` / `… music arena cannot serve … - libc
fallback`. (One naming note for whoever greps the hardware
log: the shipped code prints **M5B26 WSMUSIC** — Claude's
B27 script header says "M5B27 WSMUSIC", but the strings in
the binary are the B26 ones; the code is ground truth.)

**BOTTOMFLIP** (jk_btm.cpp, B26). M5B25's hardware photo
showed the bottom panel upright left-to-right but flipped
top-to-bottom (header at the bottom, status strip at the
top) — the panel quad's v pair was the M5B14 design's
Azahar-unverified assumption (Azahar never presented this
panel). The v pair is swapped: the panel's top edge now
samples v=0. Comment-only receipt: `M5B26 BOTTOMFLIP`.

**FSMOVE** (files.cpp, B27). Hardware logged "Couldn't
rename openjk_sp.tmp" and an auto-save rename failure with
no fallback receipt: libctru's sdmc rename refuses to
replace an existing file with errnos outside the old code's
narrow three-errno retry class, so those renames failed
outright. Any rename failure now logs
`M5B27 FSMOVE rename failed errno=%d src=%s dst=%s, trying
remove+rename` and takes the remove+rename fallback.

**Deliberately NOT in this build** (Claude, on purpose):
load speed, the white textures from linear memory, and the
odd MAPGLA held stat — he wants real measurements from the
M5B26-line run before changing any of them, rather than
risk the load that now completes.

## Build

`phase2/build-m5-27.sh` (log: phase2/build-m5-27-ship.log) —
SUCCEEDED, unmodified, exit 0, ship config
JK_CTRU_LINEAR_HEAP_MB=48, default DEVKITPRO=/opt/devkitpro.

**Shipped CIA:** builds/jka3ds-M5B27.cia, 2,569,664 B, SHA1
`3f7a78c5b3c877807854137b0d31012b34e0b1ea`. TMD parse-back
(phase2/scratch/tmd_parse.py): title 0x0004000004a4c200,
version_raw 32768 = **32.0.0** — installs over 30.0.0. ELF
self-identifies M5B27 and carries the `M5B26 WSMUSIC` and
`M5B27 FSMOVE` receipt strings. No SD changes.
