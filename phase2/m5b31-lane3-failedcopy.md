# M5B31 — Lane 3: FAILEDCOPY's role

**Verdict: KEEP** — FAILEDCOPY as it stands in the live tree (free the failed
build's CPU copy synchronously, at the failure, uncapped). No CAP is needed
(nothing accumulates) and RELEASE-EARLIER is impossible (the current free point
is already the earliest safe point). Details and byte math below.

**⚠ Premise correction, load-bearing for the whole build:** the lane brief
states the mechanism backwards. FAILEDCOPY does not *retain* anything — it is
the M5B25 fix that *frees* a failed texture build's CPU pixel copy at the
failure. The retention was the pre-M5B25 bug. And the "385 copies / ~51.4 MB
retained in M5B30" figure is B29's hardware number, inverted: in
`hardware-verdict-m5b29.md` §77/§110, 385 copies / 51,403,264 B is what
FAILEDCOPY *freed and returned*. In the M5B30 hardware log itself
(`~/workspace/user/files/m5b30.log`), the throttled receipts print up to
**353 copies / 43,350,528 B freed** (line 4037), with 20 more terminal
failures after that receipt whose receipts the every-32 throttle suppresses
— **373 copies freed in total** (count derivation in §3), final bytes
≥ 43,350,528 and ≲ ~49 MB. At no instant in M5B30 does more than one failed
copy exist in memory.

---

## 1. What FAILEDCOPY actually is in the code

### 1.1 Live tree (the tree M5B25–M5B30 were built from)

`phase2/gl-layer/src/gl_texture.c`, `texBuildPending()` (lines ~1442–1510):

```c
static unsigned jkaFailedCopiesFreed = 0;      /* JK M5B25 FAILEDCOPY */
static size_t   jkaFailedCopyBytesFreed = 0;
...
    t->pendingBuild = 0;
    ok = texBuild(t, wantMips);
    if (!ok && t->cpuCopy)
    {
        jkaFailedCopiesFreed++;
        jkaFailedCopyBytesFreed += t->cpuCopyBytes;
        free(t->cpuCopy);
        t->cpuCopy = NULL;
        if ((jkaFailedCopiesFreed % 32) == 1)
            jkaGL_Log("jkaGL FAILEDCOPY freed=%u bytes=%u (latest tex=%u %dx%d)", ...);
    }
```

Mechanics, point by point:

- **What the copy is:** `JkaTex.cpuCopy` — the retained level-0 image in GPU
  pixel format, linear layout, produced by `convertPixels()` /
  `padToPow2()` in `jkaGLTexImage2D` and stored on the texture slot
  (`free(t->cpuCopy); t->cpuCopy = linear; t->cpuCopyBytes = pw*ph*bpp`).
- **Which pool it lives in:** plain libc `malloc`/`calloc` → the **process
  (main) heap** — the heap declared at boot as `main=96 MiB`
  (m5b30.log line 5: `heaps declared main=96 MiB linear=48 MiB`). It is
  **not** linear heap and **not** VRAM. The GPU side it failed to get —
  `C3D_TexInit` / `C3D_TexInitMipmap` in `texBuild()` — allocates from the
  **linear heap** (every successful texture in the log reports
  `storage=linear` / `linear-mipmap`; the VRAM-first attempt was removed in
  M5). The two sides of a texture build live in two different pools.
- **When it is freed:** in the same call stack that discovers the failure.
  `texBuildPending` clears `pendingBuild` *before* calling `texBuild`, runs
  the build (ETC1 attempt first for mipmapped RGBA8, then the uncompressed
  fallback — both inside the one `texBuild` call), and if the call returns 0,
  frees the copy immediately. There is no queue, no frame delay, no cap, no
  later sweep for failed copies. (`cpuCopyBytes` is left in the slot as a
  size record; the pointer is NULL.)
- **Is a retained copy ever retried / re-uploaded? No — in either tree.**
  After a failure the slot has `pendingBuild=0`, `hasImage=0`, `c3dTex=NULL`,
  and (since M5B25) `cpuCopy=NULL`. Every build trigger
  (`BindTexture`, MIN_FILTER `TexParameter`, level>0 `TexImage2D`,
  `TexSubImage2D`) fires only on `pendingBuild`, which is never re-armed for
  that image. The only way the texture ever builds again is a fresh
  level-0 `TexImage2D`, which *supplies new pixels from the renderer* and
  would have freed/replaced the old copy at assignment anyway. A failed
  texture draws as an unbuilt texture (the menu census in m5b30.log shows
  them as `0x0`, mean −1) exactly as it did before M5B25 — the impl record
  states this was deliberate: "the texture stays registered and draws as an
  unbuilt texture exactly as before."
- **Is it diagnostic? No.** Nothing reads a failed copy: no checksum, no
  dump, no retry. Pre-M5B25 retention was not a designed cache — it was an
  accident of the release path only running for successful builds (the
  M5B4 CPU-COPY RELEASE block directly above FAILEDCOPY in the same
  function). FAILEDCOPY's own log line is the only diagnostic, and it fires
  *because* the copy is freed, not from inspecting it.

### 1.2 The m45-build-tree named in the brief is the pre-fix snapshot

`m45-build-tree/phase2/gl-layer/src/gl_texture.c` (Dec 4, md5 `ca2ab08a…`)
predates FAILEDCOPY, the M5B4 success-release, and the deferred build
entirely. There, `jkaGLTexImage2D` calls `texBuild` synchronously and on
failure does `t->hasImage = 0; return;` — `cpuCopy` is **not** freed. In
that tree a failed copy is retained until `jkaGLDeleteTextures` or the next
level-0 `TexImage2D` on the same slot, and it is equally never retried
(its promote arm in `texParamCommon` requires `hasImage`, which a failed
build never sets). **If any M5B31 input is ever taken from m45-build-tree,
the retention bug comes back with it.** M5B31 should build from the live
`phase2/` tree, as B25–B30 did.

### 1.3 Sibling mechanism (for scale): the M5B4 success release

In the same function, a *successful* mipmapped/ETC build also frees its copy
at build (`jkaCpuCopiesReleased`). Successful single-level uncompressed
builds **keep** theirs — deliberately, because `TexSubImage2D`'s merge path
needs it (see §4). This distinction matters for §4's risk analysis:
FAILEDCOPY's population (failed builds) and the kept population (successful
single-level builds) are disjoint.

---

## 2. Question (a): is the retained ~51 MB pressure on the pools textures need — death spiral or symptom?

Split answer, because there are two pools and the spiral crossed between them:

**The texture failures themselves are a linear-heap event, and CPU copies
never touch that pool.** The copies live in the main heap (§1.1); `C3D_TexInit*`
allocates in the 48 MiB linear heap. Retaining or freeing a CPU copy changes
linear free space by exactly **0 bytes**. FAILEDCOPY therefore neither caused
nor cured any individual texture failure — and in M5B30 the failures continue
unabated after every free (605 `C3D_TexInit* failed` lines total, 373 of them
terminal/build-level, 232 of those the ETC first-attempt that then falls
back). Anyone expecting M5B31's white/noise world to improve from copy policy
is looking in the wrong pool: the linear heap is the ceiling, as it has been
since M5B22.

**But pre-fix, retention converted those linear failures into a main-heap
death — a genuine cross-pool spiral.** Each linear failure permanently taxed
the main heap by one full raw image, monotonically, with no recovery path
short of texture deletion. The M5B24 death that motivated the fix
(`phase2/m5-25-impl.md`): main heap at **98.8 of 100.6 MB used, only ~7.5 MB
of it zone**, 181 failed textures holding ~30 MB, and the load died on a
**65,581-byte** `Z_Malloc` — a request smaller than one average failed copy
(~170 KB in B24's population). The zone, FS, sound and every other main-heap
consumer ride the same pool the copies were eating. So: retention was a
*symptom* in the linear pool's story and a *cause* in the main heap's story.
FAILEDCOPY breaks exactly the second half of that chain.

### M5B30 timeline (hardware log, `~/workspace/user/files/m5b30.log`)

| Line | Event | Numbers |
|---|---|---|
| 5 | Boot census | COMMIT 185,876,480 B; heaps declared main=96 MiB, linear=48 MiB |
| 39–41 | Zone-init linear carves | MAPGLA 11,534,336 + IMAGESLOT 8,388,608 + MUSIC 12,582,912 = **32,505,856 of 50,331,648 linear (64.6%) gone before any texture**; linear free after = **11,363,328** |
| 636–637 | **First texture failure** (tex 2106, 512×512, `C3D_TexInit`) — during common/renderer init, before the menu | FAILEDCOPY receipt #1: freed=1, bytes=524,288 |
| 636–1168 | Menu-phase failures | 47 terminal failures before MENU REACHED (line 1169); receipts reach freed=33 / 2,425,856 B by line 926 |
| ~1478 | Map-load boundary census | **`LINEAR free=768`** — the linear heap is effectively at zero; main-heap mallinfo at the same reset: arena=66,793,472, uordblks=58,752,496, fordblks=8,040,976 — main heap has ~8 MB free *inside* the arena plus arena headroom, i.e. stressed but alive, with failed copies contributing ≈0 to it |
| 1526–4230 | Map-load failure wave | Terminal failures continue at the same rate regardless of frees — correlation between cumulative FAILEDCOPY bytes and failure rate is **nil by construction** (different pool); receipts climb 65 → 353 freed, 8,377,344 → **43,350,528 B** (line 4037, tex 2476) |
| 4038–4230 | Last 20 terminal failures (tex 2477–2496) | No receipt printed (throttle: next would be at 385); total terminal failures in log = **373** |
| 6364 | SNDSLOT carve lands late | 25,165,824 B from linear (free before=41,967,488) — linear space only reappears when arenas release, long after the texture census is decided |
| 7269 | **MAP REACHED** | Load completes; gameplay follows (state=7 frame reports to log end) |
| 7354–7357 | At MAP REACHED | `LINEAR free=11,734,528` (after BSPSLOT/arena releases); `COPY RELEASE … copies released=204 bytes returned=52,144,896` (the M5B4 success release) |

**The counterfactual, in bytes:** had M5B30 retained its failed copies the
way B24 did, the main heap would have carried ≥ 43,350,528 B of dead images
by tex 2476 — **43.1% of the entire 96 MiB main heap** — on top of the
~58.75 MB already in use at the boundary census. That is B24's death
geometry (98.8/100.6 MB) reproduced almost exactly. Instead: **zero
`Z_Malloc` failures anywhere in the 7,507-line log** (the string does not
appear), the load completed, and the run reached gameplay. The heap wall
that killed B17/B19/B24 is gone as a death cause; what remains is the
linear-heap texture ceiling, which is a different lane's problem.

Combined copy traffic in B30: failed copies freed ≥ 43,350,528 B +
successful copies released 52,144,896 B = **≥ 95,495,424 B** of main heap
returned by the two release paths in one run — against a 100,663,296 B heap.
Copy retention at B24 policy is arithmetically incompatible with this load
completing at all.

---

## 3. Question (b): what did the retention buy? (M5B25's original intent)

Read of `phase2/m5-25-impl.md` (Claude hand-back, built as-is): FAILEDCOPY's
intent was never to *use* the retained copies — it was to **stop retaining
them**. The change is +21 lines in one function; its stated purpose is
returning ~30 MB (his estimate; hardware showed the population was bigger —
45–51 MB per run across B25/B29/B30) so the 65,581-byte class of request
stops dying. The receipt line exists so the hardware log can prove the
return happened.

What the *retention* (pre-B25) bought, audited consumer by consumer:

- **Retry capability: none.** No code path re-attempts a failed build (§1.1).
  The pixels are also not the only copy of the image in any useful sense —
  a re-registration resupplies them from the renderer's own image data.
- **TexSubImage merge source: not usable.** `jkaGLTexSubImage2D` requires
  `hasImage && cpuCopy`; a failed texture has `hasImage=0`, so its copy
  could never serve a sub-update even while retained.
- **Rebuild source (demote/promote): not usable.** Those M4-era arms required
  `hasImage` too, and were deleted in M4-7 regardless.
- **Diagnostics: none.** No checksum/readback ever touched a failed copy.

Net: retention bought **zero capability** at a cost of ~123 KB average per
failure (43,350,528 / 353 printed receipts in B30; ~170 KB in B24's
population), unbounded across a load. FAILEDCOPY's free loses nothing that
was ever exercised — the impl record's claim "draws as an unbuilt texture
exactly as before" is borne out by B25–B30 logs (failed textures present as
0×0/unbuilt in census, same as pre-fix).

One honest caveat: freeing the copy forecloses a *future* retry-on-linear-
recovery feature. §2's timeline shows why that feature would be worth
little as-is: linear space only reappears at arena-release boundaries
(BSPSLOT at map reached, line 7354: free rebounds to 11,734,528 B), by which
time the renderer has long finished registering the map's textures and will
not re-present them; a retry system would need renderer-side re-registration
plumbing that does not exist, to recover textures whose source pixels the
renderer can resupply anyway if it ever does re-register. If a future lane
wants resident-texture eviction/retry, it should be designed as such — not
smuggled back as "keep the failed copies."

---

## 4. Question (c): what would releasing *more* aggressively risk?

FAILEDCOPY is already at the aggressive limit for its population — the free
happens in the failure's own call stack. Each proposed extension, assessed:

- **Free earlier (inside `texBuild`, at the first `TexInit` refusal):**
  **unsafe and pointless.** The copy is the build's *input*: the ETC1 attempt
  encodes from it, and the uncompressed RGBA8 fallback — which runs after an
  ETC refusal inside the same `texBuild` call — uploads from it. Freeing at
  first refusal would break the fallback that rescues textures whose ETC
  attempt alone fails (in B30, 232 ETC-attempt failures were followed by a
  fallback attempt; the fallback's success/failure is decided with the copy
  still live). The current point — after `texBuild` returns final failure —
  is the earliest safe point. Gain from moving it: zero bytes (the copy is
  freed milliseconds later in the same call stack either way).
- **LRU cap on failed copies:** moot. The retained failed population is
  **0 copies / 0 bytes at every instant** after each build call returns;
  the transient peak is one copy, ≤ 1,048,576 B (512×512×4; B30's largest
  single freed copy was 524,288 B). There is nothing to cap.
- **Free-at-map-entry / cap applied to the *kept* population** (successful
  single-level uncompressed copies — the only copies still retained by
  design): **this is where the real risk lives, and it is not FAILEDCOPY's
  population.** Those copies are the merge source for `TexSubImage2D`,
  whose sole caller class is dynamic textures — the RoQ cinematic and the
  bottom panel (jk_btm, tex 1). The layer's own history convicts dropping
  them: the M4-1 stub that dropped sub-updates froze the menu cinematic on
  frame 1 (M4-2/M4-3 records), and B30's log already shows
  texSubDropped=656 by log end from other causes. A map-entry purge or an
  LRU eviction that lands on the cinematic/panel texture silently freezes
  or blanks it, with only the dropped-counter as evidence. Any future
  release policy must whitelist the TexSub caller class exactly as M5B4's
  release does (mipmapped/ETC only) — FAILEDCOPY already respects that line
  by construction, since a TexSub target is by definition a *successful*
  build.
- **Fragmentation caveat (applies to the current design, worth one line):**
  freed copies return to the main-heap arena as free blocks; the B30
  boundary census shows fordblks=8,040,976 across 8,255 ordinary blocks —
  the heap is fragmented, so "43 MB freed" is not "43 MB contiguous."
  Empirically it was enough (zero Z_Malloc failures, load completed), but a
  future single very large main-heap request could still fail on contiguity
  rather than totals. That is an argument about allocator geometry, not
  about copy policy — retaining copies would only make it worse.

---

## 5. Verdict for M5B31

**KEEP FAILEDCOPY exactly as shipped in M5B25–M5B30.** It costs nothing
(no consumer, no retry, no diagnostic value lost), it is already maximally
early (same call stack as the failure, after the fallback attempt that
needs the copy as input), and it is the proven difference between B24's
main-heap death at 98.8/100.6 MB and B30's completed load with zero
Z_Malloc failures. Do not CAP it (population is zero between builds) and do
not extend release pressure onto the successful single-level copies without
whitelisting the TexSub/cinematic/panel class.

**Do not credit or blame FAILEDCOPY for the white/noise world.** The 373
failed textures in B30 failed in the *linear* heap (`LINEAR free=768` at the
map-load boundary; 32,505,856 B of the 48 MiB linear heap pre-carved by
MAPGLA/IMAGESLOT/MUSIC before the first texture). Copy policy moves main-heap
bytes only. The texture-residency fix belongs to whichever lane owns linear
heap geometry / texture format budgets.

**Build-tree warning:** build M5B31 from the live `phase2/` tree.
`m45-build-tree/` is a pre-M5B25 snapshot in which the retention bug is
still live (§1.2).

### Byte-math summary

| Figure | Bytes | Source |
|---|---|---|
| Main heap (declared) | 100,663,296 (96 MiB) | m5b30.log line 5 |
| Linear heap (declared) | 50,331,648 (48 MiB) | m5b30.log line 5 |
| Linear pre-carved at zone init | 32,505,856 (11,534,336 + 8,388,608 + 12,582,912) | lines 39–41 |
| Linear free at map-load boundary | **768** | line ~1478 |
| FAILEDCOPY freed, last printed receipt (tex 2476) | 43,350,528 / 353 copies | line 4037 |
| Terminal texture failures, whole log | 373 (605 fail lines incl. 232 ETC attempts) | log count |
| Average failed copy | 122,806 B (43,350,528 / 353) | derived |
| Failed-copy bytes as share of main heap | 43.1% (printed receipts alone) | derived |
| M5B4 success copies released by MAP REACHED | 52,144,896 / 204 copies | line 7357 |
| Combined copy bytes returned in B30 | ≥ 95,495,424 | derived |
| B24 pre-fix death point | heap 98.8/100.6 MB used; 65,581 B request died; ~30 MB / 181 failed copies held | m5-25-impl.md |
| Z_Malloc failures in B30 | **0** | log (string absent) |
