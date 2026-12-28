/* JK M5B44 SDFILE: whole-file SD card I/O for the texture cache.
 *
 * M5B43 wrote its cache through stdio. On this platform a stdio FILE
 * on the SD card gets a 1 KiB buffer (the archive device reports no
 * block size), and newlib hands large fwrite/fread calls to the device
 * one buffer-size piece at a time, so a 512 KiB texture became 512
 * separate SD writes. Nate's M5B43 log: a 512x512 menu texture took
 * ~12 s to save, the menu load stretched from ~1 min to over 4 with
 * the screen parked on 72%, and the run was ended there.
 *
 * These helpers talk to the FS service directly: one open, one write
 * per part, one close. Nothing here flushes per write (no FS_WRITE_FLUSH);
 * the close commits the file. Paths are archive paths ("/jka/...",
 * no "sdmc:" prefix). Client thread only. */
#include <3ds.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <stdint.h>

extern "C" {

static FS_Archive jkSdArch = 0;
static int jkSdArchState = 0; /* 0 = not tried, 1 = open, -1 = failed */

static int JK_SdArch(void)
{
	if (jkSdArchState == 0)
	{
		Result rc = FSUSER_OpenArchive(&jkSdArch, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""));
		jkSdArchState = R_SUCCEEDED(rc) ? 1 : -1;
	}
	return jkSdArchState == 1;
}

/* Creates one directory; an existing directory is not an error. */
void JK_SdMkdir(const char *path)
{
	if (!JK_SdArch()) return;
	FSUSER_CreateDirectory(jkSdArch, fsMakePath(PATH_ASCII, path), 0);
}

/* Writes `count` parts at the given offsets into `path` (created if
 * missing). Returns 1 when every byte was written and the file closed. */
int JK_SdWriteParts(const char *path, const void *const *parts, const unsigned *sizes,
                    const unsigned *offsets, int count)
{
	if (!JK_SdArch()) return 0;
	Handle h = 0;
	Result rc = FSUSER_OpenFile(&h, jkSdArch, fsMakePath(PATH_ASCII, path),
	                            FS_OPEN_WRITE | FS_OPEN_CREATE, 0);
	if (R_FAILED(rc)) return 0;
	int ok = 1;
	/* JK M5B61 SDBATCH: each FSFILE_Write is one SD request, and requests
	 * cost far more than their bytes (M5B60's first texture pack save on
	 * the console: 1,292 writes, 25.7 MB in 41 s, 0.62 MB/s, while the
	 * 128 KB probe writes 1.4-2.8 MB/s). Parts that follow each other in
	 * the file go out together through a 512 KB buffer; if there is no
	 * memory for it, each part is written on its own as before. */
	const unsigned kBatch = 512 * 1024;
	/* M5B64 SNDALIGN: the batch is 64-byte aligned, and a big part whose
	 * memory or file offset is not 4-byte aligned goes through it in
	 * 512 KB pieces instead of straight from its own memory */
	unsigned char *batch = (count > 1) ? (unsigned char *)memalign(64, kBatch) : NULL;
	unsigned bLen = 0, bOfs = 0;
	for (int i = 0; i < count && ok; i++)
	{
		if (batch && sizes[i] < kBatch)
		{
			if (bLen && (offsets[i] != bOfs + bLen || bLen + sizes[i] > kBatch))
			{
				u32 done = 0;
				rc = FSFILE_Write(h, &done, bOfs, batch, bLen, 0);
				ok = R_SUCCEEDED(rc) && done == bLen;
				bLen = 0;
				if (!ok) break;
			}
			if (!bLen) bOfs = offsets[i];
			memcpy(batch + bLen, parts[i], sizes[i]);
			bLen += sizes[i];
			continue;
		}
		if (batch && bLen)
		{
			u32 done = 0;
			rc = FSFILE_Write(h, &done, bOfs, batch, bLen, 0);
			ok = R_SUCCEEDED(rc) && done == bLen;
			bLen = 0;
			if (!ok) break;
		}
		if (batch && ((((unsigned)(uintptr_t)parts[i]) | offsets[i]) & 3u))
		{
			for (unsigned o = 0; o < sizes[i] && ok; o += kBatch)
			{
				const unsigned len = (sizes[i] - o < kBatch) ? sizes[i] - o : kBatch;
				memcpy(batch, (const unsigned char *)parts[i] + o, len);
				u32 done = 0;
				rc = FSFILE_Write(h, &done, offsets[i] + o, batch, len, 0);
				ok = R_SUCCEEDED(rc) && done == len;
			}
			continue;
		}
		u32 done = 0;
		rc = FSFILE_Write(h, &done, offsets[i], parts[i], sizes[i], 0);
		ok = R_SUCCEEDED(rc) && done == sizes[i];
	}
	if (ok && batch && bLen)
	{
		u32 done = 0;
		rc = FSFILE_Write(h, &done, bOfs, batch, bLen, 0);
		ok = R_SUCCEEDED(rc) && done == bLen;
	}
	free(batch);
	if (R_FAILED(FSFILE_Close(h))) ok = 0;
	return ok;
}

/* Opens `path` for reading; returns 1 and the handle, or 0 (no file). */
int JK_SdOpenRead(const char *path, unsigned *handleOut)
{
	if (!JK_SdArch()) return 0;
	Handle h = 0;
	Result rc = FSUSER_OpenFile(&h, jkSdArch, fsMakePath(PATH_ASCII, path), FS_OPEN_READ, 0);
	if (R_FAILED(rc)) return 0;
	*handleOut = (unsigned)h;
	return 1;
}

/* Reads exactly `size` bytes at `offset`; returns 1 on a full read. */
int JK_SdRead(unsigned handle, unsigned offset, void *dst, unsigned size)
{
	u32 done = 0;
	Result rc = FSFILE_Read((Handle)handle, &done, offset, dst, size);
	return R_SUCCEEDED(rc) && done == size;
}

void JK_SdClose(unsigned handle)
{
	FSFILE_Close((Handle)handle);
}

/* M5B59 TEXPACK: a file's size; 1 when it exists */
int JK_SdSize(const char *path, unsigned *sizeOut)
{
	if (!JK_SdArch()) return 0;
	Handle h = 0;
	if (R_FAILED(FSUSER_OpenFile(&h, jkSdArch, fsMakePath(PATH_ASCII, path), FS_OPEN_READ, 0))) return 0;
	u64 sz = 0;
	Result rc = FSFILE_GetSize(h, &sz);
	FSFILE_Close(h);
	if (R_FAILED(rc) || sz > 0xFFFFFFFFull) return 0;
	*sizeOut = (unsigned)sz;
	return 1;
}

/* M5B59 TEXPACK: renames `from` over `to` (removing `to` first) */
int JK_SdReplace(const char *from, const char *to)
{
	if (!JK_SdArch()) return 0;
	FSUSER_DeleteFile(jkSdArch, fsMakePath(PATH_ASCII, to));
	return R_SUCCEEDED(FSUSER_RenameFile(jkSdArch, fsMakePath(PATH_ASCII, from), jkSdArch, fsMakePath(PATH_ASCII, to)));
}

void JK_SdDelete(const char *path)
{
	if (!JK_SdArch()) return;
	FSUSER_DeleteFile(jkSdArch, fsMakePath(PATH_ASCII, path));
}

} /* extern "C" */

/* M5B45 SDPROBE: one 128 KB write and read at boot, timed, so the log
 * shows this SD card's real speed through the FS service (M5B44's cache
 * saves ran at ~55 KB/s on Nate's console). Costs ~2 s on a card that
 * slow, a few ms on a normal one. */
extern "C" void HLog(const char *fmt, ...);
extern "C" void JK_SdSpeedProbe(void)
{
	const unsigned n = 128u * 1024u;
	unsigned char *buf = (unsigned char *)malloc(n);
	if (!buf || !JK_SdArch()) { free(buf); HLog("M5B45 SDPROBE skipped (no buffer or no SD archive)"); return; }
	for (unsigned i = 0; i < n; i++) buf[i] = (unsigned char)(i * 31u + 7u);
	JK_SdMkdir("/jka");
	const char *path = "/jka/sdprobe.bin";
	JK_SdDelete(path);
	const void *parts[1] = { buf };
	const unsigned sizes[1] = { n };
	const unsigned offs[1] = { 0 };
	u64 t0 = svcGetSystemTick();
	int w = JK_SdWriteParts(path, parts, sizes, offs, 1);
	u64 t1 = svcGetSystemTick();
	memset(buf, 0, n);
	unsigned h = 0; int r = 0;
	if (w && JK_SdOpenRead(path, &h)) { r = JK_SdRead(h, 0, buf, n); JK_SdClose(h); }
	u64 t2 = svcGetSystemTick();
	int same = 1;
	for (unsigned i = 0; i < n && same; i++) same = buf[i] == (unsigned char)(i * 31u + 7u);
	JK_SdDelete(path);
	const unsigned wms = (unsigned)((t1 - t0) / 268111u), rms = (unsigned)((t2 - t1) / 268111u);
	HLog("M5B45 SDPROBE LOADPROF write 128 KB ok=%d in %u ms (%u KB/s), read ok=%d same=%d in %u ms (%u KB/s)",
	     w, wms, wms ? 128000u / wms : 0u, r, same, rms, rms ? 128000u / rms : 0u);
	free(buf);
}
