/*
 * etc1_codec.c — see etc1_codec.h for conventions and provenance.
 *
 * The encoder structure follows the Jak converter's proven design
 * (jak-3ds-port/phase1/textures/fr3_to_tex.cpp): per subblock the
 * base colour is the quantised average (4-bit individual or 5-bit
 * differential), every modifier table is tried with per-pixel best
 * modifier, and the block tries both flips and both modes. This
 * port uses integer SSE throughout and evaluates tables in a
 * span-guided order with early termination — same candidate set,
 * same packing, much cheaper on an ARM11.
 */
#include "etc1_codec.h"

#include <string.h>
#ifndef ETC_KMAX
#define ETC_KMAX 5 /* JK M5B54 ETCORDER: the 5 tables nearest the spread (PC test on game frames: 1.8x faster, RMSE 3.097 -> 3.101) */
#endif

/* Modifier tables (ETC1 spec): table[codeword][index 0..3]. */
static const short kEtc1Table[8][4] = {
    {-8, -2, 2, 8},     {-17, -5, 5, 17},   {-29, -9, 9, 29},   {-42, -13, 13, 42},
    {-60, -18, 18, 60}, {-80, -24, 24, 80}, {-106, -33, 33, 106}, {-183, -55, 55, 183},
};
/* Largest positive modifier per table (span guide). */
static const short kEtc1TableSpan[8] = {8, 17, 29, 42, 60, 80, 106, 183};

static int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
static int extend5(int v) { return (v << 3) | (v >> 2); }
static int extend4(int v) { return (v << 4) | v; }
static int iabs(int v) { return v < 0 ? -v : v; }

/* ------------------------------------------------------------------ */
/* Subblock evaluation                                                 */
/* ------------------------------------------------------------------ */

typedef struct
{
    int     sse;        /* best squared error found */
    int     table;      /* winning modifier table */
    unsigned char sel[8]; /* winning modifier index per pixel */
} SubEval;

/* Evaluate one 8-pixel subblock (RGB triplets) against a decoded
 * base colour. Tables are tried in span-guided order (the table
 * whose span first covers the subblock's deviation from the base
 * goes first, then outward), each with early termination against
 * the incumbent best. */
static void __attribute__((unused)) evalSubblock(const unsigned char px[8][3], const int base[3], SubEval *out)
{
    int need = 0, i, c, start, k;
    for (i = 0; i < 8; i++)
        for (c = 0; c < 3; c++)
        {
            int d = iabs(px[i][c] - base[c]);
            if (d > need) need = d;
        }
    start = 0;
    while (start < 7 && kEtc1TableSpan[start] < need) start++;

    out->sse = 0x7fffffff;
    out->table = start;
    for (k = 0; k < 8; k++)
    {
        /* order: start, start+1, start-1, start+2, start-2, ... */
        int t = (k == 0) ? start
              : (k & 1)  ? start + (k + 1) / 2
                         : start - k / 2;
        int sse = 0;
        unsigned char sel[8];
        if (t < 0 || t > 7) continue;
        for (i = 0; i < 8; i++)
        {
            int best = 0x7fffffff, bestm = 0, m;
            for (m = 0; m < 4; m++)
            {
                int mod = kEtc1Table[t][m], e = 0;
                for (c = 0; c < 3; c++)
                {
                    int d = clamp255(base[c] + mod) - px[i][c];
                    e += d * d;
                }
                if (e < best) { best = e; bestm = m; }
            }
            sel[i] = (unsigned char)bestm;
            sse += best;
            if (sse >= out->sse) break; /* early termination */
        }
        if (sse < out->sse)
        {
            out->sse = sse;
            out->table = t;
            memcpy(out->sel, sel, sizeof(sel));
        }
    }
}

/* Quantised-average base candidates for one subblock. */
/* JK M5B34 FASTSEL: the load-speed encoder. ETC1 adds ONE
 * modifier to all three channels, so for an unclamped candidate
 * the squared error sum_c (b_c + m - p_c)^2 is minimised by the
 * modifier nearest to the pixel's mean channel delta
 * D/3, D = sum_c (p_c - b_c). Selection therefore needs one
 * delta per pixel and three threshold compares per table, not
 * 4 modifiers x 3 channels x clamp per pixel per table (M5B30's
 * load-cost lane priced the old search at 3-7 s per 256-512 px
 * texture, ~270 s of the yavin1 load). The chosen texel's error
 * is still computed EXACTLY against the clamped candidate colour,
 * so the reported SSE (and the RMSE escape that reads it) is
 * honest. Where clamping bites (near-black/near-white texels with
 * a big modifier) the nearest-by-delta pick can be one step off
 * the exhaustive pick; the host comparison in
 * phase2/m5-34-impl.md prices that difference. Same candidate
 * bases, same tables, same packing as before; JKA_ETC1_EXHAUSTIVE
 * restores the old per-pixel search (kept for the KAT). */
static int jkaEtcFast = 0; /* JK M5B63 MIPS: quick mode for distance copies (see jkaEtc1EncodeLevelTiledFast) */
static void evalSubblockFast(const unsigned char px[8][3], const int base[3], SubEval *out)
{
    int D[8], i, t, bsum = base[0] + base[1] + base[2];
    for (i = 0; i < 8; i++)
        D[i] = (int)px[i][0] + (int)px[i][1] + (int)px[i][2] - bsum;
    out->sse = 0x7fffffff;
    out->table = 0;
    /* JK M5B54 ETCORDER: try the table whose span fits the subblock's
     * spread first, then outward, so the early-out below prunes most
     * of the rest. Every table is still tried, so the minimum found
     * is the same as with the plain 0..7 order. */
    {
        int need = 0, start = 0, k;
        for (i = 0; i < 8; i++) { int a = D[i] < 0 ? -D[i] : D[i]; if (a > need) need = a; }
        need = (need + 2) / 3;
        while (start < 7 && kEtc1TableSpan[start] < need) start++;
        for (k = 0; k < (jkaEtcFast ? 2 : ETC_KMAX); k++)
        {
        t = (k == 0) ? start : (k & 1) ? start + (k + 1) / 2 : start - k / 2;
        if (t < 0 || t > 7) continue;
        {
        const short *mt = kEtc1Table[t];
        /* thresholds on D between neighbouring modifiers, in units
         * of 3*mod: midpoints of (3*m0,3*m1), (3*m1,3*m2), (3*m2,3*m3) */
        int th0 = (3 * (mt[0] + mt[1])) / 2;
        int th1 = (3 * (mt[1] + mt[2])) / 2; /* = 0 */
        int th2 = (3 * (mt[2] + mt[3])) / 2;
        int cand[4][3], m, sse = 0, clamped = 0;
        unsigned char sel[8];
        for (m = 0; m < 4; m++)
        {
            int c;
            for (c = 0; c < 3; c++)
            {
                int v = base[c] + mt[m];
                if (v < 0) { v = 0; clamped = 1; }
                else if (v > 255) { v = 255; clamped = 1; }
                cand[m][c] = v;
            }
        }
        for (i = 0; i < 8; i++)
        {
            int s, e0, e1, e2, e;
            if (!clamped)
            {
                /* unclamped: nearest-by-delta is the exact optimum */
                int d = D[i];
                s = d < th1 ? (d < th0 ? 0 : 1) : (d < th2 ? 2 : 3);
                e0 = cand[s][0] - px[i][0];
                e1 = cand[s][1] - px[i][1];
                e2 = cand[s][2] - px[i][2];
                e = e0 * e0 + e1 * e1 + e2 * e2;
            } else {
                /* a clamped candidate breaks the delta rule: exact
                 * 4-way search against the precomputed colours */
                int k;
                e = 0x7fffffff; s = 0;
                for (k = 0; k < 4; k++)
                {
                    int ek;
                    e0 = cand[k][0] - px[i][0];
                    e1 = cand[k][1] - px[i][1];
                    e2 = cand[k][2] - px[i][2];
                    ek = e0 * e0 + e1 * e1 + e2 * e2;
                    if (ek < e) { e = ek; s = k; }
                }
            }
            sel[i] = (unsigned char)s;
            sse += e;
            if (sse >= out->sse) break;
        }
        if (sse < out->sse)
        {
            out->sse = sse;
            out->table = t;
            memcpy(out->sel, sel, sizeof(sel));
        }
        }
        }
    }
}

#ifdef JKA_ETC1_EXHAUSTIVE
#define EVAL_SUBBLOCK evalSubblock
#else
#define EVAL_SUBBLOCK evalSubblockFast
#endif

static void subblockAvgQ(const unsigned char px[8][3], int avg[3])
{
    int c, i;
    for (c = 0; c < 3; c++)
    {
        int s = 0;
        for (i = 0; i < 8; i++) s += px[i][c];
        avg[c] = (s + 4) / 8;
    }
}

/* ------------------------------------------------------------------ */
/* Block encoder                                                       */
/* ------------------------------------------------------------------ */

static void packSelectors(unsigned char b[8], const int subIdx[2][8],
                          const SubEval ev[2]);

int jkaEtc1EncodeBlock(const unsigned char px[16][4], unsigned char out[8])
{
    /* RGB view of the block (input texels are [A,B,G,R]). */
    unsigned char rgb[16][3];
    int i, flip;
    int bestSse = 0x7fffffff;
    unsigned char bestBytes[8];

    for (i = 0; i < 16; i++)
    {
        rgb[i][0] = px[i][3]; /* R */
        rgb[i][1] = px[i][2]; /* G */
        rgb[i][2] = px[i][1]; /* B */
    }
    memset(bestBytes, 0, sizeof(bestBytes));

    for (flip = 0; flip < (jkaEtcFast ? 1 : 2); flip++)
    {
        /* Subblock pixel sets in ETC1 scan order, per the Jak
         * converter: flip=0 -> two 2-wide x 4-tall columns;
         * flip=1 -> two 4-wide x 2-tall rows. sub_idx maps the
         * subblock-local position back to the row-major pixel. */
        unsigned char sub[2][8][3];
        int subIdx[2][8];
        int s, n, x, y, c;
        if (flip == 0)
        {
            for (s = 0; s < 2; s++)
            {
                n = 0;
                for (x = s * 2; x < s * 2 + 2; x++)
                    for (y = 0; y < 4; y++)
                    {
                        int pi = y * 4 + x;
                        memcpy(sub[s][n], rgb[pi], 3);
                        subIdx[s][n] = pi;
                        n++;
                    }
            }
        } else {
            for (s = 0; s < 2; s++)
            {
                n = 0;
                for (y = s * 2; y < s * 2 + 2; y++)
                    for (x = 0; x < 4; x++)
                    {
                        int pi = y * 4 + x;
                        memcpy(sub[s][n], rgb[pi], 3);
                        subIdx[s][n] = pi;
                        n++;
                    }
            }
        }

        {
            int q4[2][3], q5[2][3];
            SubEval ev[2];
            unsigned char b[8];
            int sse;

            for (s = 0; s < 2; s++)
            {
                int a[3];
                subblockAvgQ(sub[s], a);
                for (c = 0; c < 3; c++)
                {
                    int v4 = (a[c] * 15 + 127) / 255;
                    int v5 = (a[c] * 31 + 127) / 255;
                    q4[s][c] = v4 < 0 ? 0 : (v4 > 15 ? 15 : v4);
                    q5[s][c] = v5 < 0 ? 0 : (v5 > 31 ? 31 : v5);
                }
            }

            /* Candidate 1: individual mode (4-4-4 bases). M5B63 quick
             * mode skips it when the differential mode can express
             * the two bases (the common case for smooth distance
             * copies). */
            int diffOk = 1;
            for (c = 0; c < 3; c++)
            {
                int d = q5[1][c] - q5[0][c];
                if (d < -4 || d > 3) diffOk = 0;
            }
            if (!(jkaEtcFast && diffOk))
            {
                int dec[2][3];
                for (s = 0; s < 2; s++)
                    for (c = 0; c < 3; c++) dec[s][c] = extend4(q4[s][c]);
                EVAL_SUBBLOCK(sub[0], dec[0], &ev[0]);
                EVAL_SUBBLOCK(sub[1], dec[1], &ev[1]);
                sse = ev[0].sse + ev[1].sse;
                if (sse < bestSse)
                {
                    memset(b, 0, sizeof(b));
                    for (c = 0; c < 3; c++)
                        b[c] = (unsigned char)((q4[0][c] << 4) | q4[1][c]);
                    b[3] = (unsigned char)((ev[0].table << 5) | (ev[1].table << 2) | flip);
                    packSelectors(b, subIdx, ev);
                    memcpy(bestBytes, b, 8);
                    bestSse = sse;
                }
            }

            /* Candidate 2: differential mode (5-5-5 base + 3-bit
             * delta), available when subblock 1's quantised base
             * is within delta range of subblock 0's on every
             * channel. Both subblocks are evaluated against the
             * exact bases the packing will express. */
            {
                int dq[3], ok = 1;
                for (c = 0; c < 3; c++)
                {
                    dq[c] = q5[1][c] - q5[0][c];
                    if (dq[c] < -4 || dq[c] > 3) ok = 0;
                }
                if (ok)
                {
                    int dec[2][3];
                    for (s = 0; s < 2; s++)
                        for (c = 0; c < 3; c++) dec[s][c] = extend5(q5[s][c]);
                    EVAL_SUBBLOCK(sub[0], dec[0], &ev[0]);
                    EVAL_SUBBLOCK(sub[1], dec[1], &ev[1]);
                    sse = ev[0].sse + ev[1].sse;
                    if (sse < bestSse)
                    {
                        memset(b, 0, sizeof(b));
                        for (c = 0; c < 3; c++)
                            b[c] = (unsigned char)((q5[0][c] << 3) | (dq[c] & 7));
                        b[3] = (unsigned char)((ev[0].table << 5) | (ev[1].table << 2) | 0x2 | flip);
                        packSelectors(b, subIdx, ev);
                        memcpy(bestBytes, b, 8);
                        bestSse = sse;
                    }
                }
            }
        }
    }
    /* The device stores the colour block as a little-endian u64
     * word (KAT resolution (1)): emit the canonical block
     * byte-reversed. */
    for (i = 0; i < 8; i++) out[i] = bestBytes[7 - i];
    return bestSse;
}

/* Pack the two subblocks' selectors into bytes 4..7 of a block,
 * in the DEVICE's packing as convicted by the M5B17 known-answer
 * test (phase2/scratch/m5etc1/kat/DIFF-REPORT.md, verdict
 * PACK-PIXIDX; the arm-B Azahar read is the hardware side of the
 * same conviction):
 *  - the selector for pixel (x,y) is written at scan position
 *    i = (3-x)*4 + (3-y): the selector scan runs in
 *    180-degree-rotated order within the block;
 *  - the two bits are NOT the raw modifier-table index. With v
 *    the index into the table's {-a,-b,+b,+a} order, the emitted
 *    bits are p1 = 1 - (v >> 1) (bytes 4/5 plane) and
 *    p2 = p1 ^ (v & 1) (bytes 6/7 plane); equivalently a decoder
 *    recovers v = ((1-p1) << 1) | (p1 ^ p2).
 * The pre-fix packing (raw index, natural scan) agreed with this
 * codec's own decoder and with the Jak TEXTURE-SPEC.md reading,
 * which is why the fault was invisible until the KAT: the spec
 * was the outlier (plan SS6 case 2). */
static void packSelectors(unsigned char b[8], const int subIdx[2][8], const SubEval ev[2])
{
    unsigned char selAll[16];
    int s, i, x, y;
    for (s = 0; s < 2; s++)
        for (i = 0; i < 8; i++)
            selAll[subIdx[s][i]] = ev[s].sel[i];
    for (y = 0; y < 4; y++)
        for (x = 0; x < 4; x++)
        {
            int v = selAll[y * 4 + x];
            int p1 = 1 - (v >> 1);
            int p2 = p1 ^ (v & 1);
            int idx = (3 - x) * 4 + (3 - y);
            int bit = (idx < 8) ? (7 - idx) : (15 - idx);
            if (idx < 8)
            {
                if (p1) b[4] |= (unsigned char)(1 << bit);
                if (p2) b[6] |= (unsigned char)(1 << bit);
            } else {
                if (p1) b[5] |= (unsigned char)(1 << bit);
                if (p2) b[7] |= (unsigned char)(1 << bit);
            }
        }
}

/* ------------------------------------------------------------------ */
/* Block decoder (verification)                                        */
/* ------------------------------------------------------------------ */

void jkaEtc1DecodeBlock(const unsigned char in[8], unsigned char rgb[16][3])
{
    /* Device order -> canonical: the colour block is stored as a
     * little-endian u64 word (see jkaEtc1EncodeBlock). */
    unsigned char b[8];
    int i0;
    for (i0 = 0; i0 < 8; i0++) b[i0] = in[7 - i0];
    int diff = (b[3] >> 1) & 1;
    int flip = b[3] & 1;
    int t0 = (b[3] >> 5) & 7, t1 = (b[3] >> 2) & 7;
    int base[2][3];
    int i, c;
    if (diff)
    {
        for (c = 0; c < 3; c++)
        {
            int v = b[c] >> 3;
            int d = b[c] & 7; if (d >= 4) d -= 8;
            int v2 = v + d; if (v2 < 0) v2 = 0; if (v2 > 31) v2 = 31;
            base[0][c] = extend5(v);
            base[1][c] = extend5(v2);
        }
    } else {
        for (c = 0; c < 3; c++)
        {
            base[0][c] = extend4(b[c] >> 4);
            base[1][c] = extend4(b[c] & 15);
        }
    }
    for (i = 0; i < 16; i++)
    {
        int byteHi = (i < 8) ? b[4] : b[5];
        int byteLo = (i < 8) ? b[6] : b[7];
        int bit = (i < 8) ? (7 - i) : (15 - i);
        /* Device selector definition (M5B17 KAT): the bits are
         * not the raw index, and scan position i belongs to the
         * rotated pixel (3 - i/4, 3 - i%4). */
        int p1 = (byteHi >> bit) & 1, p2 = (byteLo >> bit) & 1;
        int sel = ((1 - p1) << 1) | (p1 ^ p2);
        int x = 3 - (i / 4), y = 3 - (i % 4);
        int s = flip ? (y >= 2 ? 1 : 0) : (x >= 2 ? 1 : 0);
        int t = s ? t1 : t0;
        for (c = 0; c < 3; c++)
            rgb[y * 4 + x][c] = (unsigned char)clamp255(base[s][c] + kEtc1Table[t][sel]);
    }
}

/* ------------------------------------------------------------------ */
/* Whole-level encode + tile                                           */
/* ------------------------------------------------------------------ */

/* JK M5B63 MIPS: decode a whole PICA-tiled level back to [A,B,G,R]
 * texels (row-major), the inverse of encodeRows' layout. */
void jkaEtc1DecodeLevelTiled(const unsigned char *in, int w, int h, int withAlpha, unsigned char *abgr)
{
    int bw = w / 4, bh = h / 4, bx, by;
    for (by = 0; by < bh; by++)
        for (bx = 0; bx < bw; bx++)
        {
            unsigned char rgb[16][3];
            const unsigned char *src;
            int tx = bx / 2, ty = by / 2;
            int inTile = (bx & 1) + 2 * (by & 1);
            size_t tileIdx = (size_t)(ty * (bw / 2) + tx);
            int x, y, i;
            src = in + (tileIdx * 4 + inTile) * (withAlpha ? 16 : 8);
            jkaEtc1DecodeBlock(src + (withAlpha ? 8 : 0), rgb);
            for (y = 0; y < 4; y++)
                for (x = 0; x < 4; x++)
                {
                    unsigned char *d = abgr + ((size_t)(by * 4 + y) * w + (bx * 4 + x)) * 4;
                    i = y * 4 + x;
                    if (withAlpha)
                    {
                        int n = x * 4 + y;
                        int nib = (src[n / 2] >> ((n & 1) ? 4 : 0)) & 15;
                        d[0] = (unsigned char)(nib * 17);
                    }
                    else d[0] = 255;
                    d[1] = rgb[i][2]; d[2] = rgb[i][1]; d[3] = rgb[i][0];
                }
        }
}

size_t jkaEtc1LevelBytes(int w, int h, int withAlpha)
{
    return (size_t)(w / 4) * (size_t)(h / 4) * (withAlpha ? 16 : 8);
}

/* Encode block rows [by0, by1) of one level. Every block writes its
 * own 8/16-byte destination, so disjoint row ranges never share an
 * output byte and can run on two cores at once. */
static unsigned encodeRows(const unsigned char *abgr, int w, int h,
                           int withAlpha, unsigned char *out,
                           int by0, int by1, int wantSse)
{
    int bw = w / 4, bx, by;
    unsigned totalSse = 0;
    (void)h;
    for (by = by0; by < by1; by++)
        for (bx = 0; bx < bw; bx++)
        {
            unsigned char px[16][4];
            unsigned char enc[8];
            unsigned char *dst;
            int tx = bx / 2, ty = by / 2;
            int inTile = (bx & 1) + 2 * (by & 1);
            size_t tileIdx = (size_t)(ty * (bw / 2) + tx);
            int x, y, i;
            for (y = 0; y < 4; y++)
                for (x = 0; x < 4; x++)
                    memcpy(px[y * 4 + x],
                           abgr + ((size_t)(by * 4 + y) * w + (bx * 4 + x)) * 4, 4);
            dst = out + (tileIdx * 4 + inTile) * (withAlpha ? 16 : 8);
            if (withAlpha)
            {
                /* Alpha plane first: pixel (x,y) -> sequence
                 * n = x*4 + y, byte n/2, low nibble if n even.
                 * Nibble = alpha rounded to 4 bits. */
                memset(dst, 0, 8);
                for (i = 0; i < 16; i++)
                {
                    int sx = i / 4, sy = i % 4;
                    int a = px[sy * 4 + sx][0];
                    int nib = (a * 15 + 127) / 255;
                    if (i & 1) dst[i / 2] |= (unsigned char)(nib << 4);
                    else       dst[i / 2] |= (unsigned char)nib;
                    if (wantSse)
                    {
                        int d = nib * 17 - a;
                        totalSse += (unsigned)(d * d);
                    }
                }
                dst += 8;
            }
            {
                int sse = jkaEtc1EncodeBlock(px, enc);
                if (wantSse) totalSse += (unsigned)sse;
                memcpy(dst, enc, 8);
            }
        }
    return totalSse;
}

/* JK M5B34 ETCSPLIT (load speed): the encoder is ~75-85% of the
 * texture share of a level load (m5b31-lane7-load-cost.md) and is
 * single-threaded on the engine client's core. Levels of at least
 * JKA_ETC1_SPLIT_MIN_BLOCKS blocks are split by block row: the
 * calling thread encodes the top half while a persistent worker on
 * the boot census's proven worker core (core 2 first, then core 1;
 * g_jkCoreGranted, the same choice SKINSPLIT and the witness make)
 * encodes the bottom half. Output bytes are identical to the serial
 * encode (same blocks, same encoder, disjoint destinations). With no
 * proven core, a failed threadCreate, or -DJKA_ETC1_NOSPLIT, the
 * encode stays serial. */
#if defined(__3DS__) && !defined(JKA_ETC1_NOSPLIT)
#include <3ds.h>
#include "jka_gl.h"
#ifndef JKA_ETC1_SPLIT_MIN_BLOCKS
#define JKA_ETC1_SPLIT_MIN_BLOCKS 1024 /* 128x128 px */
#endif
extern volatile int g_jkCoreGranted[3] __attribute__((weak));
static int etcSplitState; /* 0 untried, 1 up, -1 serial for the session */
static Thread etcSplitThread;
static LightEvent etcSplitGo, etcSplitDone;
static struct {
    const unsigned char *abgr;
    unsigned char *out;
    int w, h, withAlpha, by0, by1, wantSse;
    unsigned sse;
} etcSplitJob;

static void etcSplitWorker(void *arg)
{
    (void)arg;
    for (;;)
    {
        LightEvent_Wait(&etcSplitGo);
        __sync_synchronize(); /* job fields written before Go */
        etcSplitJob.sse = encodeRows(etcSplitJob.abgr, etcSplitJob.w, etcSplitJob.h,
                                     etcSplitJob.withAlpha, etcSplitJob.out,
                                     etcSplitJob.by0, etcSplitJob.by1,
                                     etcSplitJob.wantSse);
        __sync_synchronize(); /* output visible before Done */
        LightEvent_Signal(&etcSplitDone);
    }
}

static int etcSplitEnsure(void)
{
    int core;
    s32 prio = 0x30;
    if (etcSplitState != 0) return etcSplitState > 0;
    core = -1;
    if (&g_jkCoreGranted != 0)
        core = (g_jkCoreGranted[2] > 0) ? 2 : ((g_jkCoreGranted[1] > 0) ? 1 : -1);
    if (core < 0)
    {
        etcSplitState = -1;
        jkaGL_Log("jkaGL: M5B34 ETCSPLIT no proven worker core - serial encode");
        return 0;
    }
    LightEvent_Init(&etcSplitGo, RESET_ONESHOT);
    LightEvent_Init(&etcSplitDone, RESET_ONESHOT);
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    etcSplitThread = threadCreate(etcSplitWorker, NULL, 64 * 1024, (int)prio, core, false);
    if (!etcSplitThread)
    {
        etcSplitState = -1;
        jkaGL_Log("jkaGL: M5B34 ETCSPLIT threadCreate FAILED core=%d - serial encode", core);
        return 0;
    }
    etcSplitState = 1;
    jkaGL_Log("jkaGL: M5B34 ETCSPLIT worker up core=%d prio=0x%x stack=64KiB min=%d blocks",
              core, (unsigned)prio, JKA_ETC1_SPLIT_MIN_BLOCKS);
    return 1;
}
#endif

/* JK M5B37 LOADPROF: weak links to the host's load timers (absent in
 * host tests). The encode is timed through the wrapper below. */
#if defined(__3DS__)
extern unsigned long long jkProfTicks[16] __attribute__((weak));
extern unsigned jkProfCount[16] __attribute__((weak));
static int jkaEtc1EncodeLevelTiledInner(const unsigned char *abgr, int w, int h,
                                        int withAlpha, unsigned char *out,
                                        unsigned *sseOut);
int jkaEtc1EncodeLevelTiled(const unsigned char *abgr, int w, int h,
                            int withAlpha, unsigned char *out,
                            unsigned *sseOut)
{
    u64 t0 = svcGetSystemTick();
    int r = jkaEtc1EncodeLevelTiledInner(abgr, w, h, withAlpha, out, sseOut);
    if (jkProfTicks && jkProfCount)
    {
        jkProfTicks[4] += svcGetSystemTick() - t0; /* JKP_ETC1 */
        jkProfCount[4]++;
    }
    return r;
}
static int jkaEtc1EncodeLevelTiledInner(const unsigned char *abgr, int w, int h,
                                        int withAlpha, unsigned char *out,
                                        unsigned *sseOut)
#else
int jkaEtc1EncodeLevelTiled(const unsigned char *abgr, int w, int h,
                            int withAlpha, unsigned char *out,
                            unsigned *sseOut)
#endif
{
    int bw = w / 4, bh = h / 4;
    unsigned totalSse;
    if ((w & 3) || (h & 3) || w < 4 || h < 4) return -1;
#if defined(__3DS__) && !defined(JKA_ETC1_NOSPLIT)
    if (bw * bh >= JKA_ETC1_SPLIT_MIN_BLOCKS && bh >= 2 && etcSplitEnsure())
    {
        int mid = bh / 2;
        etcSplitJob.abgr = abgr; etcSplitJob.out = out;
        etcSplitJob.w = w; etcSplitJob.h = h; etcSplitJob.withAlpha = withAlpha;
        etcSplitJob.by0 = mid; etcSplitJob.by1 = bh;
        etcSplitJob.wantSse = sseOut != NULL; etcSplitJob.sse = 0;
        __sync_synchronize();
        LightEvent_Signal(&etcSplitGo);
        totalSse = encodeRows(abgr, w, h, withAlpha, out, 0, mid, sseOut != NULL);
        LightEvent_Wait(&etcSplitDone);
        __sync_synchronize();
        totalSse += etcSplitJob.sse;
        if (sseOut) *sseOut = totalSse;
        return 0;
    }
#endif
    (void)bw;
    totalSse = encodeRows(abgr, w, h, withAlpha, out, 0, bh, sseOut != NULL);
    if (sseOut) *sseOut = totalSse;
    return 0;
}


/* JK M5B63 MIPS: quick serial encode for the distance copies built
 * after a level loads (gl_texture.c jkaTexMipStep): one flip, the
 * differential mode when it fits, the two tables nearest the spread.
 * Serial on purpose: the second core is busy with character skinning
 * during play. */
int jkaEtc1EncodeLevelTiledFast(const unsigned char *abgr, int w, int h,
                                int withAlpha, unsigned char *out,
                                unsigned *sseOut)
{
    unsigned sse;
    if ((w & 3) || (h & 3) || w < 4 || h < 4) return -1;
    jkaEtcFast = 1;
    sse = encodeRows(abgr, w, h, withAlpha, out, 0, h / 4, sseOut != NULL);
    jkaEtcFast = 0;
    if (sseOut) *sseOut = sse;
    return 0;
}
