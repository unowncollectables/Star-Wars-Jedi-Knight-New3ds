# Phase 0 — Save fixture (PC-side round-trip)

**Status update (Dec 3, 2026): RUNG 1 PROVEN END-TO-END.** The desktop
build (see `desktop-build.md`) ran Nate's retail data, loaded `t1_inter`,
and wrote a real ojk save — `fixtures/auto_t1_inter.sav` (24,326 bytes,
sha256 prefix `9628b080569e4bf5`; the engine's own autosave at map entry).
A separate run loaded it back (`Loading... auto_t1_inter` → server init →
map reloaded, exit 0, no format errors). On disk the first chunk reads
`REV_` + version 4 (the `_VER` chunk id serialised little-endian) — the
source format below, observed byte for byte. Rung 2 (effects-heavy
mid-level save) and rung 4 (PointerTag/ICARUS-cap probes) still need
gameplay sessions; rung 3 waits for JK2 data; rung 5 waits for the first
ARM build. Manifest: `fixtures/MANIFEST.md`.

**Original status: fixture plan specified; generation pending the desktop
build.** This file records what Round 2 task7 proved from source, what the
fixture must demonstrate, and the exact ladder — so the moment the desktop
engine runs with Nate's data staged, the fixture is mechanical.

## What task7 already proved from source (no fixture needed)

- OpenJK SP saves are written by `ojk::SavedGame`
  (`code/qcommon/ojk_saved_game.{h,cpp}`): chunked binary, first chunk
  `_VER` gated on `iSAVEGAME_VERSION`, optional RLE compression
  (`sv_compress_saved_games`), written to a temp name and renamed —
  crash-safe, matching Nate's save-protection standard.
- Serialization is field-by-field typed writes with **no byte-swapping**
  (the source carries literal `// FIXME Byte order` comments on the
  read/write paths in `ojk_saved_game_helper.h`). x86-64 and ARM11 are
  both little-endian with identical IEEE-754 floats, and the archiver
  layer writes fields individually (no raw struct dumps), so **a save
  written by the desktop build is expected to load in a future ARM
  build of the same OpenJK version, and vice versa.**
- **Retail-exe save import is out of scope, permanently:** upstream
  issue #1275 shows retail-JK2 mid-level saves lose world effects in
  OpenJK even though the container loads. The port promises
  OpenJK↔OpenJK saves only.
- The 2014 Bespin-transition autosave crash (#597) is dead by
  replacement — the crashing subsystem (`SG_WriteSavegame`) no longer
  exists; `ojk::SavedGame` replaced it. The Bespin transition stays on
  the ladder as a *fixture*, not a fear.

## The fixture ladder (run in order, PC desktop build + Nate's data)

1. **Round-trip, same build:** start JKA SP, save mid-level (Yavin
   opening), quit, load. Proves the writer/loader pair on this exact
   tree (HEAD e0d2d8e) before any portability claim is layered on.
2. **Effects-heavy mid-level save:** save inside a level with active
   ICARUS scripting, Ghoul2 instances in combat poses, and weather/efx
   state running (t2_rancor or vjun1 are the natural candidates) —
   this is the #1275 *class* of bug (world-state restore divergence)
   tested against the ojk format itself. Load and diff observable state
   (scripted sequences continue, effects resume, NPC states sane).
3. **Bespin-transition fixture:** force the autosave at a level
   transition of the class that produced #597 (JK2 mode, Bespin) —
   regression fixture for the replaced subsystem. JK2 SP is Phase 3,
   so this rung waits for the JK2 engine's turn; it is recorded here
   so it is not lost.
4. **PointerTag + ICARUS-cap probes (task7's caveats):** a save with
   pointer-typed fields exercised (targeted saves around scripted
   object references) and a save in the most ICARUS-dense JKA scene
   available, watching for the serializer's hard 100 KB ICARUS buffer
   cap. A cap hit is a *finding*, not a fixture failure — it prices a
   real retail-content risk.
5. **Cross-endian confirmation (deferred by design):** the same save
   files load in the first ARM build (Phase 0 Spike hardware builds).
   Fixtures 1–4 are generated on PC precisely so this rung is a load
   test, not a debugging session. Fixture files will be kept in
   `phase0/fixtures/` with a manifest (build HEAD, level, rung) when
   generated.

## Proven vs pending

- **Proven (source-level):** format, version gate, endianness argument,
  crash-safety, #597 dead, #1275 scope decision.
- **Pending (needs the running desktop build):** rungs 1, 2, 4 —
  generation and load-back on this tree with Nate's retail data.
- **Pending (needs JK2 phase):** rung 3.
- **Pending (needs ARM build):** rung 5 — the actual portability proof.
  Until then, portability is a source-backed expectation, labelled as
  such everywhere it is cited.
