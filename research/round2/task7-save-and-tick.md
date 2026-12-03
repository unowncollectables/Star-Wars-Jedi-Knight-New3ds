# Round 2 · Task 7 — Save portability and the 20 Hz tick, settled from code

Both of Round 1's Step-0 paper items are answered here from the cloned source (plain text reading; paths are in the local OpenJK clone, HEAD `e0d2d8e`, 2026-12-01 — same tree Round 1 read).

## A. PC → ARM save portability: COMPATIBLE in practice, host-endian by (unfixed) design

**The format.** OpenJK SP saves are written by `ojk::SavedGame` (`code/qcommon/ojk_saved_game.{h,cpp}` + `ojk_saved_game_helper.h` + per-class archivers in `ojk_saved_game_class_archivers.h`): a chunked binary file (`read_chunk`/`write_chunk` keyed by four-char chunk IDs), opened through a version gate — the first chunk must be `_VER` with `iSAVEGAME_VERSION` matching or the load is refused (`ojk_saved_game.cpp`, `SavedGame::open`). Chunks are optionally RLE-compressed (`compress`/`decompress` in the same class; `sv_compress_saved_games` cvar controls the writer, the loader reads both). Files are written to a temporary name and renamed into place (Round 1 ch.01 §1.6) — crash-safe, matching Nate's save-protection standard.

**The endianness question — answered with the authors' own FIXME.** Serialization is field-by-field typed writes (`saved_game.write<float>(...)`, `write<uint8_t>(...)`, etc. — see the `cplane_t` archiver), and the primitive read/write paths in `ojk_saved_game_helper.h` copy raw host memory with **no byte-swapping**, annotated in the source itself:

- in-place array read: after `saved_game_->read(dst_values, dst_size)` → the literal comment **`// FIXME Byte order`**
- numeric write: after computing the destination value → the literal comment **`// FIXME Byte order`**

So the on-disk format is **host byte order, by design debt**. Consequences, stated precisely:

1. **x86-64 PC ↔ ARM11 New 3DS: compatible.** Both are little-endian; IEEE-754 floats are identical; the typed archivers write fields individually (no raw struct dumps in the archiver layer), so struct padding/alignment differences between x86-64 and ARMv6 ABIs do not leak into the file through this layer. A save written by a desktop OpenJK build should load in an ARM build of the *same* OpenJK version, and vice versa.
2. **The compatibility is incidental, not guaranteed:** it rests on (a) both hosts being little-endian (true for every plausible OpenJK target — x86, ARM, and the Switch/Vita lines are all LE), (b) `iSAVEGAME_VERSION` equality, and (c) per-game identity — a JKA save is not a JK2 save (different game modules, different chunk contents; JK2's save path is its own `codeJK2/game/g_savegame.cpp` sitting on JKA qcommon helpers, Round 1 ch.01 §8 H8).
3. **Caveats that still need a fixture test (cheap, PC-only, Step 0):** (i) pointer-typed fields go through a separate PointerTag path (offsets/indices by design — verify one round-trip), (ii) ICARUS state is inside the save (JKA's serializer has a hard 100 KB ICARUS buffer cap, Round 1 ch.01 §5.3) and is generation-specific — JK2 saves carry v1.33-generation state, (iii) Ghoul2 instance state is serialized through the same helper, so the same LE argument applies. None of these is an endianness risk; all are version/content risks, testable by generating saves on PC and loading them in an ARM (or ARM-simulated) build later.
4. **Retail-exe saves are a different question, already answered negatively for JK2:** issue #1275 (task5) shows retail-JK2 mid-level saves lose world effects in OpenJK — the *content* restore path diverges even though the *container* loads. **Recommendation stands: do not promise retail-save import.** OpenJK-to-OpenJK cross-platform saves (PC ↔ 3DS) are the supportable promise, and they make the plan's save-fixture ladder cheap: fixtures can be generated on PC.

**Verdict: Step-0 item CLOSED — PC→ARM save portability is expected to work (little-endian both sides, field-wise archivers, version-gated), with a PC-side round-trip fixture test as the confirmation, and retail-save import explicitly out of scope.**

## B. The SP fixed step: exact mechanism, from `SV_Frame`

**Location:** `code/server/sv_main.cpp`, `SV_Frame(int msec, float fractionMsec)` (read in full this round).

**Mechanism, line by line:**
- `sv_fps` is the server rate cvar ("time rate for running non-clients", declared in `sv_main.cpp`); Round 1 established its **default is 20** → `frameMsec = 1000 / sv_fps->integer` = **50 ms** per logic tick. (If `sv_fps < 1` it is forced to 10.)
- Elapsed real time accumulates into `sv.timeResidual` (plus a fractional-ms accumulator `sv.timeResidualFraction`, with a `cl_newClock` quirk that can add 1 ms when the fraction wraps).
- **Catch-up cap:** if a single frame's `msec > 1000`, it is truncated to 1000 ms ("go ahead and let time slip if the server really hitched badly") — so after a hitch the simulation *loses* time rather than spiral-of-death catching up beyond 1 s.
- If `sv.timeResidual < frameMsec`, `SV_Frame` returns having run **zero** game ticks — rendering proceeds with no new simulation.
- Otherwise it runs the game in **whole chunks**: `while (sv.timeResidual >= frameMsec) { sv.timeResidual -= frameMsec; sv.time += frameMsec; re.G2API_SetTime(sv.time, G2T_SV_TIME); ge->RunFrame(sv.time); }` — multiple ticks can execute back-to-back inside one rendered frame (up to 20 ticks after a capped 1 s hitch; typically 0, 1, or occasionally 2 at a 30 fps render rate against a 50 ms tick).
- Per tick it also stamps Ghoul2's server time (`G2API_SetTime`) — Ghoul2 animation state is tick-driven, which matters for Spike B instrumentation (below).
- After the tick loop: `SG_TestSave()` (the fake-save stress hook, normally inert), timeouts, and client messages.

**Interpolation behaviour — stated precisely:** the *server/game* side has **no interpolation**: entities exist at tick boundaries; `ge->RunFrame` advances the world in discrete 50 ms steps. What the player sees between ticks is the client/cgame side's business (snapshot interpolation and prediction in `code/cgame/cg_snapshot.cpp`/`cg_predict.cpp`, the standard Q3-family machinery) — rendering is fully decoupled from the tick, which is exactly why a 30 fps render over a 20 Hz simulation is coherent, and why Round 1's reframing of the locked-30 gate holds.

**What this specifies for Spike B (the crowd/Ghoul2 CPU spike), concretely:**
1. **Gate on tick cost, not frame cost.** The unit of failure is one `ge->RunFrame(sv.time)` execution (game logic + NPC AI + ICARUS dispatch + Ghoul2 server-side time advance for all active entities). A spike that averages logic over rendered frames will hide exactly the bursts that break pacing: at 30 fps render, a tick frame carries a full 50 ms-step of simulation; a non-tick frame carries none.
2. **Report the distribution:** per-tick ms (median / p95 / max) in the fixture fight, plus *ticks-per-render-frame* histogram. The kill line from the plan (>16 ms logic) applies to **tick frames** — and the honest pacing question is whether tick frame (logic) + render submission stays inside 33.3 ms, since catch-up ticks and rendering coincide on the same frame after any hitch.
3. **Worst case is bounded and known:** the catch-up loop can stack at most 20 ticks (1 s truncation) — a pathological case only reachable after a ≥1 s hitch (e.g. a level-load stall bleeding into gameplay); the fixture should include one forced-hitch measurement so the recovery shape is on record.
4. **`sv_fps` is a feel-parity item, not a free knob:** raising it changes tick-tuned behaviours (Round 1 noted Force-lightning-class effects); the port ships 20, and any experiment changing it is a gameplay change requiring Nate's sign-off, same class as the Ghoul2 hit-model rule.
