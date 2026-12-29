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

## ETCORDER (etc1_codec.c): load speed
ETC1 encoding was 44 s of the 120 s yavin1 load (M5B52 LOADPROF etc1).
evalSubblockFast now tries the modifier table whose span fits the
subblock's spread first, then outward, 5 tables (was all 8 in order).
PC benchmark on 7 frames from Nate's videos (512x512, best of 6): 41.9 ->
28.3 ms per image (-32%), RMSE 3.097 -> 3.101. With all 8 tables the
span-first order gives identical output 13% faster.

## JPGFAST (tr_image_jpg.cpp)
JDCT_IFAST and no fancy chroma upsampling on the 3DS.

## Checked, not changed
- yavin1b: the M5B52 hardware run loaded yavin1b (BSPSPLIT checksum
  c4cc6ad8) and reached INGAME there, then played on with ~12.6 MB main
  free; the M5B48 out-of-memory there is gone.
- Cutscene layer: yavin1's cutscene uses the same sky-portal scene as the
  M5B53 CLEARORDER fault; no other cause found in code.
- Lowered settings kept: the GPU is the slowest part of a frame.
- All textures are single-level (no mipmaps). Mips would likely cut GPU
  time, but cost ~+3 MB linear per level (of ~9 MB free) plus ~33% more
  encode time; not taken while yavin1b's margin is unproven over a
  whole session.
