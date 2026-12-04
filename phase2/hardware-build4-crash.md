# JK Build 4 (Spike A smoke) — CRASH on Nate's hardware, Dec 3, 2026
build4.log complete through GL init + all CAPABILITY lines (VERSION 1.1,
RENDERER "DMP PICA200 (clean-room GL subset)", maxTextureUnits=2), then
NOTHING — no frame lines. crash_dump_00000019.dmp (748 B, process
"Jedi Kni...") received. Reading: our GL layer initializes and reports
capabilities correctly on hardware; the crash is in the first-frame path
after capability print (texture creation/upload, shader/program setup, or
first draw submission). Analysis dispatched same evening.
