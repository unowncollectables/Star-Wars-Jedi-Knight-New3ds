/* JK M5B47 BSPSPLIT: load a map file as separate lump buffers instead of
 * one block the size of the whole file.
 *
 * Stock JKA reads the whole .bsp into one allocation (CM_LoadMap) and the
 * renderer reads the same block (RE_LoadWorldMap). yavin1b's file is
 * 10,959,860 bytes; at the yavin1 -> yavin1b change the 3DS main heap had
 * 16.9 MB free in 8,860 pieces and no single 10.5 MB hole, so M5B45 quit
 * there (Nathan: "it quits to the menu every time").
 *
 * This reader streams the file once in 64 KB chunks and copies each lump
 * into its own buffer, largest first (the largest takes the retained BSP
 * slot). The returned block is a dheader_t whose fileofs fields are the
 * distances from the header to each lump buffer, so the stock loaders'
 * "base + l->fileofs" arithmetic lands in the right buffer unchanged. The
 * checksum is the same MD4 fold Com_BlockChecksum gives over the whole
 * file, computed as the bytes stream past.
 *
 * Built twice: in the game (JK_BSPSPLIT_HOSTTEST undefined) and in a host
 * test (phase2/tests/bspsplit-host) that checks every lump byte and the
 * checksum against a real map file. */
#include <stdint.h>
#include <string.h>

#ifdef JK_BSPSPLIT_HOSTTEST
#include "bspsplit_host.h"
#else
#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "qcommon/qfiles.h"
#endif

/* ---- MD4 (RFC 1320), streamed; same result as qcommon/md4.cpp ---- */
typedef struct { uint32_t s[4]; uint32_t total; unsigned char buf[64]; unsigned blen; } jkMd4_t;

#define JK_F(x, y, z) (((x) & (y)) | ((~(x)) & (z)))
#define JK_G(x, y, z) (((x) & (y)) | ((x) & (z)) | ((y) & (z)))
#define JK_H(x, y, z) ((x) ^ (y) ^ (z))
#define JK_ROL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

static void JK_Md4Block(uint32_t s[4], const unsigned char *p)
{
	uint32_t X[16], A = s[0], B = s[1], C = s[2], D = s[3];
	for (int j = 0; j < 16; j++)
		X[j] = (uint32_t)p[j * 4] | ((uint32_t)p[j * 4 + 1] << 8) | ((uint32_t)p[j * 4 + 2] << 16) | ((uint32_t)p[j * 4 + 3] << 24);
#define R1(a, b, c, d, k, s) a = JK_ROL(a + JK_F(b, c, d) + X[k], s)
#define R2(a, b, c, d, k, s) a = JK_ROL(a + JK_G(b, c, d) + X[k] + 0x5A827999u, s)
#define R3(a, b, c, d, k, s) a = JK_ROL(a + JK_H(b, c, d) + X[k] + 0x6ED9EBA1u, s)
	R1(A,B,C,D, 0, 3); R1(D,A,B,C, 1, 7); R1(C,D,A,B, 2,11); R1(B,C,D,A, 3,19);
	R1(A,B,C,D, 4, 3); R1(D,A,B,C, 5, 7); R1(C,D,A,B, 6,11); R1(B,C,D,A, 7,19);
	R1(A,B,C,D, 8, 3); R1(D,A,B,C, 9, 7); R1(C,D,A,B,10,11); R1(B,C,D,A,11,19);
	R1(A,B,C,D,12, 3); R1(D,A,B,C,13, 7); R1(C,D,A,B,14,11); R1(B,C,D,A,15,19);
	R2(A,B,C,D, 0, 3); R2(D,A,B,C, 4, 5); R2(C,D,A,B, 8, 9); R2(B,C,D,A,12,13);
	R2(A,B,C,D, 1, 3); R2(D,A,B,C, 5, 5); R2(C,D,A,B, 9, 9); R2(B,C,D,A,13,13);
	R2(A,B,C,D, 2, 3); R2(D,A,B,C, 6, 5); R2(C,D,A,B,10, 9); R2(B,C,D,A,14,13);
	R2(A,B,C,D, 3, 3); R2(D,A,B,C, 7, 5); R2(C,D,A,B,11, 9); R2(B,C,D,A,15,13);
	R3(A,B,C,D, 0, 3); R3(D,A,B,C, 8, 9); R3(C,D,A,B, 4,11); R3(B,C,D,A,12,15);
	R3(A,B,C,D, 2, 3); R3(D,A,B,C,10, 9); R3(C,D,A,B, 6,11); R3(B,C,D,A,14,15);
	R3(A,B,C,D, 1, 3); R3(D,A,B,C, 9, 9); R3(C,D,A,B, 5,11); R3(B,C,D,A,13,15);
	R3(A,B,C,D, 3, 3); R3(D,A,B,C,11, 9); R3(C,D,A,B, 7,11); R3(B,C,D,A,15,15);
#undef R1
#undef R2
#undef R3
	s[0] += A; s[1] += B; s[2] += C; s[3] += D;
}

static void JK_Md4Init(jkMd4_t *m)
{
	m->s[0] = 0x67452301u; m->s[1] = 0xefcdab89u; m->s[2] = 0x98badcfeu; m->s[3] = 0x10325476u;
	m->total = 0; m->blen = 0;
}

static void JK_Md4Update(jkMd4_t *m, const unsigned char *p, unsigned n)
{
	m->total += n;
	if (m->blen)
	{
		unsigned take = 64 - m->blen;
		if (take > n) take = n;
		memcpy(m->buf + m->blen, p, take);
		m->blen += take; p += take; n -= take;
		if (m->blen < 64) return;
		JK_Md4Block(m->s, m->buf);
		m->blen = 0;
	}
	while (n >= 64) { JK_Md4Block(m->s, p); p += 64; n -= 64; }
	if (n) { memcpy(m->buf, p, n); m->blen = n; }
}

/* The fold Com_BlockChecksum returns: the four digest words XORed. */
static uint32_t JK_Md4Fold(jkMd4_t *m)
{
	unsigned char pad[128];
	const uint32_t bits = m->total * 8u;	/* md4.cpp writes a 32-bit length */
	unsigned n = m->blen;
	memset(pad, 0, sizeof(pad));
	memcpy(pad, m->buf, n);
	pad[n] = 0x80;
	unsigned at = (n <= 55) ? 56 : 120;
	pad[at] = (unsigned char)bits; pad[at + 1] = (unsigned char)(bits >> 8);
	pad[at + 2] = (unsigned char)(bits >> 16); pad[at + 3] = (unsigned char)(bits >> 24);
	JK_Md4Block(m->s, pad);
	if (n > 55) JK_Md4Block(m->s, pad + 64);
	return m->s[0] ^ m->s[1] ^ m->s[2] ^ m->s[3];
}

/* ---- the split reader ---- */
#define JK_SPLIT_MAX	2
#define JK_SPLIT_CHUNK	65536
typedef struct { dheader_t *hdr; void *lump[HEADER_LUMPS]; } jkSplit_t;
static jkSplit_t jkSplits[JK_SPLIT_MAX];
static unsigned char jkSplitChunk[JK_SPLIT_CHUNK];

static void JK_SplitRelease(jkSplit_t *sp)
{
	for (int i = 0; i < HEADER_LUMPS; i++)
	{
		if (sp->lump[i]) Z_Free(sp->lump[i]);
		sp->lump[i] = NULL;
	}
	if (sp->hdr) Z_Free(sp->hdr);
	sp->hdr = NULL;
}

extern "C" int JK_BspSplitOwns(const void *hdr)
{
	if (!hdr) return 0;
	for (int k = 0; k < JK_SPLIT_MAX; k++)
		if (jkSplits[k].hdr == hdr) return 1;
	return 0;
}

extern "C" void JK_BspSplitFree(void *hdr)
{
	for (int k = 0; k < JK_SPLIT_MAX; k++)
		if (hdr && jkSplits[k].hdr == hdr) { JK_SplitRelease(&jkSplits[k]); return; }
}

/* Returns the header block (free with JK_BspSplitFree), or NULL when the
 * file is missing, short or malformed. *pChecksum gets what
 * Com_BlockChecksum would return over the whole file. */
extern "C" void *JK_BspSplitLoad(const char *name, int *pLen, unsigned *pChecksum)
{
	jkSplit_t *sp = NULL;
	for (int k = 0; k < JK_SPLIT_MAX && !sp; k++)
		if (!jkSplits[k].hdr) sp = &jkSplits[k];
	if (!sp) { Com_Printf("M5B47 BSPSPLIT no free split slot for %s\n", name); return NULL; }

	fileHandle_t h = 0;
	const int len = FS_FOpenFileRead(name, &h, qfalse);
	if (!h) return NULL;
	if (len < (int)sizeof(dheader_t)) { FS_FCloseFile(h); return NULL; }

	int n = len < JK_SPLIT_CHUNK ? len : JK_SPLIT_CHUNK;
	if (FS_Read(jkSplitChunk, n, h) != n) { FS_FCloseFile(h); return NULL; }

	dheader_t raw;
	memcpy(&raw, jkSplitChunk, sizeof(raw));
	for (size_t i = 0; i < sizeof(dheader_t) / 4; i++)
		((int *)&raw)[i] = LittleLong(((int *)&raw)[i]);
	for (int i = 0; i < HEADER_LUMPS; i++)
	{
		const lump_t *l = &raw.lumps[i];
		if (l->fileofs < 0 || l->filelen < 0 || l->filelen > len || l->fileofs > len - l->filelen)
		{
			Com_Printf("M5B47 BSPSPLIT %s: lump %d out of range (ofs %d len %d, file %d)\n", name, i, l->fileofs, l->filelen, len);
			FS_FCloseFile(h);
			return NULL;
		}
	}

	/* Header first (small), then lumps largest first, so the biggest
	 * one is offered the retained BSP slot before any other claim. */
	sp->hdr = (dheader_t *)Z_Malloc(sizeof(dheader_t), TAG_BSP_DISKIMAGE, qtrue);
	int order[HEADER_LUMPS];
	for (int i = 0; i < HEADER_LUMPS; i++) order[i] = i;
	for (int a = 1; a < HEADER_LUMPS; a++)
		for (int b = a; b > 0 && raw.lumps[order[b]].filelen > raw.lumps[order[b - 1]].filelen; b--)
		{ int t = order[b]; order[b] = order[b - 1]; order[b - 1] = t; }
	for (int k = 0; k < HEADER_LUMPS; k++)
	{
		const int i = order[k];
		sp->lump[i] = raw.lumps[i].filelen > 0 ? Z_Malloc(raw.lumps[i].filelen, TAG_BSP_DISKIMAGE, qfalse) : NULL;
	}

	sp->hdr->ident = raw.ident;
	sp->hdr->version = raw.version;
	for (int i = 0; i < HEADER_LUMPS; i++)
	{
		sp->hdr->lumps[i].filelen = raw.lumps[i].filelen;
		sp->hdr->lumps[i].fileofs = sp->lump[i]
			? (int)((intptr_t)sp->lump[i] - (intptr_t)sp->hdr)
			: (int)sizeof(dheader_t);	/* empty lump: a valid address, nothing read */
	}

	jkMd4_t md;
	JK_Md4Init(&md);
	int pos = 0;
	for (;;)
	{
		JK_Md4Update(&md, jkSplitChunk, (unsigned)n);
		for (int i = 0; i < HEADER_LUMPS; i++)
		{
			if (!sp->lump[i]) continue;
			const int lo = raw.lumps[i].fileofs, hi = lo + raw.lumps[i].filelen;
			const int a = pos > lo ? pos : lo, b = (pos + n) < hi ? (pos + n) : hi;
			if (a < b) memcpy((unsigned char *)sp->lump[i] + (a - lo), jkSplitChunk + (a - pos), (size_t)(b - a));
		}
		pos += n;
		if (pos >= len) break;
		n = (len - pos) < JK_SPLIT_CHUNK ? (len - pos) : JK_SPLIT_CHUNK;
		if (FS_Read(jkSplitChunk, n, h) != n)
		{
			Com_Printf("M5B47 BSPSPLIT %s: short read at %d of %d\n", name, pos, len);
			FS_FCloseFile(h);
			JK_SplitRelease(sp);
			return NULL;
		}
	}
	FS_FCloseFile(h);

	const uint32_t sum = JK_Md4Fold(&md);
	if (pLen) *pLen = len;
	if (pChecksum) *pChecksum = sum;
	int biggest = 0;
	for (int i = 0; i < HEADER_LUMPS; i++) if (raw.lumps[i].filelen > biggest) biggest = raw.lumps[i].filelen;
	Com_Printf("M5B47 BSPSPLIT %s: %d bytes as %d lump buffers (largest %d), checksum %08x\n",
		name, len, HEADER_LUMPS, biggest, (unsigned)sum);
	return sp->hdr;
}
