# Test Card — Jedi Knight: M5 Rung 0, CM Collision + Zone Probe (M5CM0)

**Build:** `builds/jka3ds-M5CM0.cia` — the M4-4 real client plus one boot-time probe. Before the menu, the client's own collision loader loads `t1_inter`, clears it, then loads `academy5` and logs the cost of both. Nothing on screen is supposed to change. **The log is the whole test.** ~2 minutes.

**Title/version:** installs over the existing Jedi Knight title (same frozen title ID `0x0004000004A4C200` / CTR-P-JKM4), version **5.0.0**.

## Setup

1. Install `jka3ds-M5CM0.cia` with FBI.
2. Game data is the same as always: `sdmc:/jka/base/` with `assets0.pk3`–`assets3.pk3`.

## The test

1. Launch **Jedi Knight 3DS**. Boot may take a little longer than M4-4 because two collision loads happen before the menu; up to about a minute is fine.
2. When the main menu appears, the visual part is done — it should look like the M4-4 menu.
3. Press **START**. It should exit cleanly to HOME, with no crash dump and no hang.

## Send back

- Clean exit, or a hang/crash and where it stopped.
- The log either way: `sdmc:/jka/m4boot.log`.

The lines that matter are `M5 CM t1_inter`, `M5 CM academy5`, the following `M5 CMZONE` / zone peak lines, and anything beginning `EB-ERROR` or `M4 FATAL`.

## Known-expected

- No new picture and no playable map yet: rung 0 proves the real client's collision loader, filesystem path and zone accounting only.
- Academy5's entity-string size in the log should read exactly **5604 bytes**.
- No sound, as before.
