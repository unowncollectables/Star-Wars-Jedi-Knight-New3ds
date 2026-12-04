# JK Build 5 hardware verdict — Nate's log + eyes, Dec 3, 2026
LOG: flawless run — both textures uploaded via the DMA path (texB into
VRAM at 0x1f05dc00, the exact address that faulted in Build 4), FRAME 0
presented, 5,284 frames at a steady 16.9 ms (60 fps), HOME suspend gap
visible in the timing (one 70.8 ms window), START -> CLEAN EXIT.
EYES: top screen SOLID BLUE only — no triangle, no quad. The clear
colour + present path work; the GEOMETRY does not appear. Suspects:
MVP/matrix path, draw submission (vertices never reaching the GPU),
or face culling. Build 6 = self-diagnosing draw-path bisect.
