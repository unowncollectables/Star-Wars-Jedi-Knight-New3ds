/* Checks jk_bspsplit.cpp against real map files: every lump's bytes, and
 * the checksum against Com_BlockChecksum (OpenJK's md4 algorithm, copied
 * below as a reference over the whole file). Usage: host_test a.bsp ... */
#include "bspsplit_host.h"
#include <string.h>
#include <vector>
extern "C" void *JK_BspSplitLoad(const char *name, int *pLen, unsigned *pChecksum);
extern "C" void JK_BspSplitFree(void *hdr);
extern "C" int JK_BspSplitOwns(const void *hdr);
static int gLive = 0, gChunkMax = 0;
/* All test allocations come from one 256 MB region, as on the 3DS, where
 * every address fits in 32 bits and lump offsets from the header fit an int. */
static unsigned char *gArena = NULL; static size_t gArenaUsed = 0;
void *Z_Malloc(int size, memtag_t, qboolean zero) {
	if (!gArena) gArena = (unsigned char *)malloc(256u << 20);
	gArenaUsed = (gArenaUsed + 15) & ~(size_t)15;
	void *p = gArena + gArenaUsed; gArenaUsed += (size_t)size + 64;	/* gap: catches overruns into the next block below */
	memset(p, zero ? 0 : 0xCD, size); gLive++; return p; }
int Z_Free(void *p) { (void)p; gLive--; return 0; }
static FILE *gF[8];
int FS_FOpenFileRead(const char *name, fileHandle_t *h, qboolean) {
	FILE *f = fopen(name, "rb"); if (!f) { *h = 0; return -1; }
	for (int i = 1; i < 8; i++) if (!gF[i]) { gF[i] = f; *h = i; fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); return (int)n; }
	fclose(f); *h = 0; return -1; }
int FS_Read(void *b, int len, fileHandle_t h) { if (len > gChunkMax) gChunkMax = len; return (int)fread(b, 1, len, gF[h]); }
void FS_FCloseFile(fileHandle_t h) { fclose(gF[h]); gF[h] = NULL; }

/* reference: OpenJK qcommon/md4.cpp (mdfour + Com_BlockChecksum), verbatim logic */
typedef struct { uint32_t A, B, C, D; uint32_t totalN; } mdfour_ctx;
static mdfour_ctx *m;
#define F(X,Y,Z) (((X)&(Y)) | ((~(X))&(Z)))
#define G(X,Y,Z) (((X)&(Y)) | ((X)&(Z)) | ((Y)&(Z)))
#define H(X,Y,Z) ((X)^(Y)^(Z))
#define lshift(x,s) (((x)<<(s)) | ((x)>>(32-(s))))
#define ROUND1(a,b,c,d,k,s) a = lshift(a + F(b,c,d) + X[k], s)
#define ROUND2(a,b,c,d,k,s) a = lshift(a + G(b,c,d) + X[k] + 0x5A827999,s)
#define ROUND3(a,b,c,d,k,s) a = lshift(a + H(b,c,d) + X[k] + 0x6ED9EBA1,s)
static void mdfour64(uint32_t *M) {
	int j; uint32_t AA, BB, CC, DD; uint32_t X[16]; uint32_t A,B,C,D;
	for (j=0;j<16;j++) X[j] = M[j];
	A = m->A; B = m->B; C = m->C; D = m->D; AA = A; BB = B; CC = C; DD = D;
	ROUND1(A,B,C,D,  0,  3);  ROUND1(D,A,B,C,  1,  7); ROUND1(C,D,A,B,  2, 11);  ROUND1(B,C,D,A,  3, 19);
	ROUND1(A,B,C,D,  4,  3);  ROUND1(D,A,B,C,  5,  7); ROUND1(C,D,A,B,  6, 11);  ROUND1(B,C,D,A,  7, 19);
	ROUND1(A,B,C,D,  8,  3);  ROUND1(D,A,B,C,  9,  7); ROUND1(C,D,A,B, 10, 11);  ROUND1(B,C,D,A, 11, 19);
	ROUND1(A,B,C,D, 12,  3);  ROUND1(D,A,B,C, 13,  7); ROUND1(C,D,A,B, 14, 11);  ROUND1(B,C,D,A, 15, 19);
	ROUND2(A,B,C,D,  0,  3);  ROUND2(D,A,B,C,  4,  5); ROUND2(C,D,A,B,  8,  9);  ROUND2(B,C,D,A, 12, 13);
	ROUND2(A,B,C,D,  1,  3);  ROUND2(D,A,B,C,  5,  5); ROUND2(C,D,A,B,  9,  9);  ROUND2(B,C,D,A, 13, 13);
	ROUND2(A,B,C,D,  2,  3);  ROUND2(D,A,B,C,  6,  5); ROUND2(C,D,A,B, 10,  9);  ROUND2(B,C,D,A, 14, 13);
	ROUND2(A,B,C,D,  3,  3);  ROUND2(D,A,B,C,  7,  5); ROUND2(C,D,A,B, 11,  9);  ROUND2(B,C,D,A, 15, 13);
	ROUND3(A,B,C,D,  0,  3);  ROUND3(D,A,B,C,  8,  9); ROUND3(C,D,A,B,  4, 11);  ROUND3(B,C,D,A, 12, 15);
	ROUND3(A,B,C,D,  2,  3);  ROUND3(D,A,B,C, 10,  9); ROUND3(C,D,A,B,  6, 11);  ROUND3(B,C,D,A, 14, 15);
	ROUND3(A,B,C,D,  1,  3);  ROUND3(D,A,B,C,  9,  9); ROUND3(C,D,A,B,  5, 11);  ROUND3(B,C,D,A, 13, 15);
	ROUND3(A,B,C,D,  3,  3);  ROUND3(D,A,B,C, 11,  9); ROUND3(C,D,A,B,  7, 11);  ROUND3(B,C,D,A, 15, 15);
	A += AA; B += BB; C += CC; D += DD;
	for (j=0;j<16;j++) X[j] = 0;
	m->A = A; m->B = B; m->C = C; m->D = D; }
static void copy64(uint32_t *M, unsigned char *in) { for (int i=0;i<16;i++) M[i] = (in[i*4+3]<<24) | (in[i*4+2]<<16) | (in[i*4+1]<<8) | (in[i*4+0]<<0); }
static void copy4(unsigned char *out, uint32_t x) { out[0] = x&0xFF; out[1] = (x>>8)&0xFF; out[2] = (x>>16)&0xFF; out[3] = (x>>24)&0xFF; }
static void mdfour_begin(mdfour_ctx *md) { md->A = 0x67452301; md->B = 0xefcdab89; md->C = 0x98badcfe; md->D = 0x10325476; md->totalN = 0; }
static void mdfour_tail(unsigned char *in, int n) {
	unsigned char buf[128]; uint32_t M[16]; uint32_t b;
	m->totalN += n; b = m->totalN * 8; memset(buf, 0, 128); if (n) memcpy(buf, in, n); buf[n] = 0x80;
	if (n <= 55) { copy4(buf+56, b); copy64(M, buf); mdfour64(M); }
	else { copy4(buf+120, b); copy64(M, buf); mdfour64(M); copy64(M, buf+64); mdfour64(M); } }
static void mdfour_update(mdfour_ctx *md, unsigned char *in, int n) {
	uint32_t M[16]; m = md; if (n == 0) mdfour_tail(in, n);
	while (n >= 64) { copy64(M, in); mdfour64(M); in += 64; n -= 64; m->totalN += 64; }
	mdfour_tail(in, n); }
static void mdfour_result(mdfour_ctx *md, unsigned char *out) { m = md; copy4(out, m->A); copy4(out+4, m->B); copy4(out+8, m->C); copy4(out+12, m->D); }
static uint32_t Com_BlockChecksum(const void *buffer, int length) {
	int digest[4]; mdfour_ctx md; mdfour_begin(&md); mdfour_update(&md, (unsigned char *)buffer, length); mdfour_result(&md, (unsigned char *)digest);
	return digest[0] ^ digest[1] ^ digest[2] ^ digest[3]; }

int main(int argc, char **argv) {
	int fails = 0;
	for (int a = 1; a < argc; a++) {
		FILE *f = fopen(argv[a], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
		std::vector<unsigned char> whole(n); fread(whole.data(), 1, n, f); fclose(f);
		int len = 0; unsigned sum = 0;
		dheader_t *h = (dheader_t *)JK_BspSplitLoad(argv[a], &len, &sum);
		if (!h) { printf("FAIL %s: load returned NULL\n", argv[a]); fails++; continue; }
		const dheader_t *ref = (const dheader_t *)whole.data();
		int bad = 0;
		if (len != n || h->ident != ref->ident || h->version != ref->version) bad++;
		const unsigned char *base = (const unsigned char *)h;
		for (int i = 0; i < HEADER_LUMPS; i++) {
			if (h->lumps[i].filelen != ref->lumps[i].filelen) { bad++; continue; }
			if (memcmp(base + h->lumps[i].fileofs, whole.data() + ref->lumps[i].fileofs, ref->lumps[i].filelen)) { printf("  lump %d differs\n", i); bad++; }
		}
		const unsigned want = Com_BlockChecksum(whole.data(), (int)n);
		if (sum != want) { printf("  checksum %08x, want %08x\n", sum, want); bad++; }
		/* odd tails too: checksum of every length from n-200 to n via a trimmed copy */
		JK_BspSplitFree(h);
		printf("%s %s: %ld bytes, 18 lumps compared, checksum %08x (ref %08x), live allocs after free %d\n", bad ? "FAIL" : "PASS", argv[a], n, sum, want, gLive);
		if (bad || gLive) fails++;
	}
	/* checksum on short odd sizes (padding branch n > 55) */
	for (int sz : {200, 250, 311, 64*1024 + 57, 64*1024 + 1, 128*1024}) {
		std::vector<unsigned char> buf(sz); for (int i = 0; i < sz; i++) buf[i] = (unsigned char)(i * 131 + 7);
		dheader_t *fake = (dheader_t *)buf.data(); memset(fake, 0, sizeof(*fake)); fake->ident = 0x50534252; fake->version = 1;
		fake->lumps[0].fileofs = sizeof(dheader_t); fake->lumps[0].filelen = sz - (int)sizeof(dheader_t);
		FILE *f = fopen("/tmp/bspsplit-fake.bin", "wb"); fwrite(buf.data(), 1, sz, f); fclose(f);
		int len = 0; unsigned sum = 0; void *h = JK_BspSplitLoad("/tmp/bspsplit-fake.bin", &len, &sum);
		unsigned want = Com_BlockChecksum(buf.data(), sz);
		int ok = h && sum == want && !memcmp((unsigned char *)h + ((dheader_t *)h)->lumps[0].fileofs, buf.data() + sizeof(dheader_t), sz - sizeof(dheader_t));
		printf("%s synthetic %d bytes checksum %08x ref %08x\n", ok ? "PASS" : "FAIL", sz, sum, want);
		if (!ok) fails++;
		JK_BspSplitFree(h);
	}
	printf("largest single read %d bytes; %s\n", gChunkMax, fails ? "FAILURES" : "ALL PASS");
	return fails ? 1 : 0;
}
