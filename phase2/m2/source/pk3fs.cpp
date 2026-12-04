/* pk3fs implementation — see pk3fs.h. Zip parsing is done from the
 * central directory (fast, exact); data reads go through the local
 * header. Inflate via the portlibs zlib. */
#include "pk3fs.h"
#include "harness_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>

#include <string>
#include <unordered_map>
#include <algorithm>

namespace {

struct Entry {
  int pak;
  unsigned int localOfs;
  unsigned short method;
  unsigned int compSize;
  unsigned int uncompSize;
};

FILE *g_paks[4] = {NULL, NULL, NULL, NULL};
int g_numPaks = 0;
std::unordered_map<std::string, Entry> g_index;

std::string NormPath(const char *p) {
  std::string s;
  if (!p) return s;
  if (p[0] == '/' || p[0] == '\\') p++;
  for (; *p; p++) {
    char c = *p;
    if (c == '\\') c = '/';
    s += (char)tolower((unsigned char)c);
  }
  return s;
}

unsigned short Rd16(const unsigned char *p) { return (unsigned short)(p[0] | (p[1] << 8)); }
unsigned int Rd32(const unsigned char *p) {
  return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

bool LoadPak(const char *path, int pakIdx) {
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  fseeko(f, 0, SEEK_END);
  off_t fsize = ftello(f);
  if (fsize < 22) { fclose(f); return false; }

  /* find the End Of Central Directory record */
  const off_t tailLen = fsize < 65557 ? fsize : 65557;
  unsigned char *tail = (unsigned char *)malloc((size_t)tailLen);
  fseeko(f, fsize - tailLen, SEEK_SET);
  if (fread(tail, 1, (size_t)tailLen, f) != (size_t)tailLen) { free(tail); fclose(f); return false; }
  long eocd = -1;
  for (long i = tailLen - 22; i >= 0; i--) {
    if (tail[i] == 'P' && tail[i + 1] == 'K' && tail[i + 2] == 5 && tail[i + 3] == 6) { eocd = i; break; }
  }
  if (eocd < 0) { free(tail); fclose(f); return false; }
  unsigned int cdCount = Rd16(tail + eocd + 10);
  unsigned int cdSize = Rd32(tail + eocd + 12);
  unsigned int cdOfs = Rd32(tail + eocd + 16);
  free(tail);

  unsigned char *cd = (unsigned char *)malloc(cdSize);
  fseeko(f, (off_t)cdOfs, SEEK_SET);
  if (fread(cd, 1, cdSize, f) != cdSize) { free(cd); fclose(f); return false; }

  unsigned int added = 0;
  size_t pos = 0;
  for (unsigned int i = 0; i < cdCount && pos + 46 <= cdSize; i++) {
    if (!(cd[pos] == 'P' && cd[pos + 1] == 'K' && cd[pos + 2] == 1 && cd[pos + 3] == 2)) break;
    Entry e;
    e.pak = pakIdx;
    e.method = Rd16(cd + pos + 10);
    e.compSize = Rd32(cd + pos + 20);
    e.uncompSize = Rd32(cd + pos + 24);
    unsigned int nameLen = Rd16(cd + pos + 28);
    unsigned int extraLen = Rd16(cd + pos + 30);
    unsigned int commentLen = Rd16(cd + pos + 32);
    e.localOfs = Rd32(cd + pos + 42);
    std::string name((const char *)cd + pos + 46, nameLen);
    pos += 46 + nameLen + extraLen + commentLen;
    if (!name.empty() && name[name.size() - 1] == '/') continue; /* directory entry */
    g_index[NormPath(name.c_str())] = e; /* later paks overwrite: patch precedence */
    added++;
  }
  free(cd);
  g_paks[pakIdx] = f;
  g_numPaks++;
  HLog("PK3FS %s: %u files indexed", path, added);
  return true;
}

const Entry *Find(const char *qpath) {
  std::string key = NormPath(qpath);
  std::unordered_map<std::string, Entry>::const_iterator it = g_index.find(key);
  if (it == g_index.end()) return NULL;
  return &it->second;
}

} /* namespace */

namespace pk3fs {

bool Init(const char *baseDir) {
  char path[512];
  bool any = false;
  for (int i = 0; i < 4; i++) {
    snprintf(path, sizeof(path), "%s/assets%d.pk3", baseDir, i);
    if (LoadPak(path, i)) any = true;
    else HLog("PK3FS %s: not opened (absent or unreadable)", path);
  }
  HLog("PK3FS total: %d paks, %d unique files", g_numPaks, (int)g_index.size());
  return any;
}

int ReadFile(const char *qpath, void **out) {
  *out = NULL;
  const Entry *e = Find(qpath);
  if (!e) return -1;
  FILE *f = g_paks[e->pak];
  if (!f) return -1;

  unsigned char lh[30];
  fseeko(f, (off_t)e->localOfs, SEEK_SET);
  if (fread(lh, 1, 30, f) != 30) return -1;
  if (!(lh[0] == 'P' && lh[1] == 'K' && lh[2] == 3 && lh[3] == 4)) return -1;
  unsigned int dataOfs = e->localOfs + 30 + Rd16(lh + 26) + Rd16(lh + 28);

  unsigned char *buf = (unsigned char *)malloc((size_t)e->uncompSize + 1);
  if (!buf) return -1;

  if (e->method == 0) {
    fseeko(f, (off_t)dataOfs, SEEK_SET);
    if (e->uncompSize && fread(buf, 1, e->uncompSize, f) != e->uncompSize) { free(buf); return -1; }
  } else if (e->method == 8) {
    unsigned char *comp = (unsigned char *)malloc(e->compSize ? e->compSize : 1);
    if (!comp) { free(buf); return -1; }
    fseeko(f, (off_t)dataOfs, SEEK_SET);
    if (e->compSize && fread(comp, 1, e->compSize, f) != e->compSize) { free(comp); free(buf); return -1; }
    z_stream zs;
    memset(&zs, 0, sizeof(zs));
    zs.next_in = comp;
    zs.avail_in = e->compSize;
    zs.next_out = buf;
    zs.avail_out = e->uncompSize;
    int zr = inflateInit2(&zs, -MAX_WBITS);
    if (zr == Z_OK) {
      zr = inflate(&zs, Z_FINISH);
      inflateEnd(&zs);
    }
    free(comp);
    if (zr != Z_STREAM_END && zr != Z_OK) { free(buf); return -1; }
    if (zs.total_out != e->uncompSize) { free(buf); return -1; }
  } else {
    free(buf);
    return -1;
  }
  buf[e->uncompSize] = 0;
  *out = buf;
  return (int)e->uncompSize;
}

void Free(void *p) { free(p); }

bool Exists(const char *qpath) { return Find(qpath) != NULL; }

std::vector<std::string> ListFiles(const char *directory, const char *extension) {
  std::vector<std::string> out;
  std::string dir = NormPath(directory ? directory : "");
  if (!dir.empty() && dir[dir.size() - 1] != '/') dir += '/';
  std::string ext;
  if (extension) {
    ext = extension;
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    for (size_t i = 0; i < ext.size(); i++) ext[i] = (char)tolower((unsigned char)ext[i]);
  }
  for (std::unordered_map<std::string, Entry>::const_iterator it = g_index.begin(); it != g_index.end(); ++it) {
    const std::string &path = it->first;
    if (!dir.empty() && path.compare(0, dir.size(), dir) != 0) continue;
    std::string rest = path.substr(dir.size());
    if (rest.find('/') != std::string::npos) continue; /* direct children only */
    if (!ext.empty()) {
      if (rest.size() <= ext.size() + 1) continue;
      if (rest.compare(rest.size() - ext.size(), ext.size(), ext) != 0) continue;
      if (rest[rest.size() - ext.size() - 1] != '.') continue;
    }
    out.push_back(rest);
  }
  std::sort(out.begin(), out.end());
  return out;
}

int NumFiles() { return (int)g_index.size(); }
int NumPaks() { return g_numPaks; }

} /* namespace pk3fs */
