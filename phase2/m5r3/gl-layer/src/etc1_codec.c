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
static void evalSubblock(const unsigned char px[8][3], const int base[3], SubEval *out)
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

    for (flip = 0; flip < 2; flip++)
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

            /* Candidate 1: individual mode (4-4-4 bases). */
            {
                int dec[2][3];
                for (s = 0; s < 2; s++)
                    for (c = 0; c < 3; c++) dec[s][c] = extend4(q4[s][c]);
                evalSubblock(sub[0], dec[0], &ev[0]);
                evalSubblock(sub[1], dec[1], &ev[1]);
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
                    evalSubblock(sub[0], dec[0], &ev[0]);
                    evalSubblock(sub[1], dec[1], &ev[1]);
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
    memcpy(out, bestBytes, 8);
    return bestSse;
}

/* Pack the two subblocks' selectors into bytes 4..7 of a block:
 * scan index of pixel (x,y) is x*4+y (column-major); bytes 4-5
 * hold the selector high bits, bytes 6-7 the low bits. */
static void packSelectors(unsigned char b[8], const int subIdx[2][8], const SubEval ev[2])
{
    unsigned char selAll[16];
    unsigned char scan[16];
    int s, i, x, y;
    for (s = 0; s < 2; s++)
        for (i = 0; i < 8; i++)
            selAll[subIdx[s][i]] = ev[s].sel[i];
    for (y = 0; y < 4; y++)
        for (x = 0; x < 4; x++)
            scan[x * 4 + y] = selAll[y * 4 + x];
    for (i = 0; i < 16; i++)
    {
        int hi = (scan[i] >> 1) & 1, lo = scan[i] & 1;
        if (i < 8) { b[4] |= (unsigned char)(hi << (7 - i)); b[6] |= (unsigned char)(lo << (7 - i)); }
        else       { b[5] |= (unsigned char)(hi << (15 - i)); b[7] |= (unsigned char)(lo << (15 - i)); }
    }
}

/* ------------------------------------------------------------------ */
/* Block decoder (verification)                                        */
/* ------------------------------------------------------------------ */

void jkaEtc1DecodeBlock(const unsigned char b[8], unsigned char rgb[16][3])
{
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
        int sel = (((byteHi >> bit) & 1) << 1) | ((byteLo >> bit) & 1);
        int x = i / 4, y = i % 4; /* scan index is column-major */
        int s = flip ? (y >= 2 ? 1 : 0) : (x >= 2 ? 1 : 0);
        int t = s ? t1 : t0;
        for (c = 0; c < 3; c++)
            rgb[y * 4 + x][c] = (unsigned char)clamp255(base[s][c] + kEtc1Table[t][sel]);
    }
}

/* ------------------------------------------------------------------ */
/* Whole-level encode + tile                                           */
/* ------------------------------------------------------------------ */

size_t jkaEtc1LevelBytes(int w, int h, int withAlpha)
{
    return (size_t)(w / 4) * (size_t)(h / 4) * (withAlpha ? 16 : 8);
}

int jkaEtc1EncodeLevelTiled(const unsigned char *abgr, int w, int h,
                            int withAlpha, unsigned char *out,
                            unsigned *sseOut)
{
    int bw = w / 4, bh = h / 4, bx, by;
    unsigned totalSse = 0;
    if ((w & 3) || (h & 3) || w < 4 || h < 4) return -1;
    for (by = 0; by < bh; by++)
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
                    if (sseOut)
                    {
                        int d = nib * 17 - a;
                        totalSse += (unsigned)(d * d);
                    }
                }
                dst += 8;
            }
            {
                int sse = jkaEtc1EncodeBlock(px, enc);
                if (sseOut) totalSse += (unsigned)sse;
                memcpy(dst, enc, 8);
            }
        }
    if (sseOut) *sseOut = totalSse;
    return 0;
}
