/*
 * etc1_codec.h — ETC1 / ETC1A4 codec for the JK GL layer (M5 rung 3).
 *
 * Encoder + spec decoder, shared verbatim between the device GL
 * layer (gl_texture.c) and the host verification tool
 * (phase2/scratch/m5etc1/etc1_verify.c) so the bytes the host
 * measures are the bytes the device uploads.
 *
 * Conventions (all hardware-validated by the Jak programme on the
 * same PICA200 — jak-3ds-port/phase1/textures/TEXTURE-SPEC.md and
 * etc1a4-alpha-audit.md):
 *  - Texel input order is the layer's CPU-copy order: [A,B,G,R]
 *    per texel, row-major.
 *  - ETC1 block: standard Khronos 8-byte block, big-endian bit
 *    order within the block.
 *  - Level layout in texture memory: 4x4 blocks grouped into
 *    8x8-pixel tiles (2x2 blocks); tiles in raster order; blocks
 *    within a tile in Morton order (bx + 2*by).
 *  - ETC1A4 block: 16 bytes = 8 bytes alpha, then the 8-byte ETC1
 *    colour block. Alpha: pixel (x,y) sits at sequence index
 *    n = x*4 + y (column-major), byte n/2, LOW nibble if n is
 *    even; decoded alpha = nibble * 17.
 *  - Encoder design mirrors the Jak converter's (per-4x4 block:
 *    both flips x {differential 5-5-5, individual 4-4-4} x all 8
 *    modifier tables, per-pixel best modifier), reimplemented in
 *    integer math with span-guided table order + early-out table
 *    evaluation for device-side speed. It is NOT a cluster-fit
 *    encoder; the layer's RMSE escape (gl_texture.c) catches the
 *    blocks it handles badly.
 */
#ifndef JKA_ETC1_CODEC_H
#define JKA_ETC1_CODEC_H

#include <stddef.h>

/* Bytes of one level at dims w,h (both multiples of 4, >= 8 in the
 * layer's use). withAlpha: ETC1A4 (16 B/block) else ETC1 (8 B). */
size_t jkaEtc1LevelBytes(int w, int h, int withAlpha);

/* Encode one 4x4 block of [A,B,G,R] texels (row-major) into an
 * 8-byte ETC1 block. Returns the RGB squared-error sum of the
 * winning candidate (pre-clamp decode vs source). */
int jkaEtc1EncodeBlock(const unsigned char px[16][4], unsigned char out[8]);

/* Spec-decode one 8-byte ETC1 block to 16 RGB texels (row-major,
 * R,G,B per texel). Verification only. */
void jkaEtc1DecodeBlock(const unsigned char in[8], unsigned char rgb[16][3]);

/* Encode a whole level (w,h multiples of 4) from [A,B,G,R] texels
 * into PICA-tiled order at `out` (jkaEtc1LevelBytes() bytes).
 * If sseOut is non-NULL it receives the total squared error of the
 * round trip (RGB for ETC1; RGB+alpha for ETC1A4, alpha decoded
 * as nibble*17) measured by decoding the produced blocks — the
 * caller derives RMSE from it. Returns 0 on success. */
int jkaEtc1EncodeLevelTiled(const unsigned char *abgr, int w, int h,
                            int withAlpha, unsigned char *out,
                            unsigned *sseOut);

#endif /* JKA_ETC1_CODEC_H */
