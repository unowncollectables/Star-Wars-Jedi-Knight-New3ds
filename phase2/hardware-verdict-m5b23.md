# JEDI KNIGHT — M5B23 HARDWARE VERDICT: THE FURTHEST LOAD YET — THE DOUBLE-FREE FIX CONFIRMED, DEATH MOVES TO A SCATTERED HEAP

**Build:** jka3ds-M5B23.cia — v28.0.0, title 0x0004000004A4C200, SHA1 `c8188af6c23ba340fe052dd520953cd84bb71db7` (TMD parse-back verified at build time)
**Run:** Nate's hardware run, Dec 9, 2026 (NEW → creation → BEGIN GAME, per Claude's run instructions).
**Packet:** Nate sent the run's logs to Claude directly; the primary packet is in Claude's hands, not in `~/workspace/user/files/`. This record is written from **Claude's analysis of that packet**, relayed by Nate (Dec 9, 2026) — attributed as his read throughout. Where his numbers quote the log, they are quoted as reported.
**Gate record:** phase2/m5b23-azahar-visual-gate.md (evidence-20261209-135012/)

## Verdict

**M5B23 is the furthest load yet: it ran 3.5 minutes into the yavin1 load before dying, past every previous death point. The boot park is gone on hardware — Claude's one-line PACK16 double-free fix is confirmed. The load died on the carried contiguity disease at a new address: a 1.3 MB player model with 14.2 MB of heap free in 9,341 scattered pieces and no piece big enough.**

## §1 What the log shows (Claude's read)

- **The old wall is gone.** M5B19 died with ~4 MB of heap free. M5B23 started the load with **14 MB free** and got through the whole texture phase — MODELDUMP's ~8 MB of BEGIN headroom plus PACK16's savings both visible in the run.
- **No crash at boot, so the double-free fix works.** The M5B22 hardware park/crash (upload-from-freed + double-free in the PACK16 path) does not recur; the boot proceeds cleanly into menu, creation and BEGIN.
- **The creation screen's white textures dropped from 77 to 71** — a real but minor improvement; as Claude notes, that wasn't the main win of this build.
- **The death:** `models/players/jedi_tf/model.glm`, a **1.3 MB** player-model read. At the failure the heap had **14.2 MB free in 9,341 scattered pieces**, and no single piece was 1.3 MB. Not exhaustion — fragmentation, the same disease class as M5B17–B19's deaths, at a deeper point in the load.
- **The hunk pool sat 90% empty.** The 13.6 MB hunk region peaked at 2.9 MB used. The game permanently keeps loaded character models in the scattered main heap, and those long-lived pins are what breaks the heap into pieces. Claude's read: "The empty hunk pool is the right home for them."
- **The load counter never ran — `loadpumps=0` on hardware too.** Claude's own bug, self-convicted: the game keeps a screen frame open at all times, and his counter only drew when no frame was open, so it never drew. This settles the question the M5B23 gate record left open — the gate attributed the frozen bottom panel to Azahar's known bottom-transfer seat; the hardware run proves the pump genuinely never presented, in either environment. The gate's caution was wrong in the charitable direction; the counter was simply never drawn.

## §2 Gate vs hardware, reconciled

The Azahar gate (phase2/m5b23-azahar-visual-gate.md) and this hardware run agree on the shape and differ on the death certificate, in the usual direction (the emulator is the more pessimistic environment):

| | Gate (Azahar) | Hardware (Claude's read) |
|---|---|---|
| Boot park | gone (past line 188) | gone — double-free fix confirmed |
| Creation texture failures | 23 pre-BEGIN | white textures 77 → 71 |
| Load depth | IMAGESLOT 77 serves, MUSIC serve printed | 3.5 min into yavin1, whole texture phase cleared |
| Death | `Z_Malloc 131117 B (TAG_FILESYS)`, LINEAR free=23,424 | jedi_tf `model.glm` 1.3 MB read, 14.2 MB free in 9,341 pieces |
| Bottom counter | loadpumps=0 (attributed to emulator seat) | loadpumps=0 — the pump's own bug, both environments |

Both deaths are the load running out of usable room mid-yavin1; the specific request that fails differs by environment, as it has throughout the M5 line.

## §3 What this verdict sets up

Claude's M5B24 (PR #1, head f36a9ee6) answers both convictions from this run, in his words relayed by Nate:

- **GLMHUNK:** player and NPC model files now load into the hunk pool first (capped at 10 MB; if it's full they fall back to the old route), so the long-lived model pins stop shredding the main heap. Log signature: `M5B24 GLMHUNK serve`.
- **Load pump fix:** the counter now draws even with the game's always-open frame, so `loadpumps` should be above 0 and the bottom screen should count up during the load.

The M5B24 build + gate record is phase2/m5-24-impl.md / phase2/m5b24-azahar-visual-gate.md. If M5B24 reaches the map on hardware, it is the first build ever to do it.
