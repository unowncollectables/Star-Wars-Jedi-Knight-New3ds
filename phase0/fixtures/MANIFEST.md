# Fixture manifest — phase0/fixtures/

| File | What it is | Produced by | Verified |
|---|---|---|---|
| `auto_t1_inter.sav` | ojk::SavedGame autosave written at `t1_inter` map entry. 24,326 bytes. sha256 prefix `9628b080569e4bf5`. First chunk `REV_` + version 4. | Desktop build `openjk_sp.x86_64` (OpenJK HEAD `e0d2d8e`), Dec 3, 2026, Nate's retail `assets0–3.pk3` staged; log `../run-savegen2.log` | Loaded back by the same build (`+load auto_t1_inter`, exit 0, no format errors); log `../run-loadback.log` |

Pending additions (see `../save-fixture.md` for the ladder): rung 2
effects-heavy mid-level save (t2_rancor or vjun1), rung 4 PointerTag +
100 KB ICARUS probes, rung 3 Bespin-transition (JK2 phase, needs JK2 data),
rung 5 ARM-load of this exact file (first 3DS build).
