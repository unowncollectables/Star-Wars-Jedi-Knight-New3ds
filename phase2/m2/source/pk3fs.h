/*
 * pk3fs — read-only virtual filesystem over the retail Jedi Academy
 * .pk3 archives in sdmc:/jka/base/ (assets0..3.pk3).
 *
 * This is the host-side filesystem the M2 harness hands to rd-vanilla
 * through refimport_t (FS_ReadFile / FS_ListFiles / ...). It is NOT
 * engine code: in the retail/OpenJK engine this role belongs to
 * qcommon/files.cpp. The BSP/shader/image loaders that consume it are
 * the engine's own, unmodified.
 *
 * Semantics mirrored from Q3's files.cpp where the renderer depends on
 * them:
 *  - paths are case-insensitive, backslashes become slashes;
 *  - later archives override earlier ones (assets3 > assets2 >
 *    assets1 > assets0 — the patch-pak convention);
 *  - ReadFile returns the file length and a malloc'd buffer of
 *    length+1 bytes with a NUL at [length] (freed via pk3fs::Free,
 *    which is what the harness's FS_FreeFile calls);
 *  - entries may be stored (method 0) or deflated (method 8, zlib).
 */
#pragma once

#include <string>
#include <vector>

namespace pk3fs {

/* Scan assets0..3.pk3 in baseDir (e.g. "sdmc:/jka/base") and build the
 * file index. Logs per-pak and total counts through the harness log.
 * Returns false if no archive could be opened. */
bool Init(const char *baseDir);

/* Length of the file, or -1 if absent. On success *out receives a
 * malloc'd buffer (length+1 bytes, [*out][length] == 0). */
int ReadFile(const char *qpath, void **out);

void Free(void *p);

bool Exists(const char *qpath);

/* Base names (with extension, without directory) of the files stored
 * directly under `directory` whose names end in `extension`
 * (extension may be given with or without the leading dot; "" or NULL
 * matches everything). Sorted alphabetically. */
std::vector<std::string> ListFiles(const char *directory, const char *extension);

int NumFiles();
int NumPaks();

} /* namespace pk3fs */
