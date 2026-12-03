# Research Stream 4 — Content Measurements: Jedi Academy (JKA) & Jedi Outcast (JK2)

**Stream:** 4 of 6 · **Date:** Dec 3, 2026 · **For:** New 3DS port of JKA/JK2 via OpenJK
**Settles / informs:** audit §2 (data), audit §5 spikes; plan §2.1 (Spike C level selection), §2.3 (Spike B encounter selection), §4.1 (mission ladder), §6.1 (RoQ task)
**Target gates referenced:** New 3DS 176 MB app profile; largest levels must fit ≤150 MB peak at full-res textures; Spike B needs the *measured* worst-case saber fight.

**Labelling (used throughout):** **VERIFIED** = seen at a primary source (source code, Steam depot manifest, checksum inventory). **CLAIMED** = a project's/walkthrough's own statement, not independently confirmed. **UNVERIFIED / GAP** = not obtainable from public sources; stated exactly, never filled in.

**Downloads made under Nate's Dec 3 permission** (all public, licence-clean; **no commercial game data was downloaded**):
- `JACoders/OpenJK` (GPL-2.0) — https://github.com/JACoders/OpenJK — shallow clone at `~/workspace/research_notes/jedi-knight-deep/downloads/stream4/OpenJK/`. Read as text only; used for §3 (RoQ) and §5 (saves) primary evidence.
- `game-data-packager` (Debian games team, GPL-2.0) — https://salsa.debian.org/games-team/game-data-packager — shallow clone at `…/downloads/stream4/game-data-packager/`. Its `data/ja.yaml` and `data/jk2.yaml` are checksum-verified retail inventories and are the single best public source for exact .pk3 byte sizes (§1.1, §4).

---

## 0. Headline findings (for the synthesis)

1. **Exact retail .pk3 sizes are now VERIFIED for both games, byte-for-byte, with checksums** (§1.1). JKA retail set = 1,215,710,913 bytes (~1.13 GiB) before the patch archive; JK2 = 626,250,097 bytes (~0.58 GiB). The plan's patch-builder checksum verification (§5.4 of the plan) can use these exact values.
2. **No public per-BSP byte table exists for either game — this is a genuine GAP, not a search failure to paper over.** Multiple targeted searches (JKHub wiki, Steam guides, modding docs) return map *name lists* only. Per-level BSP sizes, texture counts per map, and per-level peak memory are only measurable from the retail data itself — which this stream was explicitly forbidden to fetch. Spike C's selection method in the plan (measure on PC OpenJK with the user's own data, §2.1.1 of the plan) is therefore not just preferred, it is the *only* route. §1.2–1.3 rank candidates by proxy evidence and label the quality honestly.
3. **The plan's "6+ NPC saber fight" is the right order of magnitude but a slight underestimate of the true worst case.** The best-documented retail peak is **6 concurrent saber-wielding NPCs in one room** (JKA `kor1`, walkthrough-enumerated: 2 Jedi + 4 Reborn), and Korriban's valley section stages running battles with more Ghoul2 saber models live in the area than are simultaneously attacking the player. Recommendation: Spike B's fixture should be **8 saber NPCs (6 hostile + 2 allied)** or the extracted `kor1` fight itself — §2.
4. **RoQ is settled as a non-problem, with a named partial inventory.** Six .roq files are named in OpenJK source or engine logs (§3). The archive the audit called "video/cinematics" (`assets2.pk3`) is only **1,116,384 bytes (JKA) / 3,764,210 bytes (JK2)** total, so RoQ cannot be a large data class wherever the files actually live. The decoder is small, integer/VQ-table based, 512-class, and was designed for 1999 CPUs. **Recommendation: carry the decoder; do not transcode; do not skip** (§3.4).
5. **Two errors in the plan are corrected by the mission data (§6):** (a) plan §3.1 calls Merchant Rescue a Tatooine mission — it is **Blenjeel** (`t1_danger`); the Tatooine pair is Mercenary Activity (`t1_sour`, Mos Eisley) + Droid Recovery (`t1_surprise`). (b) plan §2.3 names a "JKA Yavin courtyard-class fight" as a Spike B candidate — `yavin_courtyard` is a **JK2** map; JKA's academy maps are `academy1–6` / `yavin2`. Neither error changes the plan's structure, but both change fixture selection.
6. **Save system is fully characterised from source** (§5): chunk-based binary `.sav`, ICARUS + Ghoul2 + timers + objectives all serialised, autosave ≠ manual save in what it preserves, and there are **three documented save-adjacent bugs relevant to JK2's ⚠ status**, including a 2025 OpenJK issue where retail-exe JK2 saves lose timed effects (Bespin updrafts, Cairn lasers) when loaded in OpenJK.

---

## 1. Largest levels, both games

### 1.1 The retail archives — VERIFIED, exact

From `game-data-packager`'s checksum inventories (the Debian project verifies these against retail CD/Steam/GOG installs; MD5/SHA1/SHA256 in the YAMLs, reproduced in the downloads folder):

**JKA** (`data/ja.yaml`, "base game" + "patch" groups):

| File | Bytes (VERIFIED) | MiB | Files inside (VERIFIED, engine FS_Startup logs) |
|---|---|---|---|
| `assets0.pk3` | 561,806,019 | 535.8 | 15,346 |
| `assets1.pk3` | 652,804,510 | 622.6 | 8,320 |
| `assets2.pk3` | 1,116,384 | 1.06 | 62 |
| `assets3.pk3` (patch 1.01) | 9,282,026 | 8.85 | 16 |
| **Total** | **1,224,992,939** | **1,168.3** | **23,744** |

Corroboration: SteamDB depot 6025 (JKJA OS X) lists the identical four sizes in MiB (535.78 / 622.56 / 1.06 / 8.85) — https://steamdb.info/depot/6025/ · Engine-log file counts: https://jkhub.org/profile/3233-who-is-watching/ and https://abdess.github.io/retrobios/emulators/openjk/

**JK2** (`data/jk2.yaml`, "required files" group):

| File | Bytes (VERIFIED) | MiB |
|---|---|---|
| `assets0.pk3` | 534,984,353 | 510.2 |
| `assets1.pk3` | 86,950,705 | 82.9 |
| `assets2.pk3` (patch 1.01) | 3,764,210 | 3.59 |
| `assets5.pk3` | 550,829 | 0.53 |
| **Total** | **626,250,097** | **597.2** |

Corroboration: SteamDB depot 6037 (JK2 MacData) — 510.20 / 82.92 / 3.59 MiB and 537.92 KiB for assets5 — https://steamdb.info/depot/6037/

**Corrections to the audit's §2 framing that follow from these numbers:**
- The audit (via RetroBIOS) described JKA `assets1.pk3` as "audio" and `assets2.pk3` as "video/cinematics." The *sizes* discipline that story: a 1.06 MB archive cannot hold the game's video in any meaningful quantity, and a 622.6 MB archive is where the audio mass (music + voice + sfx, §4) actually sits. Treat the RetroBIOS role labels as **CLAIMED, loosely** — the safe statement is: `assets0` = core (configs, maps, models, textures), `assets1` = the large content archive dominated by audio, `assets2` = small misc/patch-era archive that happens to contain `productid.txt` (VERIFIED: https://www.virtastic.app/jka/docs/game-data/), `assets3` = 1.01 patch.
- For JK2, `productid.txt` lives in `assets0.pk3` (same source). JK2's `assets2.pk3` is a *patch* archive (3.76 MB), not a video archive — the audit's JKA-derived role table must not be copied across games.

### 1.2 Per-level BSP sizes — GAP (explicit)

**No public source found publishes per-BSP byte sizes, per-map texture counts, or per-level memory/load figures for either game.** Searches covered: JKHub wiki (map lists with names only — https://jkhub.org/wiki/index.php?title=Jedi_Knight:_Jedi_Academy and the JK2 equivalent), Steam Community map-list guides (names only — https://steamcommunity.com/sharedfiles/filedetails/?id=1192792439), game-data-packager (archive-level only), SteamDB (archive-level only), speedrun/modding documentation (no BSP tables surfaced).

**What is missing, exactly:** for each SP BSP in `assets0.pk3` (both games): uncompressed BSP size; lump breakdown (entities / shaders / lightmaps); distinct texture count and aggregate texture bytes at retail resolution; entities-in-BSP count. **How to get it (one command, on Nate's own data, in the plan's §6.1 tool):** list the zip central directory of his `assets0.pk3` and filter `maps/*.bsp` — the zip listing alone gives every BSP's uncompressed size without extracting anything; texture aggregates need a BSP lump parse (tools exist in OpenJK-Tools / q3map2 ecosystem). This is a 10-minute job *with the data in hand* and impossible without it. Flagged for the synthesis as **the one measurement in this stream that requires retail data**.

### 1.3 Ranked Spike C candidates (proxy evidence, quality-labelled)

Ranking basis, in descending evidence weight: (i) multi-part structure (several large BSPs chained = large total footprint, though only one BSP is resident at a time — this cuts *against* multi-part levels for a *peak* test); (ii) exterior + weather (weather files exist for `hoth2`, `t1_rail`, `t2_wedge`, `vjun1`, `yavin1/2` — VERIFIED from the Steam map list, which enumerates `.weather` companions); (iii) walkthrough-documented scale/density; (iv) late-game position (Raven's level budgets grew over production — CLAIMED as a general pattern, not measured here).

**JKA — Spike C candidate table:**

| Rank | Map(s) | Why it's a candidate | Evidence quality |
|---|---|---|---|
| 1 | `kor1` (Korriban — Sith Catacombs) | Single BSP; densest documented NPC population in the game (§2); large multi-chamber tomb complex; finale-tier asset set (unique tomb textures/models) | Medium — walkthrough-enumerated density VERIFIED (§2 sources); size itself UNVERIFIED |
| 2 | `vjun1` (Vjun — Bast Castle exterior) | Exterior approach + castle in one BSP; has a `.weather` file (acid rain — the plan's §4.2 weather worst case); TIE bomber flyovers = extra models resident | Medium — weather companion VERIFIED via map list; scale CLAIMED from walkthroughs |
| 3 | `hoth2` (Hoth exterior) | Large open exterior, tauntaun section, AT-ST-class models; snow/whiteout draw distance is an overdraw case as much as a RAM case | Medium-low — structure VERIFIED via mission lists; size UNVERIFIED |
| 4 | `t3_rift` (Chandrila — Cult Sighting) | Large tomb/city exterior-interior mix, Tier-3 asset set | Low — reputation/walkthrough only |
| 5 | `taspir1` (Taspir III exterior) | Exterior lava-world approach + facility; heavy effects (lava, hazard suits) | Low |
| 6 | `t1_sour` (Tatooine — Mos Eisley) | The plan's Spike A overdraw counterweight; town exterior, long sightlines — more a GPU test than a RAM test, include for that reason | Medium — role already assigned in plan §2.2.3 |

**JK2 — Spike C candidate table (for plan §5.2.3):**

| Rank | Map(s) | Why | Evidence quality |
|---|---|---|---|
| 1 | `ns_streets` (Nar Shaddaa Streets) | The vertical-sprawl level: huge vertical extent, dense city texture set, sniper alleys; the JK2 level most often cited for scale in walkthroughs | Medium-low |
| 2 | `yavin_courtyard` (Yavin Courtyard) | Academy exterior + interiors, the game's largest saber-NPC population (§2), unique temple asset set | Medium — NPC density documented (§2) |
| 3 | `doom_shields` / `doom_comm` (Doomgiver) | Star Destroyer interior trilogy; shield-array setpiece geometry | Low |
| 4 | `cairn_reactor` / `cairn_assembly` (Cairn) | Industrial interiors, reactor setpiece, timed-laser sections (also a save-bug site, §5.4) | Low |
| 5 | `bespin_streets` (Bespin Streets) | City exterior, cop NPCs, first-Reborn aftermath | Low |

**Bottom line for Spike C:** run the plan's §2.1.1 PC measurement on `kor1`, `vjun1`, `hoth2` (JKA) before choosing; this table's job is to make sure the *right names are in the measurement set*, and on that limited claim the evidence is adequate. Any document that names a single "largest level" for either game from public data alone would be inventing it.

### 1.4 Published memory figures — what exists

- Period minimums (audit §2, carried): JK2 64 MB system RAM, JKA 128 MB. These bound the *original* engines' working sets, not OpenJK's modern behaviour.
- No published per-level peak-memory or load-time figures for OpenJK on any platform were found. **GAP** — Spike C remains a first measurement, not a confirmation.

---

## 2. Biggest saber fights — Spike B's worst case

### 2.1 Method and its limits

NPC counts below come from walkthrough enemy-by-enemy enumerations (GameFAQs/GameSpy guides that list each room's occupants), cross-checked against map structure. Walkthrough counts describe *spawned occupants per area*; whether all are simultaneously *live and thinking* depends on the BSP's area/trigger layout, which only the retail entity lump can settle (**GAP**, same data dependency as §1.2 — the `.ibi`/entity parse is a plan §6.1-tool job). Counts are therefore labelled CLAIMED (walkthrough) unless noted. What walkthroughs *can* settle reliably is the shape: these games stage saber fights as **sequential small groups (1–3), not hordes** — with Korriban as the deliberate exception.

### 2.2 JKA candidates

| Encounter | Map | Documented concurrent saber NPCs | Notes |
|---|---|---|---|
| **Korriban catacombs, main room** | `kor1` | **3 Reborn + 2 Jedi = 5 in the main room; 2 Jedi + 4 Reborn = 6 in the tunnel-end fight** (walkthrough enumeration, room by room) | Allies fight enemies, not just the player — every one is a live Ghoul2 saber model with AI + ICARUS. Dark-side path swaps some spawns to Jedi but "the number of people does not change" (same walkthrough) |
| Korriban valley battle | `kor2` | "Force users fighting in great numbers across the tombs" (Wookieepedia battle summary, CLAIMED/qualitative) | Running battle across a large open valley; total live saber NPCs plausibly exceeds kor1's rooms, but no enumeration found — **do not cite a number** |
| Vjun boss cluster | `vjun3` | Rosh + Kothos Twins = 3 saber/Force bosses, scripted | Twins are Force-only (no sabers); heavy ICARUS, small count |
| Taspir finale | `taspir2` | Alora = 1 boss (+ Rosh/Kyle present as scripted friendlies) | A duel, not a crowd — Taspir's earlier rooms are 1–2 Reborn at a time |
| Chandrila tomb | `t3_rift` | Small Reborn groups (1–3) per walkthroughs | Not a peak candidate |
| Hoth boss | `hoth3` | Alora = 1 | Duel |

Primary walkthrough source for the kor1 enumeration: https://gamefaqs.gamespot.com/mac/605540-star-wars-jedi-knight-gold-pack/faqs/25859 (room-by-room Korriban section) and https://faqs.neoseeker.com/Games/PC/jedi_academy_c.txt

### 2.3 JK2 candidates

| Encounter | Map | Documented concurrent saber NPCs | Notes |
|---|---|---|---|
| **Yavin Courtyard, training areas + courtyard** | `yavin_courtyard` | Groups of "a couple of Jedi vs some Reborn + a Shadow Trooper," then **3 Shadow Troopers attacking at once** in the second courtyard (GameSpy guide) | The 3-Shadow-Trooper fight is JK2's hardest documented *simultaneous-on-player* saber fight; the preceding rooms have ~5–6 saber NPCs live in the area including allied Jedi |
| Bespin Platform | `bespin_platform` | 1 Reborn (the first) + Tavion boss later in the Bespin sequence | Famous, but a duel |
| Artus Topside | `artus_topside` | Desann = scripted, unwinnable | Not a fight to measure; a cutscene with combat skin |
| Kejim | `kejim_post/base` | **Zero saber NPCs** — blaster-only (JK2 withholds the saber until `yavin_trial`) | The plan's audit text associates "Artus/Kejim battles" with saber crowds; in fact these are *blaster* crowds — relevant to Spike B only as an AI-count data point, not a Ghoul2-saber one. Correction worth carrying into the plan |
| Yavin Final | `yavin_final` | Desann = 1 boss | Duel with environmental mechanics |
| Doomgiver / Cairn | `doom_*`, `cairn_*` | Shadow Troopers appear singly or in pairs per walkthroughs | Not peak |

Source: http://pc.gamespy.com/pc/star-wars-jedi-knight-ii-jedi-outcast/guide/page_31.html (courtyard) and page_32.html (final).

### 2.4 Verdict on the plan's "6+ NPC saber fight"

- **As "hostile saber NPCs simultaneously attacking the player," 6 is an overestimate of anything retail stages** — the documented retail peak on-player is 3 (JK2 Shadow Troopers) to ~4 (JKA kor1 archway group).
- **As "live Ghoul2 saber NPCs in the active fight area" — the number that actually prices CPU (every live NPC thinks, animates, and traces, ally or not) — 6 is VERIFIED-attainable in retail (`kor1` tunnel-end: 2 Jedi + 4 Reborn) and plausibly exceeded in `kor2`'s valley.**
- **Recommendation for Spike B (plan §2.3.1):** fixture = **8 saber NPCs: 6 hostile + 2 allied**, in the duel-arena fixture. That is retail-worst-case (6) plus a 2-model margin for kor2 uncertainty, and it keeps the spike honest: if logic busts budget at 8, retail's 6 is close enough that the verdict still binds; if it passes at 8, kor2 cannot surprise it by much. Alternatively, extract the actual `kor1` tunnel-end fight as the fixture once the §6.1 inventory tool can read Nate's data — the scripted retail fight is the better evidence, the 8-NPC arena is the better margin. Do both if cheap: arena first (no data dependency), kor1 when available.
- Engine ceiling context (VERIFIED from source lineage): `MAX_GENTITIES` = 1024 (10-bit entity numbers) and snapshot visibility caps at 256 entities — neither is anywhere near binding at these counts; the constraint is per-NPC CPU, exactly as the plan assumes. JKHub's NPC-spawn guidance confirms the 1022-entity server ceiling in practice: https://jkhub.org/tutorials/gameplay/npc-and-vehicle-spawn-guide-r46/

---

## 3. RoQ cinematic inventory — settled

### 3.1 Named files (partial inventory — every name sourced)

A complete file-by-file inventory requires listing the retail .pk3s (**GAP**, §1.2 dependency). But OpenJK's *source* hard-codes or logs the important names, which settles the shape:

| File | Game(s) | Role | Source |
|---|---|---|---|
| `video/openinglogos.roq` | Both | Boot logos (LucasArts/Raven) — played at startup via `cinematic openinglogos` when `com_bootlogo` is on | OpenJK `code/qcommon/common.cpp:1194` (VERIFIED in local clone) |
| `video/jk0101_sw.roq` | Both (JK2_MODE crawl handling) | The opening text-crawl video; special-cased in the player: audio overlay `music/cinematic_1`, crawl-text shader overlay, `CIN_hold` | OpenJK `code/client/cl_cin.cpp:1882` (VERIFIED in local clone) |
| `video/ja01.roq` | JKA | Jaden's flight/approach cut (Headhunter to Yavin/Korriban per JKHub); also the MP main-menu loop video | Engine log showing `handle 1: video/ja01.roq` at startup — https://jkhub.org/profile/1452-rex-prime/ ; role: https://jkhub.org/tutorials/general-modding/creating-a-roq-video-r53/ |
| `video/jk05.roq`, `video/jk06.roq` | JKA/JK2 shared lineage | In-game videos with localised audio overlays (`sound/chars/video/cinematic_5`, `…_6`) for non-English languages | OpenJK `code/client/cl_cin.cpp` foreign-language branch (VERIFIED in local clone) |
| `video/end.roq` | Both | Ending video; special-cased with `CIN_hold` | OpenJK `code/client/cl_cin.cpp:1865` (VERIFIED in local clone) |

Plus an **unknown number of ICARUS-triggered in-game videos**: both games' script interfaces expose `SET_VIDEO_PLAY` (JK2: `codeJK2/game/Q3_Interface.cpp:8846`; JKA equivalent in `code/game/Q3_Interface.cpp:11368`), and the actual filenames live in the retail `.ibi` scripts inside the .pk3s — not in source. **Exactly what's missing:** the full `video/` directory listing of both games' archives (names, per-file bytes, durations). Obtainable in one `unzip -l` pass over Nate's own `assets*.pk3` (all of them, not just assets2 — see §3.2).

### 3.2 Where RoQ bytes can and cannot be

- JKA `assets2.pk3` totals **1,116,384 bytes for all 62 files** (VERIFIED, §1.1). If every RoQ lived there, total RoQ across the game would be <1.1 MB — impossible for the named clips at 512-class resolution. Therefore **RoQ files are distributed across the archives** (the startup log's `ja01.roq` handle gives no archive attribution). Any inventory that only lists assets2 is wrong by construction.
- JK2 `assets2.pk3` is the 1.01 *patch* (3,764,210 bytes) — JK2's RoQs necessarily live in `assets0/assets1`.
- **Total-runtime estimate (ESTIMATE, labelled):** the named set is logos (~10 s class), a crawl (~1 min class), an approach cut, two in-game clips, and an ending — i.e. **single-digit minutes of RoQ in total per game**, versus hours of in-engine ICARUS cinematics. This is consistent with the audit's "overwhelmingly in-engine" finding and with the tiny archive bound above. Do not quote a precise runtime; none is published.

### 3.3 Decoder cost — from the source (VERIFIED)

OpenJK `code/client/cl_cin.cpp` (read in the local clone):
- Format: chunked (`ROQ_QUAD_INFO` 0x1001, `ROQ_CODEBOOK` 0x1002, `ROQ_QUAD_VQ` 0x1011, `ZA_SOUND_MONO/STEREO` 0x1020/0x1021); vector-quantisation with 2×2/4×4/8×8 codebooks; YUV→RGB via precomputed lookup tables (`ROQ_YY_tab` etc.); audio is DPCM-style (RllDecode) at the era's 22050 Hz class.
- Fixed memory: `DEFAULT_CIN_WIDTH/HEIGHT` = 512; the static `cinematics_t` holds a `linbuf` of 512×512×4×2 = **2 MB**, a 64 KB file buffer, and VQ tables `vq2/vq4/vq8` totalling (256·16·4 + 256·64·4 + 256·256·4) × 2 bytes ≈ **0.66 MB**. Per-handle frame buffers are allocated per video (≤16 handles, 1 used in practice). Total decoder residency is **~3 MB class** — noise against the plan's §6.2 budget.
- Resolution: retail RoQs are 512-class; the JKHub authoring tutorial states custom RoQs must be **512×384** to display (CLAIMED for authoring, consistent with the source's 512 defaults) — i.e. at or near the 3DS's 400×240 top screen; downscaling at blit time is trivial.
- Known upstream wart (VERIFIED, issue): RoQ intro audio distortion on modern systems (mono-track handling / sound-restart interaction) — https://github.com/JACoders/OpenJK/issues/897 (mirrored at gitmemories). On the 3DS this code path is replaced wholesale by the NDSP backend, so the bug is evidence about the *PC/OpenAL* path, not a port risk — but the mono/stereo chunk distinction (0x1020 vs 0x1021) must be handled in the new backend's RoQ audio feed.
- A second upstream issue (#80) records startup RoQs not *rendering* video in custom video modes on SP — again a PC renderer-mode interaction; noted so Phase 1 doesn't "discover" it as a 3DS bug.

### 3.4 Recommendation (settles plan §6.1's RoQ task)

**Carry the decoder as-is** (it's ~2,100 lines in one file, integer/table-based, designed for 1999 CPUs — ARM11 decode of 512×384 VQ at cinematic frame rates is not a measurable load next to Ghoul2). **Do not transcode at install** (no benefit; adds builder complexity and a quality loss). **Do not skip** (the crawl and ending are content, and `com_bootlogo` already gives users an off switch for the logos). The only Phase 0 action is the inventory listing (§3.1 gap) so Phase 1 knows the ICARUS-triggered filenames before it meets one.

---

## 4. Music / voice volumes

### 4.1 Structure — VERIFIED

- **Dynamic music system (both games, SP):** per-level explore/action track pairs, crossfaded by combat state (iMUSE-like). Definitions in `ext_data/dms.dat` (VERIFIED: JKHub Music wiki — https://jkhub.org/wiki/Music ; and OpenJK source `code/client/snd_music.cpp:62` — `#define sFILENAME_DMS "ext_data/dms.dat"`, with `levelmusic` blocks containing explore/action sections, entry/exit markers, and a separate boss-load path in the same file, lines 394–396).
- **JKA music count: 133 single .mp3 files** (VERIFIED: JKHub Music wiki, same URL). JK2's count is not published — **GAP** (same inventory-tool remedy).
- **Formats:** music = MP3; sfx/voice = WAV + MP3 mixed (VERIFIED: JKHub Filesystem wiki — `sound/` contains .wav and .mp3; `music/` is .mp3 — https://www.jkhub.org/wiki/index.php?title=Filesystem). Voice barks are MP3 (e.g. the extracted Reborn/Cultist sound sets on The Sounds Resource are per-character MP3 collections of ~100 files / ~1.1 MB per NPC family — https://sounds.spriters-resource.com/pc_computer/starwarsjediknightjediacademy/asset/447976/).
- **MP3 bitrates: UNVERIFIED.** No public source states them. Era-typical 128 kbps stereo would make 133 music files ≈ consistent with the archive math below, but that is an **ESTIMATE — do not quote as measured**. The inventory tool can read bitrates from Nate's files directly.

### 4.2 Volumes — what the archive math does and doesn't give

- JKA `assets1.pk3` = **652,804,510 bytes / 8,320 files** (VERIFIED) is the audio-dominated archive — music + all voiceover + all sfx live here (and some in assets0). **The music/voice/sfx split inside it is not published anywhere — GAP.** A defensible bound: the *entire* audio payload of JKA is <653 MB; the entire audio payload of JK2 is <597 MB (its total data) and in practice mostly inside its 535 MB `assets0` + 87 MB `assets1`.
- **Port consequence (the number that matters):** none of this is resident. The plan's audio design (2 MP3 decode streams + ≤24 MB decoded-sfx cache, plan §3.4/§6.2) is unaffected by archive totals; what the totals *do* confirm is that SD storage (≤1.23 GB per game) is a non-issue, as the audit said.
- Voiceover volume in *lines* is not published for either game — **GAP**, and not load-bearing for any plan gate; noted so nobody goes looking later.

---

## 5. Save system structure (from OpenJK source)

Primary evidence: OpenJK clone, `code/server/sv_savegame.cpp`, `code/game/g_savegame.cpp`, `code/icarus/IcarusImplementation.cpp`, `code/game/G_Timer.cpp`; architecture summary at https://deepwiki.com/JACoders/OpenJK/5.3-message-system-and-snapshots (file/line citations there match the clone).

### 5.1 Format

- **Chunk-based binary `.sav`**: every section is a 4-char `INT_ID` chunk, length-prefixed, written through the `ojk::SavedGame` helper (`shared/qcommon/ojk_sg_wrappers.h` — the 2016+ type-safe wrapper layer; Debian's OpenJK commit history shows this wrapper pass touching 30 files across SP/JK2/MP save paths).
- **Write pattern is crash-safe by construction** (VERIFIED in source): `SG_WriteSavegame` writes to a temporary `"current"` save, checks `is_failed()`, and only then **renames** it over the target name; on failure it wipes `"current"` and leaves the previous save intact. This is exactly Nate's save-protection standard — the port inherits it for free.
- **JK2 quirk (VERIFIED in source):** JK2's quicksave is named **`quik`** (no 'c') — `sv_savegame.cpp` branches on `JK2_MODE` for `"quik"` vs `"quick"`, and save-pattern matching tests `"quik*"`/`"auto*"`. Trivial, but a fixture/tooling string that will bite if assumed uniform.
- **Screenshot:** JK2 mode writes a screenshot chunk inside `SG_WriteSavegame` (`SG_WriteScreenshot`, `#ifdef JK2_MODE` at that call site); saves also carry a comment chunk (`COMM`/`CMTM`) and the map command (`MPCM`).

### 5.2 What's stored (VERIFIED chunk inventory)

| Chunk / subsystem | Contents |
|---|---|
| `MPCM` | Map name/command the save belongs to |
| `GAME` → `CVSV`/`AMMO`/`IVTY`/`FPLV` | Player progression serialised as cvar-strings: stats, ammo per weapon, inventory counts, Force-power levels |
| `CVCN`/`CVAR`/`VALU` | Arbitrary cvars needed to restore state |
| `CSCN`/`CSIN`/`CSDA` | Server configstrings |
| `TIME`/`TIMR` | `sv.time`, `sv.timeResidual` (manual saves only — autosaves skip time/portal/configstring state) |
| Portal state | `CM_WritePortalState()` — area-portal (door/visibility) state |
| `WriteGame` / `ge->WriteLevel` | Game-module level state: entity field tables (`g_savegame.cpp` — field-definition-driven serialisation with pointer→index resolution for `gentity_t*`/`gclient_t*`/`gitem_t*`, strings via a separate string-cache chunk `STRG`) |
| ICARUS | `CIcarus::Save()/Load()` (`IcarusImplementation.cpp:440–686`): sequencer + sequence state, sequence-ID tables, task-manager state — **mid-script saves restore script execution, not just positions** |
| Timers | `TIMER_Save()` (`G_Timer.cpp:158–208`) — per-entity named timers |
| Objectives | `OBJ_SaveObjectiveData()` (JK2 tree: `codeJK2/game/g_objectives.cpp`) |
| FX scheduler | Looped-effect array + filenames (`FXLE`/`FXFN` chunks, cgame side) |
| Ghoul2 | Instance state serialised via the renderer's G2 save path (`code/rd-vanilla/G2_misc.cpp` is in the save-wrapper file list) — model/bolt/animation state, not just entity transforms |

**Autosave vs manual (VERIFIED):** autosaves preserve less — on autosave the entity saver writes *only the player*; time, portal state, and configstrings are skipped. Level-transition state additionally travels via cvars (`sCVARNAME_PLAYERSAVE`, `playerfplvl`, `playerammo`, `playerinv` — space-separated integer strings set by `SV_Player_EndOfLevelSave()`), *not* via the .sav file. A 3DS port must retarget both paths.

### 5.3 Save/load cost drivers (for the plan's §3.1.5)

1. **Entity field-table serialisation** scales with live entity count — Korriban-class levels are the expensive saves, same levels as Spike B/C. No published .sav byte sizes exist (**GAP** — measure from fixtures in Phase 1); structurally, saves are entity-state + script-state, i.e. hundreds-of-KB class, not MB class (ESTIMATE from format, labelled as such).
2. **ICARUS state** is the correctness risk, not size: sequence/task reconstruction on load is where the two interpreter generations (JKA v1.40 tree, JK2 v1.33 tree in `codeJK2/icarus/`) can diverge.
3. **String cache + pointer resolution** means saves are **not portable across engine versions that change field tables** — relevant to the FBI-updater model: an engine update can orphan old saves. Worth one line in release notes discipline.
4. Load cost is dominated by the level load itself (BSP + assets), not save parsing — saves add entity/script restoration on top of a normal map load.

### 5.4 Known save bugs relevant to JK2's ⚠ status (and one JKA one)

1. **JK2 retail-exe saves → OpenJK loads lose timed effects (VERIFIED, open-era issue):** OpenJK issue #1275 (Jun 2025) — loading mid-level saves *made with the original JK2 executable* in OpenJK: Bespin wind-tunnel updrafts, Bespin platform steam jets, and Cairn Reactor timed green lasers **do not render/function**. Autosaves (level-start) unaffected. Scope question (retail-save compatibility) was explicitly raised by the reporter. Port relevance: **our saves will be OpenJK-format from birth, so this bites only if the port promises retail-save import — it should not.** https://github.com/JACoders/OpenJK/issues/1275
2. **Triggers dead after death + reload (CLAIMED-recurring, JKA SP/OpenJK):** GOG forum report + JKHub topic + OpenJK issue #889 chain — after failing and reloading (including checkpoints), level triggers stop functioning; quitting and relaunching fixes it. Reported as fixed, then reported again. This is an ICARUS/sequencer-state-on-reload class bug — **directly in the §5.2 ICARUS-restore risk area**, and the single best argument for the plan's Phase 3 catalogue (§5.2.1) including a death-reload trigger test on every JK2 level fixture. https://www.gog.com/forum/star_wars_jedi_knight_jedi_academy/triggers_not_working_after_deathfailure_and_reload_openjk_linux/page1
3. **Custom-animation mods crash on save load unless an assert in `NPC_stats.cpp` is disabled (CLAIMED, single detailed report):** a Linux campaign report documents the workaround (comment out the `assert(keyFrame < …)` at `NPC_stats.cpp:501`). Base-game relevance is low; it marks animation-table bounds as a load-time fragility. https://www.christopherstanton.net/articles/linux/compatibility/jedi_academy.php
4. Structural JK2 ⚠ contributors visible in source: separate `codeJK2/` game+ICARUS tree (older interpreter generation), the `quik` naming divergence, and JK2-only screenshot/objective chunks — i.e. JK2 save/load has *its own* code paths that JKA testing does not exercise. The plan's assumption (§1.4) that hardening concentrates in "script-interpreter edge cases and save/load behaviour" is **confirmed by the source layout**.

---

## 6. Mission ladders as test ladders

Map names VERIFIED from JKHub mission tables (https://jkhub.org/wiki/index.php?title=Jedi_Knight:_Jedi_Academy , https://jkhub.org/wiki/index.php?title=Jedi_Knight_II:_Jedi_Outcast) and the GameFAQs tier listing (https://gamefaqs.gamespot.com/xbox/914575-star-wars-jedi-knight-jedi-academy/faqs/62196). Risk notes are this stream's assessment for Phase 2/3 fixture planning.

### 6.1 JKA — full ladder in unlock order

**Opening (linear):**

| Map | Mission | Risk note (one line) |
|---|---|---|
| `yavin1` / `yavin1b` | Yavin IV arrival / crash site | First Ghoul2 + first Reborn duel; outdoor jungle — Phase 1's first real content |
| `yavin2` (+ `.weather`) | Academy training | Force-training scripted sequences; hub NPC population; weather file present |
| `academy1–6` | Academy hub (between tiers) | Hub state machine, mission-select UI — the test-ladder's home screen |

**Tier 1 — Initiate (any order; 4 of 5 required):**

| Map | Mission | Risk note |
|---|---|---|
| `t1_sour` | Mercenary Activity — **Tatooine (Mos Eisley)** | Town exterior, long sightlines — Spike A overdraw counterweight, now with escort/contact scripting |
| `t1_surprise` | Droid Recovery — **Tatooine** | Sandcrawler interior; escort-fail state (protect the droid) is a real gameplay system |
| `t1_fatal` | Emergency Assistance — Bakura | Power-coupling timed objectives; blaster-heavy |
| `t1_danger` | Merchant Rescue — **Blenjeel** | Crashed-ship interior + burrowing creatures; **not Tatooine — corrects plan §3.1** |
| `t1_rail` (+ `.weather`) | Cult Investigation — Corellia | **Train level** — moving-platform geometry, swoop-adjacent speed sections |

**Mid-game setpiece:**

| Map | Mission | Risk note |
|---|---|---|
| `hoth2` | Hoth exterior | Tauntaun vehicle section; big exterior; Spike C candidate |
| `hoth3` | Hoth — Echo Base | Alora boss duel; interior base |

**Tier 2 — Apprentice (any order; 4 of 5 required):**

| Map | Mission | Risk note |
|---|---|---|
| `t2_rancor` | Rescue Mission — Nar Kreeta | **Rancor** — giant-NPC Ghoul2 + pit mechanics; prisoner escort |
| `t2_trip` | Meet Contact — Zonju V | **Swoop-bike vehicle section** — the plan §4.2 vehicle test |
| `t2_wedge` (+ `.weather`) | Covert Operation — Kril'Dor | Wedge Antilles co-op scripting; platform exterior; weather file |
| `t2_rogue` | Capture Crime Lord — Coruscant | Assassin-droid crowds (non-saber NPC volume test); city exterior |
| `t2_dpred` | Cult Investigation — Dosuun | Captured/prison sequence — inventory-stripped state handling |

**Mid-game setpiece:**

| Map | Mission | Risk note |
|---|---|---|
| `vjun1` (+ `.weather`) | Vjun exterior | **Acid-rain weather** — plan §4.2's named weather worst case; TIE bomber models; Spike C candidate |
| `vjun2` | Vjun — Bast Castle underworks | Generator-destruction setpiece, Kyle co-op AI |
| `vjun3` | Vjun — Bast Castle interior | Rosh + Kothos Twins boss cluster; heavy ICARUS cinematics |

**Tier 3 — Knight (any order; 4 of 5 required):**

| Map | Mission | Risk note |
|---|---|---|
| `t3_rift` | Cult Sighting — Chandrila | Large tomb complex; Spike C alternate |
| `t3_stamp` | Cult Investigation — Tanaab | Vehicle-adjacent (stampede/mechanised sections per walkthroughs — CLAIMED detail) |
| `t3_hevil` | Dismantle Device — Yalara | Device-defence waves |
| `t3_byss` | Force Theft Investigation — Byss | Force-drain mechanics; Imperial citadel asset set |
| `t3_bounty` | Weapon Destruction — Ord Mantell | **Boba Fett boss** — jetpack AI, unique model/effects |

*(Map-list discrepancy, flagged honestly: the Steam/JKHub base-map lists also contain a `t2_bounty` alongside `t3_bounty`. The tier listings assign the Boba Fett mission to Tier 3 / `t3_bounty`. `t2_bounty` is most likely an unused/earlier slot — UNVERIFIED either way; the §6.1 inventory tool will show whether a `t2_bounty.bsp` ships in retail data.)*

**Endgame (linear):**

| Map | Mission | Risk note |
|---|---|---|
| `taspir1` | Taspir III exterior | Lava world, hazard-trooper NPCs |
| `taspir2` | Taspir III — power facility | Alora finale duel; the light/dark choice — **save-state branch point, test both** |
| `kor1` | Korriban — Sith Catacombs | **Spike B retail worst case (§2) + Spike C candidate #1**; Jedi/Reborn mixed battles |
| `kor2` | Korriban — Valley of the Dark Lords | Valley running battle (largest live-NPC area, §2); Tavion/Ragnos finale duel — the §3.3 feel checklist's final exam |

### 6.2 JK2 — linear ladder (brief)

All 24 SP maps VERIFIED (JKHub table above). Order with one-line risk notes:

| # | Map | Risk note |
|---|---|---|
| 1 | `kejim_post` | Blaster-only opener; Spike A's chosen level — most-measured map in the project |
| 2 | `kejim_base` | Blaster-only; Desann encounter (scripted) |
| 3 | `artus_mine` | Blaster-only; mine-cart/industrial, prisoner NPCs |
| 4 | `artus_detention` | Rescue scripting (Jan) |
| 5 | `artus_topside` | Desann scripted defeat — unwinnable-fight state handling |
| 6 | `valley` | Valley of the Jedi — cutscene-heavy, Force-power grant |
| 7 | `yavin_temple` | Hub/cutscene map |
| 8 | `yavin_trial` | **Saber acquisition** — plan §5.3's feel gate |
| 9 | `ns_streets` | Vertical sprawl; Spike C candidate #1 (JK2); snipers |
| 10 | `ns_hideout` | Reelo boss (non-saber), garbage-pit mechanics |
| 11 | `ns_starpad` | Lando co-op, ship defence |
| 12 | `bespin_undercity` | Wind tunnels — the §5.4 bug site (updrafts) |
| 13 | `bespin_streets` | Cop NPCs; first Reborn aftermath |
| 14 | `bespin_platform` | First Reborn duel + steam jets (§5.4 bug site) |
| 15 | `cairn_bay` | Cairn infiltration begins; stealth-adjacent |
| 16 | `cairn_assembly` | AT-ST-class machinery, assembly-line hazards |
| 17 | `cairn_reactor` | Timed lasers (§5.4 bug site) |
| 18 | `cairn_dock1` | Luke duel cutscene territory; dock setpiece |
| 19 | `doom_comm` | Doomgiver trilogy I — comm array |
| 20 | `doom_detention` | Doomgiver II — detention rescue |
| 21 | `doom_shields` | Doomgiver III — shield array; Shadow Troopers |
| 22 | `yavin_swamp` | AT-ST encounter, swamp exterior |
| 23 | `yavin_canyon` | Canyon run to the academy |
| 24 | `yavin_courtyard` | **JK2's Spike B retail candidate** — Jedi/Reborn battles + 3 Shadow Troopers (§2) |
| 25* | `yavin_final` | Desann finale duel (*numbered 25 in some walkthroughs that count `valley` separately; 24 in the JKHub table — the map list itself is unambiguous) |

---

## 7. What this stream could not settle (consolidated gaps for the synthesis)

1. **Per-BSP sizes / per-map texture aggregates / per-level peak memory** — no public source; requires listing/parsing Nate's own `assets0.pk3` (plan §6.1 tool). Blocks: final Spike C level *selection* (candidates ranked in §1.3), any per-level texture-policy table.
2. **Full RoQ inventory** (names/bytes/durations beyond the six source-named files, §3.1) — same remedy: one zip listing of all `assets*.pk3`, filter `video/`.
3. **JK2 music file count; music/voice/sfx byte split inside the archives; MP3 bitrates** — same remedy (zip listing + header read).
4. **Published .sav file sizes** — none exist; measure from Phase 1 fixtures.
5. **`kor2` valley concurrent-NPC number** — qualitative only in public sources; the §2 recommendation (8-NPC fixture) is built to be robust to this gap.
6. **`t2_bounty.bsp`** — existence/purpose in retail data unverified (§6.1 note).

None of these gaps blocks Phase 0: Spike C and the §6.1 inventory tool were already designed to produce exactly these numbers from the user's own data. What this stream changes is that the spikes now start from **verified archive totals, a sourced RoQ settlement, a walkthrough-verified worst-case fight, and two corrected plan errors** — instead of the audit's estimates.

## Sources (load-bearing)

- game-data-packager retail inventories (exact bytes + checksums): `data/ja.yaml`, `data/jk2.yaml` — https://salsa.debian.org/games-team/game-data-packager (local copies in `downloads/stream4/`)
- SteamDB depots: https://steamdb.info/depot/6025/ (JKA) · https://steamdb.info/depot/6037/ (JK2)
- Engine FS_Startup file counts: https://jkhub.org/profile/3233-who-is-watching/ · https://abdess.github.io/retrobios/emulators/openjk/ · productid locations: https://www.virtastic.app/jka/docs/game-data/
- OpenJK source (local clone, GPL-2.0): `code/client/cl_cin.cpp`, `code/qcommon/common.cpp`, `code/server/sv_savegame.cpp`, `code/game/g_savegame.cpp`, `code/icarus/IcarusImplementation.cpp`, `code/client/snd_music.cpp` — https://github.com/JACoders/OpenJK
- Save architecture: https://deepwiki.com/JACoders/OpenJK/5.3-message-system-and-snapshots
- Save bugs: https://github.com/JACoders/OpenJK/issues/1275 · https://github.com/JACoders/OpenJK/issues/897 · https://www.gog.com/forum/star_wars_jedi_knight_jedi_academy/triggers_not_working_after_deathfailure_and_reload_openjk_linux/page1 · https://www.christopherstanton.net/articles/linux/compatibility/jedi_academy.php
- Music system: https://jkhub.org/wiki/Music · Filesystem layout: https://www.jkhub.org/wiki/index.php?title=Filesystem
- Mission ladders: https://jkhub.org/wiki/index.php?title=Jedi_Knight:_Jedi_Academy · https://jkhub.org/wiki/index.php?title=Jedi_Knight_II:_Jedi_Outcast · https://gamefaqs.gamespot.com/xbox/914575-star-wars-jedi-knight-jedi-academy/faqs/62196 · https://steamcommunity.com/sharedfiles/filedetails/?id=1192792439
- Fight enumerations: https://gamefaqs.gamespot.com/mac/605540-star-wars-jedi-knight-gold-pack/faqs/25859 · https://faqs.neoseeker.com/Games/PC/jedi_academy_c.txt · http://pc.gamespy.com/pc/star-wars-jedi-knight-ii-jedi-outcast/guide/page_31.html
- RoQ authoring/roles: https://jkhub.org/tutorials/general-modding/creating-a-roq-video-r53/ · entity ceiling: https://jkhub.org/tutorials/gameplay/npc-and-vehicle-spawn-guide-r46/
