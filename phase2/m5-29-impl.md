# M5B29 — implementation record (Claude hand-back, built as-is)

**Source:** PR #1 on unowncollectables/Star-Wars-Jedi-Knight-New3ds,
branch `claude/project-thread-70yvpq`, head
**0fd5579d18** — two commits past the M5B27 head fea1e62f:
`de15c898` "M5B28: BOTTOMCROP - sample the panel's true v range
[1-vTop,1] (M5B26 showed padding and cut the status strip)" and
`0fd5579d` "M5B29: LOGBATCH - flush GL-layer log lines every
128th instead of every line (SD flush per line dominated the
load)". Built per Nate's Claude rule: his changes as they are +
the Azahar gate reported alongside; no edits. **M5B28 was not
built separately** — Claude's instruction is explicit that
M5B29 includes it whole, and this build is the first compile of
both rungs.

## Delta fea1e62f → 0fd5579d (4 files, checksum-verified)

Every file in the PR (19, enumerated via pull_request_read
get_files against the PR base) was fetched at BOTH heads via
get_file_contents (text in resource.text) and blob-SHA-compared
— the B45 stale-fetch process, applied in full across both
rungs. Exactly four files differ; the other fifteen are
blob-identical at both heads. One seat the earlier rung lists
never carried: `phase2/m4/source/harness_log.cpp` (modified
+12 in the PR overall) — it is LOGBATCH's file, found via the
PR file enumeration, not the historical list.

| File | Status | md5 (remote = placed) |
|---|---|---|
| `phase2/build-m5-28.sh` | added, 33.0.0 (superseded, not built) | `d27b39b47d7a01bb3ea741e96c819aee` |
| `phase2/build-m5-29.sh` | added, TAG=M5B29 VER=34816 | `1cc12fad3057f0e231c90d6bcdba9084` |
| `phase2/m4/platform3ds/jk_btm.cpp` | modified (+11/−4) | `597c3de63f324916bbfc7895dc7d838b` |
| `phase2/m4/source/harness_log.cpp` | modified (+12) | `9d422d11ad156749abe76a42988ec535` |

Base check: the local live-tree copies of both modified files
are byte-identical to the fea1e62f fetches (jk_btm.cpp
`8b4849eaa…`, harness_log.cpp `3842c7ae9…`) — the delta applied
on exactly the base it was written against. No mismatches.
Fetched copies + the verification report are preserved in
`phase2/scratch/m5b29-fetch/` (report.json, new/ tree).

## The two changes (Claude's)

**BOTTOMCROP** (jk_btm.cpp, B28). The bottom panel sampled v in
[0, vTop], but the GL layer's row flip puts surface row r at
v=(255−r)/256, so the content actually lives in v in
[1−vTop, 1]: the old range showed 16 rows of padding and cut
the 16-row header — on hardware the status strip was gone
(the M5B26-run read). The panel quad now samples [1−vTop, 1]
(y=0 → 1−vTop, y=H → 1), orientation taken from the M5B25
hardware photo. The receipt is in-code comment only, and it
reads `JK M5B27 BOTTOMCROP` — Claude's B28 commit carries a
B27-named comment; the code is ground truth for anyone
grepping. (The B29 gate's mid-load frame shows the full panel
in Azahar for the first time — see the gate doc; the final
orientation verdict remains hardware's.)

**LOGBATCH** (harness_log.cpp, B29). Every harness log line
used to fflush to the SD card (~50–100 ms each on hardware).
Nate's M5B27 load emitted ~7,000 lines, mostly per-texture
`GL jkaGL:` chatter from the 600+ failed textures — several
minutes of the ~9-minute load were SD writes for logging.
Lines beginning `GL ` now flush only every 128th; any non-GL
line (engine messages, receipts, errors) still flushes
immediately and carries the buffered GL lines with it, so a
crash log keeps its tail. Claude's stated check: the hardware
load time from LOAD STARTED to the map, against M5B25's
763 s. If it is still slow, the next suspects are texture
encoding and PNG decoding, priced by the same log.

**Carried, unchanged:** WSMUSIC and BOTTOMFLIP (B26), FSMOVE
(B27). One naming note, carried from the B27 record: the
shipped code still prints **`M5B26 WSMUSIC`** and
**`M5B27 FSMOVE`** — the B28/B29 script headers say "M5B29
WSMUSIC", but the strings in the binary are the earlier ones;
the code is ground truth.

## Build

`phase2/build-m5-29.sh` (log: phase2/build-m5-29-ship.log) —
SUCCEEDED, unmodified, exit 0, ship config
JK_CTRU_LINEAR_HEAP_MB=48, default DEVKITPRO=/opt/devkitpro.

**Shipped CIA:** builds/jka3ds-M5B29.cia, 2,569,664 B, SHA1
`87d041da906dd3c47e685f6be199768da88120c7`. TMD parse-back
(phase2/scratch/tmd_parse.py): title 0x0004000004a4c200,
version_raw 34816 = **34.0.0** — installs over 32.0.0. ELF
self-identifies M5B29 and carries the `M5B26 WSMUSIC` and
`M5B27 FSMOVE` receipt strings. No SD changes.
