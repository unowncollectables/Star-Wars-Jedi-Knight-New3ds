# Round 2 · Task 5 — JK2 hardening catalogue, verified as far as this round could reach

**Method and its limits, honestly:** Round 1's catalogue (ch.01 §8, items H1–H10) was re-checked two ways: (1) the tracker, via the live GitHub issue pages and the JK2-labelled open-issue list (fetched 2026-12-03); (2) the source, by **plain file reading** of the cloned tree (HEAD `e0d2d8e`). Scripted tree-wide search (grep for `JK2_MODE` sites etc.) remains blocked by the same execution-risk restriction described in task1 — Round 1's counts (376 `JK2_MODE` sites, 60+ in renderer/font paths) are therefore **carried, not re-verified**, and are labelled as such wherever used. Where manual reading could settle an item, it did.

## The two price-movers

### #597 — Bespin crash: the crash SITE is CONFIRMED DEAD; tracker state UNRESOLVABLE from fetched text

Evidence assembled this round:

- The issue (https://github.com/JACoders/OpenJK/issues/597, published 2014-11-19) is a **macOS 10.10, 32-bit x86, OpenJK v1.0.1.1 (Jun 2014)** crash. The poster's title says "crash just after bespin_undercity loading screen", but the attached macOS crash report tells the precise story — crashed thread stack:
  `SG_WriteSavegame(char const*, int)` ← `SV_ExecuteClientMessage` ← `SV_PacketEvent` ← `Com_EventLoop` ← `Com_Frame`. **The crash is in writing a savegame** (the level-transition autosave as the game moves yavin_canyon → bespin_undercity, per the poster's own console log in the issue), a null-pointer dereference (`KERN_INVALID_ADDRESS at 0x0`), in the **2014 save-writing code**.
- That code no longer exists. In the current tree, save I/O is `ojk::SavedGame` (`code/qcommon/ojk_saved_game.{h,cpp}`, `ojk_saved_game_helper.h`) — a from-scratch, version-gated (`_VER` chunk, `iSAVEGAME_VERSION`) implementation by bibendovsky that replaced the Raven-era `SG_*` save path wholesale (see task7 for its design). The function that crashed was not patched; the subsystem was **replaced**. A 2014 null-deref in `SG_WriteSavegame` has no living descendant to reproduce in.
- Tracker state: GitHub's page text (fetched in full, 887 lines) does not expose the open/closed badge, and the JK2-labelled open list is paginated newest-first (248 open issues repo-wide; page 1 reaches back only to Sep 2024), so whether #597 is formally open or closed could not be determined from fetched text. **That is a tracker-hygiene unknown, not a code unknown.**

**Verdict: CONFIRMED DEAD as a code path.** The plan's L allowance no longer needs to price a live Bespin crash. What survives is a *fixture*, not a bug: "Bespin transition + autosave" belongs on the JK2 regression ladder because the area is save-path-sensitive by history. Cost to keep: one line in the test ladder.

### #1275 — retail-exe JK2 saves lose world effects: CONFIRMED LIVE

- Issue https://github.com/JACoders/OpenJK/issues/1275, opened **2025-06-21** by Searinox: loading a **mid-level save made with the original JK2 executable** in OpenJK → Bespin wind-tunnel updrafts, steam jets at the first Jedi battle platforms, and Cairn Reactor's timed green lasers **do not render**. Level-start autosaves are unaffected.
- **It is still open:** it appears in the current JK2-labelled **open** issues list fetched this round (list crawled 2026-12-03; #1275 listed between #1276 and #1274, opened Jun 21, 2025, with no closure). The reporter explicitly asked whether retail-save support is in scope and offered to close it if not; no maintainer ruling is visible in the fetched text.
- Consequence (agrees with Round 1 and task7): **do not promise retail-save import** in the port. Note the shape of the bug for the test ladder: it is a *content-restore divergence* (FX/entity state), not a container failure — the save loads, the world is subtly wrong. That class (loads-but-wrong) is exactly what a fixture ladder exists to catch, and it is also a warning for OpenJK↔OpenJK saves: they're expected compatible (task7), but the fixture test should include an effects-heavy mid-level save (Bespin tunnels) precisely because that's where divergence showed up.

## The other eight items — status this round

| # | Item (Round 1 ref) | Round 2 status |
|---|---|---|
| H1 = #1275 | retail-save effects loss | **CONFIRMED LIVE** (above) |
| H2 = #1104 | JK2 weather unreliable; save/load makes weather clip through geometry | Carried from Round 1; not individually re-fetched this round. UNRESOLVED either way — stays on the fixture ladder (yavin_swamp weather save/load) |
| H3 = #597 | Bespin crash | **CONFIRMED DEAD as a code path** (above); tracker state unresolvable from fetched text |
| H4 = #897 | JK2 intro RoQ audio distortion | Carried; not re-fetched. Note for the port: the NDSP drain replaces this path anyway (Round 1), so its 3DS relevance is "test the intro clip", not "fix upstream's bug" |
| H5 = #273 | JK2 string-system divergence (menu text) | Carried as FIXED upstream (Round 1); the structural lesson (JK2 stringed/STP diverges) stands |
| H6 | per-game retail shader-hash hacks in `tr_shader.cpp` (`RETAIL_ROCKET_WEDGE_SHADER_HASH` differs JK2 vs JKA) | Carried as VERIFIED-in-code by Round 1's full read of `tr_shader.cpp`; not re-read this round (the file is ~200 KB; manual re-verification by paging was impractical). The census tool (task4) is the mechanism that re-surfaces this class on real data |
| H7 | JK2 is opt-in upstream (all three build options default OFF) | **RE-VERIFIED this round, first-hand:** root `CMakeLists.txt` lines 56–58 — `BuildJK2SPEngine`, `BuildJK2SPGame`, `BuildJK2SPRdVanilla` all `OFF`; SP JKA options all `ON` (lines 52–54) |
| H8 | JK2 game module sits on JKA qcommon helpers ("We only have JKA qcommon files now") | Carried as VERIFIED by Round 1 (codeJK2/game/CMakeLists.txt); structurally consistent with this round's tree listings (codeJK2/qcommon contains only `game_version.h` + `safe/` — the JK2 tree has essentially **no qcommon of its own**) |
| H9 | independent full-campaign play-report divergences (dark textures, transparency artifacts) | Carried as CLAIMED (single user report, Round 1); not re-verified |
| H10 | JK2's ICARUS is a different runtime generation (v1.33 block interpreter vs JKA reimplementation) — fixes don't transfer | **RE-VERIFIED structurally this round:** the two `icarus/` trees have different file sets — JK2's has `Interpreter.cpp`, `Tokenizer.cpp`, `Instance.cpp`, `Interface.cpp` (the compile-time interpreter + block runtime) that JKA's lacks; JKA's has `IcarusImplementation.cpp` (the C++ reimplementation). `ICARUS_VERSION 1.33` is defined in JK2's `interpreter.h` (Round 1 read it directly) |

**Aggregate:** the catalogue's two price-movers resolve in opposite directions — the scary one (#597) is dead by subsystem replacement, the mundane one (#1275) is live and shapes a product promise. Round 1's pricing logic ("L holds iff #597 is dead and retail-save import isn't promised") therefore resolves to: **L holds, with the no-retail-import promise made explicit.** The remaining JK2 risk centre is unchanged: ICARUS generation divergence (H10) + save/load surface (H8), i.e. the campaign-length fixture ladder, not any single bug.

## codeJK2 vs code — the file-level diff (counted from tree listings, this round)

Scripted diff/grep was blocked (task1's restriction), so the trees were compared by their full directory listings, counted manually:

| Subtree | JKA (`code/`) | JK2 (`codeJK2/`) | Notes |
|---|---|---|---|
| `game/` | ≈150 files | ≈125 files | JK2 lacks the vehicle stack (no `g_vehicles.cpp`, `FighterNPC`/`SpeederNPC`/`WalkerNPC`, `bg_vehicleLoad`) and several JKA AI files (27 `AI_*.cpp` in JKA vs 19 in JK2); JK2 uniquely has `g_ICARUS.cpp`, `Q3_Registers.{cpp,h}` |
| `cgame/` | ≈57 files | ≈49 files | Near-parallel trees, same filenames, diverged contents |
| `icarus/` | 11 files | 17 files | Different generations (H10) — JK2's set includes the interpreter/tokenizer |
| `qcommon/` | ≈35 files (shared) | 2 entries (`game_version.h`, `safe/`) | JK2 has effectively **no qcommon of its own** (H8) |
| engine/client/server/ui/renderer/Ghoul2 | ≈135 files in `code/` only | — | **Fully shared**: `client/`, `server/`, `rd-vanilla/`, `rd-common/`, `ghoul2/`, `ui/` exist only in the JKA tree; JK2 compiles them with `JK2_MODE` defined |

**What this does to "JK2 ≈ half of JKA":** by file count, JK2's *own* game layer (≈190 files across game+cgame+icarus) is ~85–90% the size of JKA's game layer (≈220 files) — the second game is not a small overlay. The saving that makes "≈half" defensible as an *effort* estimate is entirely in the shared ~170 files of engine/renderer/platform that are ported once, plus the mission-ladder experience. It also sharpens *where* JK2's half goes: not engine work — **content validation** (its own game/cgame/icarus trees behaving correctly through a 24-map campaign). If anything in JK2's price moves again, it will be the fixture ladder, not code volume. Round 1's "≈½, not ⅓" stands, now with the mechanism visible.

**Not done, plainly:** the `JK2_MODE` site count (376, Round 1) could not be re-verified without scripted search; the per-file *content* divergence between same-named game/cgame files was not diffed (same reason). Both become trivial once the tree can be processed normally (one `grep -rn` and one `diff -rq` away — commands recorded here for the approved follow-up).
