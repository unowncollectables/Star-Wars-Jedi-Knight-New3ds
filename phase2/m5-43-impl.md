# M5B43 implementation record (Dec 17)

Base: M5B42 (47.0.0, work branch 1a307b7), all of it kept. Build: `phase2/build-m5-43.sh`, TAG M5B43, VER 49152 = 48.0.0.

## Why
Nathan asked for load times far past tweaks. M5B41's LOADPROF put about 110 s of the
load in texture work that gives the same result every run: imgdecode 70.5 s
(pk3 inflate + JPEG/PNG/TGA decode), etc1 18.4 s, imgupload 25.6 s (picmip shrink,
light scale, 16-bit pack, swizzle, upload).

## TEXCACHE
- Renderer (`rd-vanilla/tr_image.cpp`, `R_FindImageFile`): before loading a file image,
  look for `sdmc:/jka/cache/t/XX/<fnv>.jtc` keyed by name + mipmap/picmip/TC flags +
  r_picmip. Header carries magic, version 1, the full name (collision check), the
  renderer's internalFormat and upload size, and the GL record. A truncated or stale
  file is deleted and rebuilt.
- Hit: `JK_TcCreateImage` makes the image_t like R_CreateImage and calls
  `jkaGLTexImageCached`, which C3D_TexInit's the stored format/size and
  C3D_TexLoadImage's the stored bytes (already swizzled or ETC-tiled), then the same
  filter/wrap parameters Upload32 and R_CreateImage set.
- Miss: `jkaGLTexCaptureArm` before R_CreateImage; the GL layer copies the level-0 bytes
  it hands C3D_TexLoadImage (uploadStagedLevel / uploadEncodedLevel) and completes the
  record in texBuildPending when the build succeeds single-level with matching size;
  `jkaGLTexCaptureTake` returns it and the renderer writes `<file>.tmp` then renames.
- Under 8x8 (untiled) textures are not cached. Cinematic/lightmap/`*` images never
  touch the cache. `r_texcache 0` turns it off; deleting `sdmc:/jka/cache` rebuilds it.
- The renderer declares the GL record itself: `rd-vanilla/jka_gl_platform.h` is a link to
  the old m2 copy and shadows the gl-layer header. Size checked at compile time (60 B).

## NOSUBCOPY
After a file image is built, the GL layer's retained CPU copy of an uncompressed build is
freed (`jkaGLTexReleaseCpuCopy`). Only cinematics (scratch images) and lightmaps use
TexSubImage, and neither comes through R_FindImageFile. Frees main-heap memory.

## LOADPROF
Slots 13/14 (unused pngdecode/jpgdecode) now read `texcachehit` / `texcachewrite`.
`M5B43 TEXCACHE <why> hits= misses= writes= writefails= bad=` prints at the first hit,
every 256 hits, and at every RE_RegisterImages_LevelLoadEnd.

## Expectations to check in m5b43.log
- Run 1: writes ~= misses, no writefails; load about M5B42's.
- Run 2 (same level): hits ~= the image count (~630), imgdecode/etc1 near 0,
  texcachehit total small. Compare the `load=` line with run 1.
- No white or garbled textures on a cache hit (that would point at the record/format).
