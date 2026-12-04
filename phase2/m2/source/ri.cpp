/* ri.cpp — refimport_t implementation for the M2 harness. See ri.h. */
#include <3ds.h>

#include "ri.h"
#include "harness_log.h"
#include "pk3fs.h"

#include "jka_gl.h"
#include "jka_gl_platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <malloc.h>
#include <sys/stat.h>

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

/* ================================================================== */
/* logging / error                                                    */
/* ================================================================== */

static void LogRiText(const char *text) {
  /* ri.Printf text usually ends in \n already; log line-by-line so the
   * SD log stays one-entry-per-line like the rest of the house logs. */
  char buf[1024];
  while (*text) {
    size_t n = 0;
    while (text[n] && text[n] != '\n' && n < sizeof(buf) - 1) n++;
    memcpy(buf, text, n);
    buf[n] = 0;
    if (n) HLog("RE %s", buf);
    text += n;
    if (*text == '\n') text++;
  }
}

static void RiPrintf(int printLevel, const char *fmt, ...) {
  (void)printLevel;
  char buf[2048];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  LogRiText(buf);
}

jmp_buf g_riJump;
bool g_riJumpArmed = false;

/* Renderer fatal: log, then jump back to main's recovery point. */
static void RiDie(const char *buf) {
  if (g_riJumpArmed) longjmp(g_riJump, 1);
  HLog("RI-DIE (no recovery point armed): %s", buf);
  abort();
}

static void RiError(int errorLevel, const char *fmt, ...) {
  char buf[2048];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  HLog("RI-ERROR level=%d: %s", errorLevel, buf);
  RiDie(buf);
}

/* Com_Printf / Com_Error are provided by the renderer's own
 * tr_subs.cpp (they forward to ri.Printf / ri.Error above). */

static int RiMilliseconds(void) { return (int)(osGetTime() & 0x7fffffff); }

/* ================================================================== */
/* memory (ri.Malloc / Z_Free with per-tag accounting)                */
/* ================================================================== */

struct AllocInfo { int tag; int size; };
static std::unordered_map<void *, AllocInfo> g_allocs;
static std::map<int, long long> g_tagLive;
static long long g_liveTotal = 0;

long long M2_MemLiveTotal(void) { return g_liveTotal; }

static void *RiMalloc(int iSize, memtag_t eTag, qboolean zeroIt, int iAlign) {
  if (iSize <= 0) iSize = 1;
  size_t align = iAlign > 0 ? (size_t)iAlign : 8;
  if (align < sizeof(void *)) align = sizeof(void *);
  void *p = memalign(align, (size_t)iSize);
  if (!p) {
    HLog("RI-MALLOC FAILED size=%d tag=%d align=%d (live=%lld)", iSize, (int)eTag, iAlign, g_liveTotal);
    RiDie("ri.Malloc out of memory");
  }
  if (zeroIt) memset(p, 0, (size_t)iSize);
  AllocInfo info;
  info.tag = (int)eTag;
  info.size = iSize;
  g_allocs[p] = info;
  g_tagLive[info.tag] += iSize;
  g_liveTotal += iSize;
  return p;
}

static int RiZFree(void *memory) {
  if (!memory) return 0;
  std::unordered_map<void *, AllocInfo>::iterator it = g_allocs.find(memory);
  if (it == g_allocs.end()) {
    /* Not one of ours (or a double free): free() is still the right
     * backing call; account it as unknown and say so once in a while. */
    free(memory);
    return 0;
  }
  int size = it->second.size;
  g_tagLive[it->second.tag] -= size;
  g_liveTotal -= size;
  g_allocs.erase(it);
  free(memory);
  return size;
}

static int RiZMemSize(memtag_t eTag) {
  std::map<int, long long>::const_iterator it = g_tagLive.find((int)eTag);
  return it == g_tagLive.end() ? 0 : (int)it->second;
}

static void RiZMorphTag(void *pvBuffer, memtag_t eDesiredTag) {
  std::unordered_map<void *, AllocInfo>::iterator it = g_allocs.find(pvBuffer);
  if (it == g_allocs.end()) return;
  g_tagLive[it->second.tag] -= it->second.size;
  it->second.tag = (int)eDesiredTag;
  g_tagLive[it->second.tag] += it->second.size;
}

static void RiHunkClearToMark(void) {
  static bool logged = false;
  if (!logged) {
    logged = true;
    HLog("RI Hunk_ClearToMark: no-op (heap-backed allocator)");
  }
}

/* ================================================================== */
/* cvars                                                              */
/* ================================================================== */

static std::map<std::string, cvar_t *> g_cvars;

static cvar_t *CvarCreate(const char *name, const char *value, int flags) {
  cvar_t *cv = (cvar_t *)calloc(1, sizeof(cvar_t));
  cv->name = strdup(name);
  cv->string = strdup(value ? value : "");
  cv->resetString = strdup(value ? value : "");
  cv->latchedString = NULL;
  cv->flags = flags;
  cv->modified = qtrue;
  cv->modificationCount = 1;
  cv->value = (float)atof(cv->string);
  cv->integer = atoi(cv->string);
  g_cvars[name] = cv;
  return cv;
}

static void CvarSetString(cvar_t *cv, const char *value) {
  if (!value) value = cv->resetString;
  free(cv->string);
  cv->string = strdup(value);
  cv->value = (float)atof(value);
  cv->integer = atoi(value);
  cv->modified = qtrue;
  cv->modificationCount++;
}

static cvar_t *RiCvarGet(const char *var_name, const char *value, int flags) {
  std::map<std::string, cvar_t *>::iterator it = g_cvars.find(var_name);
  if (it != g_cvars.end()) return it->second;
  return CvarCreate(var_name, value, flags);
}

static void RiCvarSet(const char *var_name, const char *value) {
  cvar_t *cv = RiCvarGet(var_name, value ? value : "", 0);
  CvarSetString(cv, value);
}

static void RiCvarSetValue(const char *name, float value) {
  char buf[64];
  if (value == (float)(int)value) snprintf(buf, sizeof(buf), "%i", (int)value);
  else snprintf(buf, sizeof(buf), "%f", value);
  RiCvarSet(name, buf);
}

static void RiCvarCheckRange(cvar_t *cv, float minVal, float maxVal, qboolean shouldBeIntegral) {
  if (!cv) return;
  float v = cv->value;
  if (shouldBeIntegral) v = (float)(int)v;
  if (v < minVal) v = minVal;
  if (v > maxVal) v = maxVal;
  if (v != cv->value) RiCvarSetValue(cv->name, v);
}

static void RiCvarVariableStringBuffer(const char *var_name, char *buffer, int bufsize) {
  std::map<std::string, cvar_t *>::iterator it = g_cvars.find(var_name);
  const char *s = it == g_cvars.end() ? "" : it->second->string;
  if (bufsize > 0) {
    strncpy(buffer, s, (size_t)bufsize - 1);
    buffer[bufsize - 1] = 0;
  }
}

static char *RiCvarVariableString(const char *var_name) {
  std::map<std::string, cvar_t *>::iterator it = g_cvars.find(var_name);
  return it == g_cvars.end() ? (char *)"" : it->second->string;
}

static float RiCvarVariableValue(const char *var_name) {
  std::map<std::string, cvar_t *>::iterator it = g_cvars.find(var_name);
  return it == g_cvars.end() ? 0.0f : it->second->value;
}

static int RiCvarVariableIntegerValue(const char *var_name) {
  std::map<std::string, cvar_t *>::iterator it = g_cvars.find(var_name);
  return it == g_cvars.end() ? 0 : it->second->integer;
}

void M2_PreseedCvar(const char *name, const char *value) {
  cvar_t *cv = RiCvarGet(name, value, 0);
  CvarSetString(cv, value);
  HLog("CVAR preseed %s = %s", name, value);
}

void M2_SetCvar(const char *name, const char *value) { RiCvarSet(name, value); }

/* ================================================================== */
/* console commands                                                   */
/* ================================================================== */

static std::map<std::string, xcommand_t> g_cmds;
static char s_cmdText[1024];
static char *s_argv[32];
static int s_argc = 0;

static void CmdTokenize(const char *text) {
  s_argc = 0;
  strncpy(s_cmdText, text ? text : "", sizeof(s_cmdText) - 1);
  s_cmdText[sizeof(s_cmdText) - 1] = 0;
  char *p = s_cmdText;
  while (*p && s_argc < 32) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == ';') p++;
    if (!*p) break;
    if (*p == '"') {
      s_argv[s_argc++] = ++p;
      while (*p && *p != '"') p++;
      if (*p) *p++ = 0;
    } else {
      s_argv[s_argc++] = p;
      while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != ';') p++;
      if (*p) *p++ = 0;
    }
  }
}

static void RiCmdExecuteString(const char *text) {
  CmdTokenize(text);
  if (s_argc == 0) return;
  std::map<std::string, xcommand_t>::iterator it = g_cmds.find(s_argv[0]);
  if (it != g_cmds.end()) {
    it->second();
    return;
  }
  std::map<std::string, cvar_t *>::iterator cv = g_cvars.find(s_argv[0]);
  if (cv != g_cvars.end()) {
    if (s_argc > 1) CvarSetString(cv->second, s_argv[1]);
    else HLog("RE %s = \"%s\"", cv->second->name, cv->second->string);
    return;
  }
  HLog("RE Cmd_ExecuteString: unknown \"%s\"", s_argv[0]);
}

static int RiCmdArgc(void) { return s_argc; }
static char *RiCmdArgv(int arg) { return (arg >= 0 && arg < s_argc) ? s_argv[arg] : (char *)""; }
static void RiCmdArgsBuffer(char *buffer, int bufferLength) {
  /* reconstruct the raw args string (everything after argv[0]) */
  buffer[0] = 0;
  if (s_argc < 2) return;
  size_t used = 0;
  for (int i = 1; i < s_argc; i++) {
    size_t l = strlen(s_argv[i]);
    if (used + l + 2 >= (size_t)bufferLength) break;
    if (i > 1) buffer[used++] = ' ';
    memcpy(buffer + used, s_argv[i], l);
    used += l;
    buffer[used] = 0;
  }
}
static void RiCmdAddCommand(const char *cmd_name, xcommand_t function) { g_cmds[cmd_name] = function; }
static void RiCmdRemoveCommand(const char *cmd_name) { g_cmds.erase(cmd_name); }

/* ================================================================== */
/* filesystem (pk3fs-backed)                                          */
/* ================================================================== */

static long RiFSReadFile(const char *qpath, void **buffer) {
  void *buf = NULL;
  int len = pk3fs::ReadFile(qpath, &buf);
  if (len < 0) {
    *buffer = NULL;
    return -1;
  }
  *buffer = buf;
  return len;
}

static void RiFSFreeFile(void *buffer) { pk3fs::Free(buffer); }

struct OpenFile {
  bool used;
  bool write;
  unsigned char *data;
  int len;
  int pos;
  FILE *fp;
};
static OpenFile g_files[32];

static int AllocHandle(void) {
  for (int i = 1; i < 32; i++) if (!g_files[i].used) return i;
  return 0;
}

static long RiFSFOpenFileRead(const char *qpath, fileHandle_t *file, qboolean uniqueFILE) {
  (void)uniqueFILE;
  void *buf = NULL;
  int len = pk3fs::ReadFile(qpath, &buf);
  if (len < 0) {
    if (file) *file = 0;
    return -1;
  }
  int h = AllocHandle();
  if (!h) {
    pk3fs::Free(buf);
    if (file) *file = 0;
    return -1;
  }
  g_files[h].used = true;
  g_files[h].write = false;
  g_files[h].data = (unsigned char *)buf;
  g_files[h].len = len;
  g_files[h].pos = 0;
  g_files[h].fp = NULL;
  if (file) *file = h;
  return len;
}

static int RiFSRead(void *buffer, int len, fileHandle_t f) {
  if (f <= 0 || f >= 32 || !g_files[f].used || g_files[f].write) return 0;
  OpenFile &of = g_files[f];
  int avail = of.len - of.pos;
  if (len > avail) len = avail;
  if (len > 0) memcpy(buffer, of.data + of.pos, (size_t)len);
  of.pos += len;
  return len;
}

/* Write-side files land under sdmc:/jka/ so screenshots/config writes
 * from the renderer have somewhere real (and visible) to go. */
static std::string WritePathFor(const char *qpath) {
  std::string p = "sdmc:/jka/";
  const char *q = qpath ? qpath : "";
  while (*q == '/' || *q == '\\') q++;
  for (; *q; q++) p += (*q == '\\') ? '/' : *q;
  return p;
}

static fileHandle_t RiFSFOpenFileWrite(const char *qpath, qboolean safe) {
  (void)safe;
  std::string path = WritePathFor(qpath);
  FILE *fp = fopen(path.c_str(), "wb");
  if (!fp) {
    HLog("RI FS_FOpenFileWrite failed: %s", path.c_str());
    return 0;
  }
  int h = AllocHandle();
  if (!h) { fclose(fp); return 0; }
  g_files[h].used = true;
  g_files[h].write = true;
  g_files[h].data = NULL;
  g_files[h].len = 0;
  g_files[h].pos = 0;
  g_files[h].fp = fp;
  return h;
}

static int RiFSFOpenFileByMode(const char *qpath, fileHandle_t *f, fsMode_t mode) {
  if (mode == FS_READ) {
    long len = RiFSFOpenFileRead(qpath, f, qfalse);
    return len < 0 ? 0 : (int)len;
  }
  fileHandle_t h = RiFSFOpenFileWrite(qpath, qfalse);
  if (f) *f = h;
  return h ? 1 : 0;
}

static int RiFSWrite(const void *buffer, int len, fileHandle_t f) {
  if (f <= 0 || f >= 32 || !g_files[f].used || !g_files[f].write || !g_files[f].fp) return 0;
  return (int)fwrite(buffer, 1, (size_t)len, g_files[f].fp);
}

static void RiFSFCloseFile(fileHandle_t f) {
  if (f <= 0 || f >= 32 || !g_files[f].used) return;
  if (g_files[f].write) {
    if (g_files[f].fp) fclose(g_files[f].fp);
  } else {
    pk3fs::Free(g_files[f].data);
  }
  g_files[f].used = false;
  g_files[f].data = NULL;
  g_files[f].fp = NULL;
}

static void RiFSWriteFile(const char *qpath, const void *buffer, int size) {
  std::string path = WritePathFor(qpath);
  FILE *fp = fopen(path.c_str(), "wb");
  if (!fp) {
    HLog("RI FS_WriteFile failed: %s", path.c_str());
    return;
  }
  fwrite(buffer, 1, (size_t)size, fp);
  fclose(fp);
}

static qboolean RiFSFileExists(const char *file) { return pk3fs::Exists(file) ? qtrue : qfalse; }
static int RiFSFileIsInPAK(const char *filename) { return pk3fs::Exists(filename) ? 1 : 0; }

static char **RiFSListFiles(const char *directory, const char *extension, int *numfiles) {
  std::vector<std::string> names = pk3fs::ListFiles(directory, extension);
  *numfiles = (int)names.size();
  if (names.empty()) return NULL;
  char **list = (char **)malloc(sizeof(char *) * (names.size() + 1));
  for (size_t i = 0; i < names.size(); i++) list[i] = strdup(names[i].c_str());
  list[names.size()] = NULL;
  return list;
}

static void RiFSFreeFileList(char **fileList) {
  if (!fileList) return;
  for (int i = 0; fileList[i]; i++) free(fileList[i]);
  free(fileList);
}

/* ================================================================== */
/* collision / PVS                                                    */
/* ================================================================== */

static const unsigned char *g_vis = NULL;
static int g_visClusters = 0;
static int g_visClusterBytes = 0;
static unsigned char g_novis[8192];

void M2_SetVisData(const unsigned char *vis, int numClusters, int clusterBytes) {
  g_vis = vis;
  g_visClusters = numClusters;
  g_visClusterBytes = clusterBytes;
  memset(g_novis, 0xff, sizeof(g_novis));
  HLog("RI CM vis data set: %d clusters x %d bytes", numClusters, clusterBytes);
}

static byte *RiCMClusterPVS(int cluster) {
  if (!g_vis || cluster < 0 || cluster >= g_visClusters) return (byte *)g_novis;
  return (byte *)g_vis + cluster * g_visClusterBytes;
}

static int RiCMPointContents(const vec3_t p, clipHandle_t model) {
  (void)p; (void)model;
  return 0;
}

static qboolean RiCMCullWorldBox(const cplane_t *frustrum, const vec3pair_t bounds) {
  (void)frustrum; (void)bounds;
  return qfalse; /* never cull: conservative and correct */
}

static void RiCMDrawDebugSurface(void (*drawPoly)(int color, int numPoints, float *points)) {
  (void)drawPoly;
}

/* ================================================================== */
/* engine-only services: honest stubs                                 */
/* ================================================================== */

static qboolean RiLowPhysicalMemory(void) { return qfalse; }
static const char *RiSEGetString(const char *reference) { return reference; }
static void RiSRestartMusic(void) { HLog("RI S_RestartMusic: no-op (no audio in M2 harness)"); }
static qboolean RiSNDRegisterAudioLevelLoadEnd(qboolean bDeleteEverythingNotUsedThisLevel) {
  (void)bDeleteEverythingNotUsedThisLevel;
  return qtrue;
}
static e_status RiCINRunCinematic(int handle) { (void)handle; return FMV_EOF; }
static int RiCINPlayCinematic(const char *arg0, int xpos, int ypos, int width, int height, int bits, const char *psAudioFile) {
  (void)arg0; (void)xpos; (void)ypos; (void)width; (void)height; (void)bits; (void)psAudioFile;
  HLog("RI CIN_PlayCinematic: no cinematics in M2 harness");
  return -1;
}
static void RiCINUploadCinematic(int handle) { (void)handle; }
static CMiniHeap *RiGetG2VertSpaceServer(void) {
  HLog("RI GetG2VertSpaceServer: NULL (no server Ghoul2 heap in M2 harness)");
  return NULL;
}
static bool RiPDStore(const char *name, const void *data, size_t size) {
  (void)name; (void)data; (void)size;
  return false;
}
static const void *RiPDLoad(const char *name, size_t *size) {
  (void)name;
  if (size) *size = 0;
  return NULL;
}
static void RiSVTrace(trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end,
                      const int passEntityNum, const int contentmask, const EG2_Collision eG2TraceType, const int useLod) {
  (void)start; (void)mins; (void)maxs; (void)end; (void)passEntityNum; (void)contentmask; (void)eG2TraceType; (void)useLod;
  memset(results, 0, sizeof(*results));
  results->fraction = 1.0f;
}
static int RiSVPointContents(const vec3_t p, clipHandle_t model) { (void)p; (void)model; return 0; }
static qboolean RiCMDeleteCachedMap(qboolean bGuaranteedOkToDelete) { (void)bGuaranteedOkToDelete; return qtrue; }
static qboolean RiCLIsRunningInGameCinematic(void) { return qfalse; }
static void *RiCachedMapDiskImage(void) { return NULL; }
static char *RiCachedMapDiskImageStr(void) { return NULL; }
static qboolean s_usingCached = qfalse;
static qboolean s_alreadyLoading = qfalse;
static qboolean *RiUsingCachedMapDataRightNow(void) { return &s_usingCached; }
static qboolean *RiAlreadyDoingLoad(void) { return &s_alreadyLoading; }
static int s_frameTimeMs = 0;
static int *RiComFrameTime(void) { return &s_frameTimeMs; }
void M2_SetFrameTime(int ms) { s_frameTimeMs = ms; }

/* ================================================================== */
/* window / GL seam                                                   */
/* ================================================================== */

static bool s_frameBegun = false;
static int s_presentCount = 0;

void M2_MarkFrameBegun(void) { s_frameBegun = true; }

static window_t RiWINInit(const windowDesc_t *desc, glconfig_t *glConfig) {
  /* The GL layer itself is initialised by the harness (jkaGL_PlatformInit)
   * before BeginRegistration; here we only report the configuration the
   * layer provides: 400x240 top screen, RGBA8 + depth24/stencil8. */
  glConfig->vidWidth = 400;
  glConfig->vidHeight = 240;
  glConfig->colorBits = 32;
  glConfig->depthBits = 24;
  glConfig->stencilBits = 8;
  glConfig->displayFrequency = 60;
  glConfig->isFullscreen = qtrue;
  glConfig->stereoEnabled = qfalse;
  glConfig->deviceSupportsGamma = qfalse;
  glConfig->textureCompression = TC_NONE;
  glConfig->textureEnvAddAvailable = qfalse; /* GLimp_InitExtensions sets it from our extension string */
  glConfig->textureFilterAnisotropicAvailable = qfalse;
  glConfig->clampToEdgeAvailable = qfalse;    /* GLimp_InitExtensions sets it */
  glConfig->maxTextureSize = 0;               /* renderer queries GL itself */
  glConfig->maxActiveTextures = 0;
  window_t win;
  win.handle = NULL;
  win.api = desc ? desc->api : GRAPHICS_API_OPENGL;
  HLog("RI WIN_Init: 400x240 color32 depth24 stencil8 (jkaGL layer)");
  return win;
}

static void RiWINPresent(window_t *window) {
  (void)window;
  if (!s_frameBegun) {
    /* The renderer presents the splash during R_Init, outside the
     * harness's per-frame begin: give it its own frame pair. */
    jkaGL_PlatformBeginFrame();
  }
  jkaGL_PlatformPresent(0);
  s_frameBegun = false;
  s_presentCount++;
}

void M2_PresentIfNeeded(void) {
  if (s_frameBegun) RiWINPresent(NULL);
}

static void RiWINSetGamma(glconfig_t *glConfig, byte red[256], byte green[256], byte blue[256]) {
  (void)glConfig; (void)red; (void)green; (void)blue;
  static bool logged = false;
  if (!logged) { logged = true; HLog("RI WIN_SetGamma: no-op (no hw gamma on this target)"); }
}

static void RiWINShutdown(void) { HLog("RI WIN_Shutdown: layer shutdown is owned by the harness"); }

static void *RiGLGetProcAddress(const char *name) {
  struct ProcEntry { const char *name; void *fn; };
  static const ProcEntry procs[] = {
    {"glActiveTextureARB", (void *)jkaGLActiveTextureARB},
    {"glClientActiveTextureARB", (void *)jkaGLClientActiveTextureARB},
    {"glMultiTexCoord2fARB", (void *)jkaGLMultiTexCoord2fARB},
    {"glStencilOpSeparate", (void *)jkaGLStencilOpSeparate},
    {"glLockArraysEXT", (void *)jkaGLLockArraysEXT},
    {"glUnlockArraysEXT", (void *)jkaGLUnlockArraysEXT},
  };
  for (size_t i = 0; i < sizeof(procs) / sizeof(procs[0]); i++) {
    if (strcmp(name, procs[i].name) == 0) return procs[i].fn;
  }
  return NULL;
}

static qboolean RiGLExtensionSupported(const char *extension) {
  /* Exactly what the layer advertises (jkaGLGetString GL_EXTENSIONS),
   * token-matched. Everything else — NV combiners, ARB programs,
   * S3TC, texture rectangle — is honestly absent, and tr_init's
   * stock logic takes its no-extension paths. Build 13 adds
   * GL_EXT_compiled_vertex_array deliberately (m3-ghoul2-flush-
   * audit.md §5): GetProcAddress already resolves glLockArraysEXT /
   * glUnlockArraysEXT to the layer's bookkeeping stubs, and the
   * layer's DrawElements path is fully implemented — advertising it
   * flips R_DrawElements to one DrawElements per stage instead of
   * the per-triangle strip path (~7-8k submits/frame on Ghoul2). */
  static const char *supported[] = {
    "GL_ARB_multitexture",
    "GL_EXT_texture_env_add",
    "GL_EXT_compiled_vertex_array",
  };
  for (size_t i = 0; i < sizeof(supported) / sizeof(supported[0]); i++) {
    if (strcmp(extension, supported[i]) == 0) return qtrue;
  }
  return qfalse;
}

/* ================================================================== */

void M2_FillRefImport(refimport_t *ri) {
  memset(ri, 0, sizeof(*ri));

  ri->Printf = RiPrintf;
  ri->Error = RiError;
  ri->Milliseconds = RiMilliseconds;

  ri->Hunk_ClearToMark = RiHunkClearToMark;
  ri->Malloc = RiMalloc;
  ri->Z_Free = RiZFree;
  ri->Z_MemSize = RiZMemSize;
  ri->Z_MorphMallocTag = RiZMorphTag;

  ri->Cmd_ExecuteString = RiCmdExecuteString;
  ri->Cmd_Argc = RiCmdArgc;
  ri->Cmd_Argv = RiCmdArgv;
  ri->Cmd_ArgsBuffer = RiCmdArgsBuffer;
  ri->Cmd_AddCommand = RiCmdAddCommand;
  ri->Cmd_RemoveCommand = RiCmdRemoveCommand;
  ri->Cvar_Set = RiCvarSet;
  ri->Cvar_Get = RiCvarGet;
  ri->Cvar_SetValue = RiCvarSetValue;
  ri->Cvar_CheckRange = RiCvarCheckRange;
  ri->Cvar_VariableStringBuffer = RiCvarVariableStringBuffer;
  ri->Cvar_VariableString = RiCvarVariableString;
  ri->Cvar_VariableValue = RiCvarVariableValue;
  ri->Cvar_VariableIntegerValue = RiCvarVariableIntegerValue;

  ri->LowPhysicalMemory = RiLowPhysicalMemory;
  ri->SE_GetString = RiSEGetString;

  ri->FS_FreeFile = RiFSFreeFile;
  ri->FS_FreeFileList = RiFSFreeFileList;
  ri->FS_Read = RiFSRead;
  ri->FS_ReadFile = RiFSReadFile;
  ri->FS_FCloseFile = RiFSFCloseFile;
  ri->FS_FOpenFileRead = RiFSFOpenFileRead;
  ri->FS_FOpenFileWrite = RiFSFOpenFileWrite;
  ri->FS_FOpenFileByMode = RiFSFOpenFileByMode;
  ri->FS_FileExists = RiFSFileExists;
  ri->FS_FileIsInPAK = RiFSFileIsInPAK;
  ri->FS_ListFiles = RiFSListFiles;
  ri->FS_Write = RiFSWrite;
  ri->FS_WriteFile = RiFSWriteFile;

  ri->CM_DrawDebugSurface = RiCMDrawDebugSurface;
  ri->CM_CullWorldBox = RiCMCullWorldBox;
  ri->CM_ClusterPVS = RiCMClusterPVS;
  ri->CM_PointContents = RiCMPointContents;
  ri->S_RestartMusic = RiSRestartMusic;
  ri->SND_RegisterAudio_LevelLoadEnd = RiSNDRegisterAudioLevelLoadEnd;

  ri->CIN_RunCinematic = RiCINRunCinematic;
  ri->CIN_PlayCinematic = RiCINPlayCinematic;
  ri->CIN_UploadCinematic = RiCINUploadCinematic;

  ri->WIN_Init = RiWINInit;
  ri->WIN_SetGamma = RiWINSetGamma;
  ri->WIN_Present = RiWINPresent;
  ri->WIN_Shutdown = RiWINShutdown;

  ri->GL_GetProcAddress = RiGLGetProcAddress;
  ri->GL_ExtensionSupported = RiGLExtensionSupported;

  ri->GetG2VertSpaceServer = RiGetG2VertSpaceServer;
  ri->PD_Store = RiPDStore;
  ri->PD_Load = RiPDLoad;

  ri->SV_Trace = RiSVTrace;
  ri->saved_game = NULL;
  ri->SV_PointContents = RiSVPointContents;
  ri->CM_DeleteCachedMap = RiCMDeleteCachedMap;
  ri->CL_IsRunningInGameCinematic = RiCLIsRunningInGameCinematic;
  ri->gpvCachedMapDiskImage = RiCachedMapDiskImage;
  ri->gsCachedMapDiskImage = RiCachedMapDiskImageStr;
  ri->gbUsingCachedMapDataRightNow = RiUsingCachedMapDataRightNow;
  ri->gbAlreadyDoingLoad = RiAlreadyDoingLoad;
  ri->com_frameTime = RiComFrameTime;
}
