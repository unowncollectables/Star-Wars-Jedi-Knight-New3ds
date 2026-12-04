# M1 Audit — Fog LUT indexing in the clean-room GL layer

Scope: `gl-layer/src/gl_core.c` (`fogEmit`, `extractNearFar`, `jkaClipRows`),
`gl-layer/src/gl_state.c` (fog setters), `gl-layer/src/gl_matrix.c`
(`jkaGLOrtho`, `jkaGLDepthRange`), status doc open item 3
("Fog LUT indexing … verify against the M1 fog test quad").

Ground truth used:

- `/opt/devkitpro/libctru/include/c3d/fog.h`:
  `FogLut_CalcZ(depth,near,far) = far*near/(depth*(far-near)+near)`,
  so in CalcZ's argument, depth 0 = far plane, 1 = near plane.
- The installed `libcitro3d.a`, disassembled (`fog.o`): the actual code of
  `FogLut_FromArray`, `FogLut_Exp`, and `C3D_FogGasMode`. This is decisive
  for point 1 — the header alone does not document the array layout.
- 3dbrew, GPU internal registers: the fog LUT is **128 elements**, each
  `bits 0–12: fixed1.1.11, difference from next element`,
  `bits 13–23: fixed0.0.11, value`; and `GPUREG_TEXENV_UPDATE_BUFFER`
  bit 16 is "Z flip (0 = don't flip, 1 = flip)" — the register
  `C3D_FogGasMode` writes (its disassembly puts the `zFlip` argument at
  bit 16).
- Citra's PICA rasterizer (the de-facto hardware semantics reference),
  fog combiner, verbatim logic:

  ```c
  if (fog_flip) fog_index = (1.0f - depth) * 128.0f;
  else          fog_index = depth * 128.0f;
  fog_i = clamp(floor(fog_index), 0, 127);  fog_f = fog_index - fog_i;
  fog_factor = clamp((lut[fog_i].value + lut[fog_i].difference * fog_f) / 2047.0f, 0, 1);
  output = fog_factor * output + (1.0f - fog_factor) * fog_color;
  ```

  Two facts follow: (a) the LUT is indexed by **depth × 128** (not × 255),
  with the per-entry *difference* field interpolating inside each
  1/128-wide depth slice; (b) the LUT value is the **visibility weight on
  the fragment colour** — i.e. exactly the OpenGL fog factor `f` in
  `C = f·C_fragment + (1−f)·C_fog`. citro3d's own `FogLut_Exp` agrees:
  it stores `exp(−(density·z)^gradient)`, the GL visibility factor,
  which is ≈1 at the near plane and ≈0 at the far plane.
- The layer's depth convention (gl_core.c header + clip-space analysis):
  clip z folded to [−1, 0], buffer depth = −z/w, **1.0 at near, 0.0 at
  far**. This matches citro3d's own tilt matrices.

Notation below: `s` = positive eye distance of a fragment, `n`/`f` =
projection near/far, `B` = the layer's buffer depth (−z/w),
`zw01` = standard GL window depth under the default depth range
(0 at near, 1 at far).

---

## 1. fogEmit LUT construction — **BUG** (two independent defects; the depth→z inversion itself is correct)

### 1a. The depth→z inversion is CORRECT (perspective and ortho)

Perspective. For a standard GL perspective projection, window depth as a
function of eye distance is

```
zw01(s) = f·(s − n) / ( s·(f − n) )        (0 at s=n, 1 at s=f)
```

The layer's buffer depth under the default depth range is the mirror of
this (near = 1): `B = 1 − zw01`. Inverting,

```
1 − B = f·(s−n)/(s·(f−n))
   ⇒  s = f·n / ( B·(f−n) + n )  =  FogLut_CalcZ(B, n, f).   ∎
```

So `FogLut_CalcZ(d01, nearZ, farZ)` is exactly the right inverse for a
fragment whose buffer depth is `d01`. Endpoints: `d01=0 → z = f·n/n = f`
(far) ✓; `d01=1 → z = f·n/f = n` (near) ✓. Monotonic: denominator grows
with `d01`, so `z` decreases strictly as buffer depth increases
(fragments get nearer) ✓.

Ortho. For GL ortho, `z_ndc = (2s − f − n)/(f − n)` (w = 1). The layer's
fold (default range) gives `B = (1 − z_ndc)/2 = (f − s)/(f − n)`, hence
`s = f − B·(f − n)` — precisely the code's
`z = farZ − d01·(farZ − nearZ)`. Endpoints: `d01=0 → f`, `d01=1 → n` ✓,
linear and monotonic ✓.

**The z-recovery half of fogEmit is right. What is done with the z is
not — twice over.**

### 1b. The factor formulas are the complement of what the hardware applies — BUG

GL defines the fog factor `f` (the weight hardware puts on the fragment
colour, per the Citra combiner above and per `FogLut_Exp`):

| Mode | GL / hardware factor | fogEmit computes |
|---|---|---|
| LINEAR | `(fogEnd − z) / (fogEnd − fogStart)` | `(z − fogStart) / span` = **1 − f** |
| EXP | `exp(−density·z)` | `1 − exp(−density·z)` = **1 − f** |
| EXP2 | `exp(−(density·z)²)` | `1 − exp(−(density·z)²)` = **1 − f** |

fogEmit stores the fog *amount* (weight on the fog colour); the LUT
holds the *visibility* (weight on the fragment colour). Endpoint check,
LINEAR: at `z = fogStart` the fragment must be unfogged (factor 1);
fogEmit stores 0. At `z = fogEnd` it must be fully fogged (factor 0);
fogEmit stores 1. EXP at `z → 0`: must tend to 1; fogEmit tends to 0.
So even with perfect indexing, fog strength is inverted: the nearest
geometry is fogged hardest and the far plane is clear. The rebuild log
line in fogEmit ("entry 0 is the far end … factors must run high ->
low") encodes this wrong convention — under the hardware convention the
values must run **low (far, entry 0) -> high (near, last entry)**.

Fix sketch: drop the complement in all three branches —
`f = (fogEnd − z)/span` (clamp [0,1] as now), `f = expf(−density·z)`,
`f = expf(−(density·z)²)` — and flip the log line's expectation.

### 1c. The array passed to FogLut_FromArray is in the wrong layout — BUG (the larger defect)

fogEmit builds `data[256]` as 256 absolute samples at `d01 = i/255` and
hands it to `FogLut_FromArray`. That is not the function's input format:

- `C3D_FogLut` is `u32 data[128]`; the hardware table has **128**
  entries (3dbrew, above).
- `FogLut_FromArray` disassembly (installed libcitro3d.a, `fog.o`):
  the loop runs exactly **128** times. Entry `k`'s value field
  (bits 13–23) is built from `data[k]` (×2048, clamped, `<<13`), and
  entry `k`'s difference field (bits 0–12) is built from
  **`data[128 + k]`** (×2048, clamped to [−4096, 4095], `& 0x1FFF`).
  `data[128..255]` are never read as values — they are the
  interpolation differences.
- The canonical caller, `FogLut_Exp`, constructs exactly that layout:
  it evaluates values `v_k` at depths `k/128` for k = 0..128 (its
  step constant is 1/128 and its z is `FogLut_CalcZ(k/128, …)`),
  stores `v_0..v_128`, and stores slot `128 + k = v_{k+1} − v_k`.

Consequences for fogEmit's array:

1. **Only the far half of the depth range is ever sampled as values.**
   Hardware entry `k` (which serves buffer depths around `k/128`,
   0 → 0.992) receives fogEmit's sample at depth `k/255`
   (0 → 0.498). Entry 127 holds the factor for depth ≈ 0.5 instead of
   ≈ 0.99; fragments nearer than depth 0.5 all clamp/interpolate
   around that mid-range entry and never reach the near-plane factor.
2. **The difference fields are garbage.** Slot `128 + k` receives an
   absolute factor sampled at depth `(128+k)/255` (≈ 0.5…1.0, magnitude
   up to ~1.0, i.e. up to ~2048 fixed-point counts) where the true
   difference `v_{k+1} − v_k` belongs (a per-1/128-step increment —
   typically a few counts, at most a few tens). Hardware interpolation
   computes `value_k + difference_k · frac` within each slice, so the
   applied factor ramps steeply upward across every 1/128 depth slice
   and drops back at the next entry — a clamped sawtooth, not the
   intended curve. Example (EXP, density 0.02, n=1, f=100): entry 64's
   stored difference is ≈ 53 counts where the true successive
   difference is ≈ 2 counts; with denser fog or a LINEAR window the
   stored "differences" approach full scale, pinning most of each
   slice at the clamp.

Note the M1 corroboration log prints `data[0], data[64], … data[255]`
from the *intended* array — `data[128..255]` never become LUT values,
so the log cannot corroborate what the hardware holds.

Fix sketch (uniform for all three modes, mirroring `FogLut_Exp`'s
layout): evaluate 129 samples `v_k = factor(z(k/128))`, k = 0..128
(with the corrected factor formulas of §1b and the §1a inversions);
set `data[k] = v_k` for k < 128 and `data[128 + k] = v_{k+1} − v_k`.
(For EXP/EXP2, `FogLut_Exp(&lut, density, gradient = 1 or 2, near,
far)` does this natively, but only for the perspective case; the
manual layout keeps LINEAR and ortho on the same path.)

**Verdict: BUG.** fogEmit's z inversion is correct, but the stored
values are complemented (§1b) and the array layout fed to
`FogLut_FromArray` is wrong (§1c). Status-doc open item 3 is therefore
not a "verify on hardware" item — it is a code fix. The M1 fog test
quad, if run against the current code, would show inverted,
sawtoothed fog, not a convention mismatch of one sign.

---

## 2. extractNearFar — **CORRECT**

Perspective. The renderer builds the standard GL frustum matrix
(rd-vanilla `tr_main.cpp`, `R_SetupProjection`):
`p[10] = −(f+n)/(f−n)`, `p[14] = −2fn/(f−n)`, `p[11] = −1`
(column-major; the layer's own stack stores the same layout, and
`extractNearFar` reads the PROJECTION stack only, which is the right
matrix). Then

```
p[10] − 1 = (−(f+n) − (f−n)) / (f−n) = −2f/(f−n)
n_code = p[14] / (p[10] − 1) = (−2fn/(f−n)) / (−2f/(f−n)) = n   ✓
p[10] + 1 = (−(f+n) + (f−n)) / (f−n) = −2n/(f−n)
f_code = p[14] / (p[10] + 1) = (−2fn/(f−n)) / (−2n/(f−n)) = f   ✓
```

No sign error, no n/f swap. The guards (`f > n`, `n > 0`) reject
degenerate recoveries, and the `p[11] == −1.0f` perspective test is
exact against the matrix the renderer actually loads (it writes the
literal −1).

Ortho. The layer's `jkaGLOrtho` builds `A = p[10] = −2/(f−n)`,
`B = p[14] = −(f+n)/(f−n)` (same form as any standard GL ortho):

```
B + 1 = (−(f+n) + (f−n)) / (f−n) = −2n/(f−n)
n_code = (B + 1)/A = (−2n/(f−n)) / (−2/(f−n)) = n   ✓
B − 1 = (−(f+n) − (f−n)) / (f−n) = −2f/(f−n)
f_code = (B − 1)/A = (−2f/(f−n)) / (−2/(f−n)) = f   ✓
```

Matches the comment in the code. No swap.

Minor footnote (not a verdict change): the ortho guard requires
`n >= 0`. An ortho projection with a negative near plane
(e.g. a −1…1 2D ortho) fails recovery and falls back to the fog
window as near/far with `isPersp = 0` — degraded but bounded, and
fog is not normally enabled for those draws. Also, if the perspective
recovery fails its guards, the code does not fall through to the
ortho branch (it is `else if`) and goes straight to the same
fallback — again bounded and reasonable.

**Verdict: CORRECT** (both branches, algebraically and against the
matrices actually built).

---

## 3. LUT rebuild cache key (`jkaFogKey[8]`) — **BUG (latent)**, plus waste

The LUT data, as built by the loop, depends on exactly:
`fogMode`, `fogDensity`, `fogStart`, `fogEnd`, `nearZ`, `farZ`, and
`persp` (which selects `FogLut_CalcZ` vs the linear remap — and is
also forced to 0 by extractNearFar's fallback path).

The key stores: mode, density, start, end, nearZ, farZ,
**fogColor[0]**, **fogColor[2]**.

- **fogColor[0] / fogColor[2]: waste, not a correctness bug.**
  The LUT data does not depend on the fog colour at all — the colour
  is emitted separately, unconditionally, on every fogged draw via
  `C3D_FogColor(...)` in the same function. Including two of its
  components in the key only causes spurious LUT rebuilds (256
  sample evaluations) when the colour changes. (That it stores
  components 0 and 2 but not 1 and 3 confirms it is cargo, not a
  deliberate dependency.) Harmless to output.
- **Omission of `persp`: a real, latent correctness bug.**
  Two projection states can produce identical `(nearZ, farZ)` with
  different `persp` — e.g. a perspective projection with n=1, f=100
  and an ortho projection with n=1, f=100 (or the extractNearFar
  fallback returning the fog window with `persp = 0` where a valid
  ortho with the same numbers exists). The key compares equal, the
  stale LUT is kept, and the z-from-depth mapping is the wrong
  family: at buffer depth 0.5 with n=1, f=100, the perspective
  inverse gives z ≈ 1.98 while the ortho inverse gives z = 50.5 —
  the mid-range fog is not slightly off, it is a different curve.
  Trigger condition: switching projection type (world perspective ↔
  ortho view/portal) while fog parameters and near/far are
  unchanged and fog stays enabled across the switch. Fix sketch:
  `key[6] = (float)persp;` in place of one colour slot (keep the
  array at 8 floats; drop both colour components).
- Forward note: the LUT as built also does not depend on
  `glDepthRange` — that is the point-5 caveat, not a key bug today.
  But if point 5 is ever fixed by renormalising depth inside the
  LUT build, `depthNear`/`depthFar` become LUT inputs and **must**
  be added to the key at the same time.

**Verdict: BUG (latent) for the missing `persp`; the colour slots are
confirmed waste, not a correctness issue.**

---

## 4. `C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, false)` — **CORRECT**

`zFlip` lands at bit 16 of `GPUREG_TEXENV_UPDATE_BUFFER`
("Z flip: 0 = don't flip, 1 = flip"), and the hardware index is
`zFlip ? (1 − depth)·128 : depth·128` (Citra combiner, above), where
`depth` is the PICA fragment depth.

citro3d's own convention — the one its LUT builders assume — is the
layer's convention: `Mtx_PerspTilt`'s z row gives clip z/w = −1 at
the near plane and 0 at the far plane (verified in the Build-6
clip-space analysis), so buffer depth −z/w is 1 at near, 0 at far,
identical to this layer's fold. `FogLut_Exp` pairs hardware entry k
with `FogLut_CalcZ(k/128, …)`, i.e. entry k is *for* buffer depth
k/128. With `zFlip = false`, a fragment at buffer depth B reads
entry ≈ B·128 — the entry built for exactly that depth. With
`zFlip = true` it would read entry ≈ (1−B)·128, mirroring the table
(near fragments would get far-plane factors). Since the layer
reproduces citro3d's depth convention exactly, **false is the right
setting**; flipping it would introduce the very reversal it might
naively seem to guard against.

**Verdict: CORRECT.** (This verdict is about index direction only;
it does not mitigate the §1b/§1c value and layout bugs.)

---

## 5. Non-default glDepthRange — **CAVEAT** (real break of the fog inverse, bounded scope)

fogEmit's inverse (§1a) assumes `B = 1 − zw01`, which holds only for
the default range. The layer folds the depth range into the MVP
z-row (`jkaClipRows`: `a = (df−dn)/2`, `b = −(dn+df)/2` over the GL
z/w rows, with dn = `depthNear`, df = `depthFar`). A fragment's
buffer depth then becomes

```
B = −(a·z_ndc + b) = df − (df − dn)·zw01(s),     zw01 as in §1a
```

(endpoints: s = n → B = df; s = f → B = dn — the range is mirrored,
as everywhere in this layer's inverted-depth design). The correct
inverse is therefore

```
z_correct = FogLut_CalcZ( (B − dn) / (df − dn), n, f )
```

i.e. B must first be renormalised from [dn, df] back to [0, 1].
fogEmit instead feeds B raw into `FogLut_CalcZ`, which is exact only
when dn = 0, df = 1. (In real GL this problem does not exist: GL fog
is a function of eye z, and glDepthRange never touches it. It exists
here only because the PICA fog unit indexes by buffer depth, so any
remapping of buffer depth corrupts a depth-based reconstruction.)

Magnitude, by range:

- **(0, 0.3)** — B ∈ [0, 0.3]. A near-plane fragment (B = 0.3) is
  misread as `CalcZ(0.3)`; with n = 4, f = 2048 (JK-scale values)
  that is ≈ 13.3 instead of 4 — distance overestimated ≈ 3.3×, so
  the fragment is fogged as if much farther away. The far end
  (B = 0 → z = f) stays exact; everything between is compressed
  onto the wrong part of the hyperbola.
- **(0, 0)** — B ≡ 0 for every fragment: all read as z = f
  (maximum fog / zero visibility), regardless of distance.
- **(1, 1)** — B ≡ 1: all read as z = n (no fog), regardless of
  distance.

Where rd-vanilla actually uses non-default ranges (grep of
`phase2/m2/rd-vanilla` for `qglDepthRange`):

- **World rendering proper is unaffected**: `RB_RenderDrawSurfList`
  (`tr_backend.cpp`) keeps world surfaces at case 0 = (0, 1).
- **(0, 0.3)** in the same function (and its post-render loop) for
  `RF_DEPTHHACK` entities — the first-person view models — and
  **(0, 0)** for `RF_NODEPTH` entities. These are real shipping
  draws; the caveat applies to them whenever fog is enabled for the
  draw (fog in this renderer is per-shader/per-fogNum, so the
  exposure is "view-model / no-depth entities drawn under a fogged
  shader", not every frame).
- **Sky**: `tr_sky.cpp` — `RB_DrawSun` uses (1.0, 1.0);
  `RB_StageIteratorSky` uses (1.0, 1.0), or (0.0, 0.0) under
  `r_showsky`; both restore (0, 1) afterwards. Sky fragments are the
  worst case semantically: at eye distance ≈ f they should take the
  far factor, and under (1, 1) they would take the near factor
  (no fog) if fog is enabled for the sky draw.
- **Debug-only**: `tr_shade.cpp` DrawTris / DrawNormals (0, 0) and
  `tr_main.cpp` `R_DebugPolygon` (0, 0), all restored to (0, 1) —
  `r_showtris`/debug paths where fog is not a shipping concern.

Fix sketch, if the coordinator wants it closed: renormalise inside
fogEmit — build the LUT over `d01` as now but evaluate the hardware
depth as `B = df − (df−dn)·(1 − d01)`… equivalently sample
`z = CalcZ((B − dn)/(df − dn))` per entry — and add
`depthNear`/`depthFar` to the rebuild key (see §3). Or accept and
document: default-range world rendering — the overwhelmingly common
fogged case — is exact.

**Verdict: CAVEAT** — the inverse genuinely breaks under
non-default glDepthRange, with total (pinned-to-one-end) error for
the degenerate (0,0)/(1,1) ranges and ≈3× distance error at the
near end of the (0, 0.3) view-model range; the main world pass uses
(0, 1) and is unaffected.

---

## Summary

| # | Point | Verdict |
|---|---|---|
| 1 | fogEmit LUT construction | **BUG** — z inversion correct (§1a), but factor formulas are complemented vs the hardware/GL visibility factor (§1b), and the 256-absolute-sample array violates `FogLut_FromArray`'s 128-value + 128-difference layout (§1c) |
| 2 | extractNearFar (persp + ortho) | **CORRECT** |
| 3 | Cache key `jkaFogKey[8]` | **BUG (latent)** — omits `persp`; colour slots are waste only |
| 4 | `zFlip = false` | **CORRECT** for this layer's (citro3d's) depth convention |
| 5 | Non-default glDepthRange | **CAVEAT** — breaks the fog inverse as derived; world pass (0,1) unaffected; view-model (0,0.3), RF_NODEPTH (0,0), and sky (1,1)/(0,0) draws exposed when fogged |

Net: status-doc open item 3 should be reclassified from
"hardware-verify" to a code fix in `fogEmit` (§1b + §1c, with §3's
one-line key fix riding along). No other fog-path code needs to
change: the setters in gl_state.c record all parameters faithfully,
`extractNearFar` and the `zFlip` choice are right.
