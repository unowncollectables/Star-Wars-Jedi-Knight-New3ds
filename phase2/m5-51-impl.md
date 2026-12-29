# M5B51 (56.0.0) = M5B50 + ETCART ("memory compression", Nathan Dec 21)

What was measured (M5B48 yavin1 load, texture formats):
- World/model textures already ETC1/ETC1A4 (GPU-native compressed, drawn
  directly): ETC1 6.6 MB + ETC1A4 4.0 MB.
- Single-level art (menus, loading screens, HUD icons, sky/2D) was 16-bit:
  RGB565 5.0 MB + RGBA4 3.2 MB, AND each kept its whole CPU copy in MAIN
  memory for its lifetime (the M5B4 copy release only covered ETC/mip builds).

Changes:
- tr_image.cpp: R_FindImageFile sets jkaGLSetStaticArtHint(1) around a
  single-level file image's upload (fonts excluded).
- gl_texture.c: the hint is stored per texture at TexImage (t->staticArt, the
  build is deferred to first bind). A static, fully opaque texture of
  >= 256x256 px takes the ETC1 path (same RMSE <= 10 gate; otherwise the old
  16-bit build). Alpha art is never ETC'd.
- gl_texture.c texBuildPending: CPU copies of static textures are released
  after a successful build, whatever the format (a sub-update reaching one is
  dropped and counted by the existing guard).

Not built (costs more than it saves): LZ4 of idle sounds (16-bit PCM packs
~10-20% with LZ4; sounds already reload from the compressed pk3 under the
M5B49 10 MB cap) and of level data (in active use every frame).

Checked in Azahar with test images on the SD: smooth opaque 512x512 ->
ETC1 (rmse 2.32, 128 KB instead of 512 KB); noisy opaque 512x512 -> RMSE
escape to RGB565; alpha 256x256 -> RGBA5551 untouched; texSubDropped=0.
Not checkable here: the real menu/HUD art and the main memory regained in
yavin1/yavin1b (next log: copiesReleased and M5B49 MEM lines).
