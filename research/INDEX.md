# Jedi Knight Deep-Research Dossier — Index

**Programme:** exhaustive deep research on porting **Jedi Academy (first)** and **Jedi Outcast (second)** to the New 3DS via OpenJK / id Tech 3.
**Commissioned:** Dec 3, 2026, by Nate ("6 hours of straight research… I wanna see when I wake up what it's looking like").
**Companion documents:** `~/workspace/jedi-knight-audit.md` (the audit) and `~/workspace/jedi-knight-full-plan.md` (the plan). This dossier goes deeper than both and corrects both where the evidence demanded it. Neither was edited by this programme.

## Start here

- **[SYNTHESIS.md](SYNTHESIS.md)** — the wake-up read. Verdict first: what changed, what survived, what Phase 0 should now be.

## Chapters (one per research stream)

| # | Chapter | What it settles |
|---|---|---|
| 01 | [01-source-deep-dive.md](01-source-deep-dive.md) | The actual OpenJK tree, read as code (HEAD e0d2d8e, Dec 1 2026): module map, rd-vanilla's real GL profile, the parser-complete shader-keyword inventory, Ghoul2/ICARUS internals, native-module mechanics, the real JK2-SP hardening catalogue (10 sourced items). |
| 02 | [02-ioquake3ds-teardown.md](02-ioquake3ds-teardown.md) | The key precedent, torn down: ioQuake3DS is stock renderergl1 on **picaGL**, not a citro3d/TEV port; threading, 800px mode, input, audio shape, and the code-vs-concept reusability verdict. |
| 03 | [03-arm-gles-precedents.md](03-arm-gles-precedents.md) | ARM/GLES history of this codebase: **JAVITA/JK2VITA** (the new closest precedent), the OpenPandora crowd cliff, Raspberry Pi numbers, Android lines, and the settled answer on upstream GLES (there is none). |
| 04 | [04-content-measurements.md](04-content-measurements.md) | Verified retail archive sizes for both games, Spike C level candidates ranked by proxy evidence, biggest saber fights counted, the **RoQ inventory settled**, save-system structure from source, full per-mission risk ladders for both games. |
| 05 | [05-3ds-ground-truth.md](05-3ds-ground-truth.md) | Platform truth from primary sources (3dbrew, libctru/citro3d code): the app profile is **178 MB, not 176**, TEV/texture-unit reality, stereo cost (unmeasured anywhere — a gap), NDSP vs the plan's audio design, core allocation, IRRST C-Stick, SD/load-cost analysis. |
| 06 | [06-plan-stress-test.md](06-plan-stress-test.md) | Adversarial pass over the full plan, assumption by assumption: CONFIRMED / WEAKENED / BROKEN with corrections. Headline: no kill-shot; several repricings. |

## Downloads (per Nate's permission — source, tools, docs only; **no game data was fetched**)

Stored under `downloads/`, by stream, with provenance noted in each chapter:

- `downloads/stream2/` — ioQuake3DS sources log (`SOURCES.md`); the clone itself was inspected in /tmp per that stream's original brief.
- `downloads/stream3/` — local clone of `JACoders/OpenJK` (grepped directly for the GLES question); OpenGames clone incomplete (execution-risk flag) — its gyro code was **not** code-read; flagged as follow-up.
- `downloads/stream4/` — shallow clones of `JACoders/OpenJK` (GPL-2.0) and Debian's `game-data-packager` (checksum-verified retail .pk3 inventories — the source of the exact archive sizes in ch. 04).
- `downloads/stream5/` — libctru, citro3d, picasso, ioQuake3DS, 3ds-examples (repos + URLs in ch. 05 §0).
- `downloads/stream6/` — OpenJK (HEAD e0d2d8e) and ioQuake3DS clones, read-only.
- Stream 1 cloned OpenJK to /tmp (read as plain text only; never built or run — declared in ch. 01).

**Explicitly not downloaded:** the commercial game data (.pk3 assets) for either game. Two measurements genuinely need it (the counted shader census and per-BSP level sizes) and both are flagged in the synthesis as Phase-0 bench tasks against **Nate's own** copies — the plan's §6.1 inventory tool already exists for exactly this.

## Method note

Every chapter separates VERIFIED (seen at the primary source) from CLAIMED (a project's own statement) from UNVERIFIED (checked, couldn't settle — with what was tried). Where this dossier contradicts the earlier audit or plan, the chapter shows the primary evidence for the correction.
