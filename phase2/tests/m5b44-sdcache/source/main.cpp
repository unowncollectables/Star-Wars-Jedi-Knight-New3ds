/* M5B44 SD cache smoke test (Azahar). Exercises m4/source/jk_sdfile.cpp
 * with the exact write/read/seal protocol of rd-vanilla/tr_image.cpp's
 * texture cache, under the game's 178 MB memory mode and heap sizes.
 * Writes PASS/FAIL lines to sdmc:/jka/m5b44-sdtest.log through stdio
 * (as the game's own log does) while the cache uses the FS service. */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>

u32 __ctru_heap_size = 96u * 1024 * 1024;
u32 __ctru_linear_heap_size = 48u * 1024 * 1024;

extern "C" {
void JK_SdMkdir(const char *path);
int  JK_SdWriteParts(const char *path, const void *const *parts, const unsigned *sizes,
                     const unsigned *offsets, int count);
int  JK_SdOpenRead(const char *path, unsigned *handleOut);
int  JK_SdRead(unsigned handle, unsigned offset, void *dst, unsigned size);
void JK_SdClose(unsigned handle);
void JK_SdDelete(const char *path);
}

/* Same layout as tr_image.cpp (60-byte rec, 116-byte header). */
typedef struct { unsigned gpuFmt; int w, h, srcW, srcH, bpp;
  int etc, etcAlpha, fmt565, fmtRgba4, fmt5551, packed16, mipmapped, ladderHalf; unsigned bytes; } Rec;
typedef struct { unsigned magic, version, keyHash; int mipmap, allowPicmip, allowTC, picmip;
  int internalFormat, uploadW, uploadH; int nameLen; Rec rec; } Hdr;
typedef char hdrSize[(sizeof(Hdr) == 104) ? 1 : -1];

#define MAGIC 0x43544B4Au
#define VERSION 2

static FILE *lg;
static int fails = 0, passes = 0;
static void L(const char *fmt, ...)
{
	va_list ap; char b[512];
	va_start(ap, fmt); vsnprintf(b, sizeof(b), fmt, ap); va_end(ap);
	printf("%s\n", b);
	if (lg) { fprintf(lg, "%s\n", b); fflush(lg); }
}
static void CHECK(int ok, const char *what) { if (ok) passes++; else fails++; L("%s %s", ok ? "PASS" : "FAIL", what); }

static int tcWrite(const char *path, const char *name, unsigned keyHash, const void *bytes, unsigned n, int ver)
{
	Hdr h; memset(&h, 0, sizeof(h));
	h.magic = MAGIC; h.version = ver; h.keyHash = keyHash; h.nameLen = strlen(name);
	h.rec.w = 256; h.rec.h = 256; h.rec.bytes = n;
	Hdr uns = h; uns.magic = 0;
	const unsigned magic = h.magic;
	const void *parts[4] = { &uns, name, bytes, &magic };
	const unsigned sizes[4] = { (unsigned)sizeof(uns), (unsigned)h.nameLen, n, 4u };
	const unsigned offs[4] = { 0u, (unsigned)sizeof(uns), (unsigned)sizeof(uns) + h.nameLen, 0u };
	return JK_SdWriteParts(path, parts, sizes, offs, 4);
}

/* Returns 1 good, 0 missing, -1 bad (deleted, as the game does). */
static int tcRead(const char *path, const char *name, unsigned keyHash, void *out, unsigned n)
{
	unsigned fh;
	if (!JK_SdOpenRead(path, &fh)) return 0;
	Hdr h; char nb[96];
	int ok = JK_SdRead(fh, 0, &h, sizeof(h)) && h.magic == MAGIC && h.version == VERSION
	      && h.keyHash == keyHash && h.nameLen == (int)strlen(name) && h.rec.bytes == n
	      && JK_SdRead(fh, sizeof(h), nb, h.nameLen) && !memcmp(nb, name, h.nameLen)
	      && JK_SdRead(fh, sizeof(h) + h.nameLen, out, n);
	JK_SdClose(fh);
	if (!ok) { JK_SdDelete(path); return -1; }
	return 1;
}

static u64 ms(u64 t) { return t / 268111u; }

int main(void)
{
	gfxInitDefault();
	consoleInit(GFX_TOP, NULL);
	mkdir("sdmc:/jka", 0777);
	lg = fopen("sdmc:/jka/m5b44-sdtest.log", "w");
	L("M5B44 SDTEST start heap main=%u MiB linear=%u MiB linearfree=%u appused=%u appsize=%u",
	  (unsigned)(__ctru_heap_size >> 20), (unsigned)(__ctru_linear_heap_size >> 20), (unsigned)linearSpaceFree(),
	  (unsigned)osGetMemRegionUsed(MEMREGION_APPLICATION), (unsigned)osGetMemRegionSize(MEMREGION_APPLICATION));
	CHECK(osGetMemRegionSize(MEMREGION_APPLICATION) >= 178u * 1024 * 1024 - 4096, "178 MB memory mode");
	CHECK(linearSpaceFree() > 47u * 1024 * 1024, "linear heap is 48 MiB");
	void *bigMain = malloc(90u * 1024 * 1024);
	CHECK(bigMain != NULL, "90 MiB main-heap allocation");
	free(bigMain);

	/* Clean slate, then write into a missing directory (must fail,
	 * as the game's first write does), make dirs, retry. */
	JK_SdDelete("/jka/sdtest/t/ab/0000abcd.jtc");
	const unsigned sizes[] = { 4096, 32768, 131072, 524288, 1048576 };
	unsigned char *src = (unsigned char*)linearAlloc(1048576);
	unsigned char *srcMain = (unsigned char*)malloc(1048576);
	unsigned char *dst = (unsigned char*)malloc(1048576);
	for (unsigned i = 0; i < 1048576; i++) { src[i] = (unsigned char)(i * 7 + (i >> 9)); srcMain[i] = (unsigned char)(i * 13 + 5); }

	CHECK(!tcWrite("/jka/sdtest/t/ab/0000abcd.jtc", "gfx/menus/x.tga", 0xabcd, src, 4096, VERSION), "write into missing folder fails (game then makes folders)");
	JK_SdMkdir("/jka"); JK_SdMkdir("/jka/sdtest"); JK_SdMkdir("/jka/sdtest/t"); JK_SdMkdir("/jka/sdtest/t/ab");
	JK_SdMkdir("/jka/sdtest/t/ab");	/* existing folder: harmless */
	CHECK(tcWrite("/jka/sdtest/t/ab/0000abcd.jtc", "gfx/menus/x.tga", 0xabcd, src, 4096, VERSION), "write after making folders");

	for (int s = 0; s < 5; s++)
	{
		char path[96], name[64], what[128];
		snprintf(path, sizeof(path), "/jka/sdtest/t/ab/%08x.jtc", 0x1000 + s);
		snprintf(name, sizeof(name), "textures/test/size%u.jpg", sizes[s]);
		const unsigned char *from = (s & 1) ? srcMain : src;
		u64 t0 = svcGetSystemTick();
		int w = tcWrite(path, name, 0x1000 + s, from, sizes[s], VERSION);
		u64 t1 = svcGetSystemTick();
		memset(dst, 0xEE, sizes[s]);
		int r = tcRead(path, name, 0x1000 + s, dst, sizes[s]);
		u64 t2 = svcGetSystemTick();
		snprintf(what, sizeof(what), "%u bytes from %s heap: write=%d read=%d same=%d (write %llu ms, read %llu ms)",
		         sizes[s], (s & 1) ? "main" : "linear", w, r, !memcmp(dst, from, sizes[s]), ms(t1 - t0), ms(t2 - t1));
		CHECK(w == 1 && r == 1 && !memcmp(dst, from, sizes[s]), what);
	}

	/* Power-off in the middle: header (magic 0) and some bytes, no seal. */
	{
		Hdr h; memset(&h, 0, sizeof(h)); h.version = VERSION; h.keyHash = 0x2000; h.nameLen = 5; h.rec.bytes = 65536;
		const void *parts[2] = { &h, "a.tga" };
		const unsigned sz[2] = { sizeof(h), 5 };
		const unsigned of[2] = { 0, sizeof(h) };
		JK_SdWriteParts("/jka/sdtest/t/ab/00002000.jtc", parts, sz, of, 2);
		CHECK(tcRead("/jka/sdtest/t/ab/00002000.jtc", "a.tga", 0x2000, dst, 65536) == -1, "unsealed (cut short) file is rejected");
		unsigned fh;
		int still = JK_SdOpenRead("/jka/sdtest/t/ab/00002000.jtc", &fh);
		if (still) JK_SdClose(fh);
		CHECK(!still, "rejected file was deleted");
		CHECK(tcWrite("/jka/sdtest/t/ab/00002000.jtc", "a.tga", 0x2000, src, 65536, VERSION)
		      && tcRead("/jka/sdtest/t/ab/00002000.jtc", "a.tga", 0x2000, dst, 65536) == 1, "rebuilt after rejection");
	}
	/* An M5B43 (version 1) file is rejected and rebuilt. */
	CHECK(tcWrite("/jka/sdtest/t/ab/00003000.jtc", "old.tga", 0x3000, src, 8192, 1)
	      && tcRead("/jka/sdtest/t/ab/00003000.jtc", "old.tga", 0x3000, dst, 8192) == -1, "old-version file is rejected");
	CHECK(tcRead("/jka/sdtest/t/ab/00009999.jtc", "none.tga", 0x9999, dst, 16) == 0, "missing file is a plain miss");

	/* Handle leak check: the game opens a file per texture, thousands per load. */
	{
		int ok = 1;
		for (int i = 0; i < 3000 && ok; i++)
		{
			ok = tcRead("/jka/sdtest/t/ab/00001002.jtc", "textures/test/size131072.jpg", 0x1002, dst, 131072) == 1;
			if (i % 2 == 0) ok = ok && tcRead("/jka/sdtest/t/ab/00009999.jtc", "none.tga", 0x9999, dst, 16) == 0;
		}
		CHECK(ok, "3000 reads + 1500 misses, no handle leak");
	}
	/* 400 distinct files, like a first level load. */
	{
		int ok = 1; u64 t0 = svcGetSystemTick(); unsigned total = 0;
		for (int i = 0; i < 400 && ok; i++)
		{
			char d[64], p[96], n[64];
			unsigned hsh = 0x9E3779B1u * (i + 1);
			snprintf(d, sizeof(d), "/jka/sdtest/t/%02x", hsh >> 24);
			snprintf(p, sizeof(p), "%s/%08x.jtc", d, hsh);
			snprintf(n, sizeof(n), "textures/bulk/t%03d.jpg", i);
			unsigned n0 = sizes[i % 4];
			if (!tcWrite(p, n, hsh, src, n0, VERSION)) { JK_SdMkdir(d); ok = tcWrite(p, n, hsh, src, n0, VERSION); }
			ok = ok && tcRead(p, n, hsh, dst, n0) == 1 && !memcmp(dst, src, n0);
			total += n0;
		}
		char what[96]; snprintf(what, sizeof(what), "400 files (%u KB) written and read back in %llu ms", total >> 10, ms(svcGetSystemTick() - t0));
		CHECK(ok, what);
	}
	/* stdio on the same card still works after all of it. */
	{
		FILE *f = fopen("sdmc:/jka/sdtest/stdio.txt", "w");
		int ok = f && fputs("ok", f) >= 0; if (f) fclose(f);
		CHECK(ok, "stdio on the SD card still works alongside");
	}
	L("M5B44 SDTEST done passes=%d fails=%d", passes, fails);
	if (lg) fclose(lg);
	while (aptMainLoop())
	{
		hidScanInput();
		if (hidKeysDown() & KEY_START) break;
		gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
	}
	gfxExit();
	return 0;
}
