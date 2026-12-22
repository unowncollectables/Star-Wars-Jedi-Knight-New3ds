# M5B54 (59.0.0) implementation record

Base: M5B53 (58.0.0), all of it. Source: Nate's M5B52 log (in game ~110 ms
a frame: FRAMET present ~57 ms, gpudraw ~58 ms, gpuproc ~53 ms; the CPU
frame and the GPU frame ran one after the other).

## LATEBEGIN (gl_core.c, gl_texture.c)
WIN_Present presented and at once opened the next frame; C3D_FrameBegin
waits for the GPU to finish the frame just sent. jkaBackend_BeginFrame now
only marks a frame pending; jkaBackend_EnsureFrame opens it at the first
Submit, Clear, DirectVerts/DirectIndices, Present, or texture change
(TexImage2D, TexSubImage2D, TexParameter*, DeleteTextures,
TexImageCached). jkaBackend_InFrame, the load pump and Finish treat a
pending frame as open, so their behaviour is unchanged. Game logic and the
renderer front end (~30 ms in M5B52) now overlap the GPU.

## NOVSYNCWAIT (gl_core.c)
C3D_FRAME_SYNCDRAW also waits for the next VBlank tick. Frames more than
20 ms apart open without it (the swap still happens in VBlank); faster
frames keep it, so menus stay capped at 60 fps (emulator: 49 fps on the
loading screen, under the cap).

## Checked, not changed
- yavin1b: M5B48 ran out of main memory ~12 s in. Since then: sounds capped
  at 10 MB (yavin1b held 19 MB) and static image copies freed (~8 MB);
  M5B52 in game had ~12.6 MB main free. Not yet seen on hardware.
- Cutscene layer: yavin1's cutscene uses the same sky-portal scene as the
  M5B53 CLEARORDER fault; no other cause found in code.
- Lowered settings kept: the GPU is the slowest part of a frame.
- All textures are single-level (no mipmaps); mips would cost ~+33% of
  ~25 MB texture memory, more than the ~9 MB linear free in game.
