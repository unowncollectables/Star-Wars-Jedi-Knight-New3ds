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
	for (int i = 0; i < count && ok; i++)
	{
		u32 done = 0;
		rc = FSFILE_Write(h, &done, offsets[i], parts[i], sizes[i], 0);
		ok = R_SUCCEEDED(rc) && done == sizes[i];
	}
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

void JK_SdDelete(const char *path)
{
	if (!JK_SdArch()) return;
	FSUSER_DeleteFile(jkSdArch, fsMakePath(PATH_ASCII, path));
}

} /* extern "C" */
