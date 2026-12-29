/* M4 platform3ds — sys core (scope seam M1), filesystem OS layer
 * (M3), console backend (M6), net syscall stubs (M10), static-link
 * dispatch for the three DLL seams (M2).
 *
 * Replaces shared/sys/sys_main.cpp + sys_unix.cpp + con_*.cpp.
 * Upstream code that stays: sys_event.cpp (event queue) and
 * con_log.cpp (console log buffer), compiled unmodified.
 *
 * Conventions: every unimplemented capability is a LOGGED stub that
 * fails closed — never a silent no-op where the client would misread
 * state (scope §3, M4-1 stub rules). */
#include <3ds.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "sys/sys_public.h"
#include "sys/con_local.h"
#include <ctype.h>

#include "../source/harness_log.h"
#include "m4_platform.h"

/* ------------------------------------------------------------------ */
/* Recovery state (m4_platform.h)                                      */
/* ------------------------------------------------------------------ */
volatile bool	g_m4ExitRequested = false;
volatile bool	g_m4ExitParked = false; /* M4-4 class 44: set only on aptMainLoop() false */
jmp_buf			g_m4Recovery;
volatile bool	g_m4RecoveryArmed = false;
volatile int	g_m4ExitKind = M4_EXIT_NONE;
char			g_m4ExitMessage[1024] = {0};

static void M4_LongExit(int kind, const char *msg) {
	if (msg) {
		strncpy(g_m4ExitMessage, msg, sizeof(g_m4ExitMessage) - 1);
		g_m4ExitMessage[sizeof(g_m4ExitMessage) - 1] = 0;
	}
	g_m4ExitKind = kind;
	if (g_m4RecoveryArmed) {
		g_m4RecoveryArmed = false;
		longjmp(g_m4Recovery, 1);
	}
	/* No recovery armed: upstream Sys_Error/Sys_Quit end the process.
	 * On target the honest equivalent outside a client run is abort —
	 * but log first, always. */
	HLog("M4 FATAL: long-exit with no recovery armed (kind=%d): %s", kind, msg ? msg : "");
	abort();
}

/* ------------------------------------------------------------------ */
/* Console backend (M6) + Sys_Print with the LOADSTAGE watcher         */
/* ------------------------------------------------------------------ */
void ConsoleLogAppend(const char *string); /* con_log.cpp, C++ linkage */

void CON_Init(void) {
	HLog("CON_Init: console backend = SD log only; bottom screen = one status line (M5 quiet screens)");
}
void CON_Shutdown(void) {}
char *CON_Input(void) { return NULL; } /* no tty input on target */
void CON_Print(const char *msg) {
	/* Sys_Print is the real sink; CON_Print is called by nothing on
	 * the boot path once Sys_Print routes directly. QUIET SCREENS
	 * (M5 rung 1): it no longer fputs to stdout either — the bottom
	 * screen is a status line, not a console mirror. The text still
	 * reaches the SD log through Sys_Print/HLog. */
	(void)msg;
}

/* LOADSTAGE watcher: the engine's own Com_Printf lines mark the boot
 * stages (scope §3 M4-1). Fires each stage at most once, monotonic. */
static int s_stageFired = 0;
static void StageWatch(const char *msg) {
	struct Stage { const char *needle; int pct; const char *label; };
	static const Stage stages[] = {
		{ "FS_Startup",						40, "FS census (real FS_InitFilesystem running)" },
		{ "Initializing Renderer",			72, "renderer init (CL_InitRef -> rd-vanilla on GL layer)" },
		{ "Sound Initialization",			88, "sound init (M5B19: NDSP backend, s_initsound 1)" },
		{ "Common Initialization Complete",	88, "common initialization complete" },
	};
	for (size_t i = 0; i < sizeof(stages) / sizeof(stages[0]); i++) {
		if ((s_stageFired & (1 << i)) == 0 && strstr(msg, stages[i].needle)) {
			s_stageFired |= (1 << i);
			M4_LoadStage(stages[i].pct, stages[i].label);
		}
	}
}

void Sys_Print(const char *msg) {
	/* Com_Printf output: SD log (flush-per-line happens inside HLog
	 * per call; engine messages may carry embedded newlines — HLog
	 * adds its own, cosmetic only) + console log buffer + watcher. */
	if (!msg) return;
	ConsoleLogAppend(msg);
	StageWatch(msg);
	/* HLog wants a single line; strip the trailing newline run. */
	char buf[1024];
	strncpy(buf, msg, sizeof(buf) - 1);
	buf[sizeof(buf) - 1] = 0;
	size_t n = strlen(buf);
	while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
	if (n) HLog("ENG %s", buf);
}

char *Sys_ConsoleInput(void) { return NULL; }

/* ------------------------------------------------------------------ */
/* Error / quit (noreturn, upstream semantics)                         */
/* ------------------------------------------------------------------ */
void Sys_Error(const char *error, ...) {
	char buf[1024];
	va_list ap;
	va_start(ap, error);
	vsnprintf(buf, sizeof(buf), error, ap);
	va_end(ap);
	HLog("SYS-ERROR: %s", buf);
	M4_LongExit(M4_EXIT_SYSERROR, buf);
	abort(); /* unreachable */
}

void Sys_Quit(void) {
	HLog("Sys_Quit: client requested quit");
	M4_LongExit(M4_EXIT_QUIT, "Sys_Quit");
	abort(); /* unreachable */
}

void Sys_SetErrorText(const char *text) {
	HLog("STUB Sys_SetErrorText (logged): %s", text ? text : "(null)");
}

/* ------------------------------------------------------------------ */
/* Init / CPU                                                          */
/* ------------------------------------------------------------------ */
/* The com_* window/fps cvars live in sys_main.cpp upstream
 * (declared extern in sys_public.h); the platform owns them here. */
cvar_t *com_minimized;
cvar_t *com_unfocused;
cvar_t *com_maxfps;
cvar_t *com_maxfpsMinimized;
cvar_t *com_maxfpsUnfocused;

void IN_Restart(void); /* sys_3ds_input.cpp */

void Sys_Init(void) {
	/* Mirrors upstream sys_main.cpp Sys_Init (cvar surface), with
	 * the platform line logged. com_maxfps default 125 as upstream. */
	bool isN3DS = false;
	APT_CheckNew3DS(&isN3DS);
	HLog("Sys_Init: platform=3ds new3ds=%d cpu=ARM11 MPCore (RSF 804MHz, L2 on)", isN3DS ? 1 : 0);
	Cmd_AddCommand("in_restart", IN_Restart);
	Cvar_Get("arch", OS_STRING " " ARCH_STRING, CVAR_ROM);
	Cvar_Get("username", Sys_GetCurrentUser(), CVAR_ROM);
	com_unfocused = Cvar_Get("com_unfocused", "0", CVAR_ROM);
	com_minimized = Cvar_Get("com_minimized", "0", CVAR_ROM);
	com_maxfps = Cvar_Get("com_maxfps", "125", CVAR_ARCHIVE);
	com_maxfpsUnfocused = Cvar_Get("com_maxfpsUnfocused", "0", CVAR_ARCHIVE_ND);
	com_maxfpsMinimized = Cvar_Get("com_maxfpsMinimized", "50", CVAR_ARCHIVE_ND);
	Com_Printf("Sys_Init: 3DS platform layer (M4 platform3ds)\n");
}

void Sys_SetProcessorAffinity(void) {
	/* Upstream unix: no-op-shaped. The RSF already pins the process;
	 * affinity is not ours to change mid-run. Logged once. */
	static bool logged = false;
	if (!logged) { logged = true; HLog("STUB Sys_SetProcessorAffinity: no-op (RSF AffinityMask governs)"); }
}

qboolean Sys_LowPhysicalMemory(void) { return qfalse; }

/* ------------------------------------------------------------------ */
/* Time                                                                */
/* ------------------------------------------------------------------ */
static u64 s_timeBase = 0;
int Sys_Milliseconds(bool baseTime) {
	if (!s_timeBase) s_timeBase = osGetTime();
	u64 now = osGetTime();
	if (baseTime) return (int)now; /* upstream returns raw base once at startup */
	return (int)(now - s_timeBase);
}
int Sys_Milliseconds2(void) { return Sys_Milliseconds(false); }

void Sys_Sleep(int msec) {
	/* Worker thread only; plain svcSleepThread, never an apt pump
	 * (scope §1.4h). msec<=0 is the busy-wait tail: yield briefly. */
	if (msec <= 0) { svcSleepThread(100000ULL); return; } /* 0.1 ms */
	svcSleepThread((u64)msec * 1000000ULL);
}

bool Sys_RandomBytes(byte *string, int len) {
	/* No TRNG binding in the harness RSF set; seed material only
	 * feeds netchan/port entropy in SP. Honest mix of tick + time;
	 * logged once so nobody mistakes this for crypto-grade. */
	static bool logged = false;
	if (!logged) { logged = true; HLog("STUB Sys_RandomBytes: tick/time-mixed (not crypto-grade; SP entropy only)"); }
	u64 t = svcGetSystemTick() ^ osGetTime();
	for (int i = 0; i < len; i++) {
		t = t * 6364136223846793005ULL + 1442695040888963407ULL;
		string[i] = (byte)(t >> 33);
	}
	return true;
}

char *Sys_GetCurrentUser(void) {
	static char user[] = "3ds";
	return user;
}

char *Sys_GetClipboardData(void) {
	/* Upstream returns a Z_Malloc'd buffer the caller frees. No
	 * clipboard exists on target: return an empty heap string so the
	 * caller's ownership assumption still holds. Logged once. */
	static bool logged = false;
	if (!logged) { logged = true; HLog("STUB Sys_GetClipboardData: empty string (no clipboard on target)"); }
	char *p = (char *)malloc(1);
	if (p) p[0] = 0;
	return p;
}

/* ------------------------------------------------------------------ */
/* Paths (M3): the baked command line sets fs_basepath/fs_homepath   */
/* to sdmc:/jka; these defaults agree with it so even a cvar reset   */
/* lands in the same place.                                            */
/* ------------------------------------------------------------------ */
static char s_binaryPath[MAX_OSPATH] = "sdmc:/jka";
static char s_installPath[MAX_OSPATH] = "sdmc:/jka";

void Sys_SetBinaryPath(const char *path) {
	strncpy(s_binaryPath, path, sizeof(s_binaryPath) - 1);
	s_binaryPath[sizeof(s_binaryPath) - 1] = 0;
}
char *Sys_BinaryPath(void) { return s_binaryPath; }
void Sys_SetDefaultInstallPath(const char *path) {
	strncpy(s_installPath, path, sizeof(s_installPath) - 1);
	s_installPath[sizeof(s_installPath) - 1] = 0;
}
char *Sys_DefaultInstallPath(void) { return s_installPath; }
char *Sys_DefaultHomePath(void) {
	static char home[] = "sdmc:/jka";
	return home;
}
char *Sys_DefaultAppPath(void) { return Sys_DefaultInstallPath(); }
char *Sys_Cwd(void) {
	static char cwd[] = "sdmc:/jka";
	return cwd;
}

const char *Sys_Basename(const char *path) {
	const char *slash = strrchr(path, '/');
	const char *bslash = strrchr(path, '\\');
	if (bslash > slash) slash = bslash;
	return slash ? slash + 1 : path;
}

const char *Sys_Dirname(const char *path) {
	static char dir[MAX_OSPATH];
	strncpy(dir, path, sizeof(dir) - 1);
	dir[sizeof(dir) - 1] = 0;
	char *slash = strrchr(dir, '/');
	char *bslash = strrchr(dir, '\\');
	if (bslash > slash) slash = bslash;
	if (slash) *slash = 0; else dir[0] = 0;
	return dir;
}

bool Sys_PathCmp(const char *path1, const char *path2) {
	/* SD/FAT is case-insensitive; normalise separators too. */
	while (*path1 && *path2) {
		char a = *path1, b = *path2;
		if (a == '\\') a = '/';
		if (b == '\\') b = '/';
		if (tolower(a) != tolower(b)) return false;
		path1++; path2++;
	}
	return *path1 == *path2;
}

/* JK M5B60 MKDIRCACHE: every file the game writes (saves, the config, the
 * texture and sound packs) first "creates" each folder on its path, and a
 * folder that is already there costs a failed mkdir plus a stat on the SD
 * card: part of the ~184 ms a save file took to open in the emulator. A
 * folder seen to exist, or made, is remembered for the session. */
static char s_jkDirsKnown[24][160];
static int s_jkDirsKnownN = 0;
void Sys_MkdirForget(void) { s_jkDirsKnownN = 0; }	/* a folder was removed */
qboolean Sys_Mkdir(const char *path) {
	for (int i = 0; i < s_jkDirsKnownN; i++)
		if (strcmp(s_jkDirsKnown[i], path) == 0) return qtrue;
	qboolean ok;
	if (mkdir(path, 0777) == 0) ok = qtrue;
	else {
		struct stat st;
		ok = (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) ? qtrue : qfalse;
	}
	if (ok && s_jkDirsKnownN < 24 && strlen(path) < sizeof(s_jkDirsKnown[0]))
		strcpy(s_jkDirsKnown[s_jkDirsKnownN++], path);
	return ok;
}

time_t Sys_FileTime(const char *path) {
	struct stat st;
	if (stat(path, &st) != 0) return -1;
	return st.st_mtime;
}

/* ------------------------------------------------------------------ */
/* Directory listing (M3) — Sys_ListFiles over libctru FS via newlib   */
/* dirent. Semantics mirror sys_unix.cpp: extension match (NULL =     */
/* all files), extension "/" = subdirectories (returned with a        */
/* trailing '/'), wantsubs recurses one level into subdirs, filter    */
/* is a case-insensitive substring match when given.                  */
/* ------------------------------------------------------------------ */
static const char *CaseStrStr(const char *hay, const char *needle) {
	if (!*needle) return hay;
	for (; *hay; hay++) {
		const char *h = hay, *n = needle;
		while (*h && *n && tolower((unsigned char)*h) == tolower((unsigned char)*n)) { h++; n++; }
		if (!*n) return hay;
	}
	return NULL;
}

static void ListFiltered(const char *basedir, const char *subdir, const char *extension,
						 const char *filter, char **list, int *numfiles, int maxfiles) {
	char dirpath[MAX_OSPATH];
	snprintf(dirpath, sizeof(dirpath), "%s%s%s", basedir, subdir && subdir[0] ? "/" : "", subdir ? subdir : "");
	DIR *d = opendir(dirpath);
	if (!d) return;
	struct dirent *ent;
	while ((ent = readdir(d)) != NULL && *numfiles < maxfiles) {
		if (ent->d_name[0] == '.') continue;
		char full[MAX_OSPATH];
		snprintf(full, sizeof(full), "%s/%s", dirpath, ent->d_name);
		struct stat st;
		bool isDir = (stat(full, &st) == 0 && S_ISDIR(st.st_mode));
		if (extension && strcmp(extension, "/") == 0) {
			if (!isDir) continue;
			if (filter && !CaseStrStr(ent->d_name, filter)) continue;
			char *entry = (char *)malloc(strlen(ent->d_name) + 2);
			sprintf(entry, "%s/", ent->d_name);
			list[(*numfiles)++] = entry;
			continue;
		}
		if (isDir) continue;
		if (extension && extension[0]) {
			const char *dot = strrchr(ent->d_name, '.');
			if (!dot || strcasecmp(dot, extension) != 0) continue;
		}
		if (filter && !CaseStrStr(ent->d_name, filter)) continue;
		list[(*numfiles)++] = strdup(ent->d_name);
	}
	closedir(d);
}

char **Sys_ListFiles(const char *directory, const char *extension, char *filter, int *numfiles, qboolean wantsubs) {
	enum { MAX_LIST = 8192 };
	char **list = (char **)calloc(MAX_LIST, sizeof(char *));
	if (!list) { *numfiles = 0; return NULL; }
	int n = 0;
	ListFiltered(directory, "", extension, filter, list, &n, MAX_LIST - 1);
	if (wantsubs) {
		/* Collect subdirs, then list each into the same array with
		 * "subdir/name" entries (upstream behaviour). */
		char **dirs = (char **)calloc(512, sizeof(char *));
		int nd = 0;
		ListFiltered(directory, "", "/", NULL, dirs, &nd, 511);
		for (int i = 0; i < nd && n < MAX_LIST - 1; i++) {
			char sub[MAX_OSPATH];
			strncpy(sub, dirs[i], sizeof(sub) - 1);
			sub[sizeof(sub) - 1] = 0;
			size_t l = strlen(sub);
			if (l && sub[l - 1] == '/') sub[l - 1] = 0;
			int before = n;
			ListFiltered(directory, sub, extension, filter, list, &n, MAX_LIST - 1);
			for (int j = before; j < n; j++) {
				char *prefixed = (char *)malloc(strlen(sub) + 1 + strlen(list[j]) + 1);
				sprintf(prefixed, "%s/%s", sub, list[j]);
				free(list[j]);
				list[j] = prefixed;
			}
			free(dirs[i]);
		}
		free(dirs);
	}
	list[n] = NULL;
	*numfiles = n;
	return list;
}

void Sys_FreeFileList(char **list) {
	if (!list) return;
	for (int i = 0; list[i]; i++) free(list[i]);
	free(list);
}

/* ------------------------------------------------------------------ */
/* Static-link dispatch (M2): the three DLL seams.                     */
/*   renderer: Sys_LoadDll("rdsp-vanilla_armv6k.dll") -> handle,       */
/*             Sys_LoadFunction(h, "GetRefAPI") -> &::GetRefAPI        */
/*   game:     Sys_LoadSPGameDll("jagame") -> M4_HANDLE_GAME with      */
/*             *GetGameAPI = &::GetGameAPI (M5 rung 1: jagame is       */
/*             statically linked — m5-plan.md §6.2 C7).                */
/*   cgame:    Sys_LoadFunction(M4_HANDLE_GAME, "dllEntry"/"vmMain")  */
/*             -> the real cgame entry points (M5 rung 1, §6.2 C8).    */
/*             Sys_LoadGameDll / Sys_LoadLegacyGameDll stay NULL       */
/*             stubs — nothing on the SP path calls them for jagame;   */
/*             a call appearing in the log is a finding, not a cue.    */
/* ------------------------------------------------------------------ */
#define M4_HANDLE_RENDERER ((void *)0x4D345245ULL) /* 'M4RE' */
#define M4_HANDLE_GAME     ((void *)0x4D344741ULL) /* 'M4GA' */
#define M4_HANDLE_UNKNOWN  ((void *)0x4D34554EULL) /* 'M4UN' */

void *M4_SysLoadLibrary(const char *name) {
	HLog("DISPATCH Sys_LoadLibrary(\"%s\") -> static renderer handle", name ? name : "(null)");
	return M4_HANDLE_RENDERER;
}
void M4_SysUnloadLibrary(void *handle) {
	(void)handle;
	HLog("DISPATCH Sys_UnloadLibrary: no-op (static link, nothing to unload)");
}
void *M4_SysLoadFunction(void *handle, const char *fn) {
	if (fn && strcmp(fn, "GetRefAPI") == 0) {
		/* The real symbol is the C++ GetRefAPI from rd-vanilla;
		 * resolved by the extern declaration in sys_3ds_dispatch.cpp. */
		extern void *M4_GetRefAPIAddress(void);
		void *p = M4_GetRefAPIAddress();
		HLog("DISPATCH Sys_LoadFunction(\"GetRefAPI\") -> %p (rd-vanilla, static)", p);
		return p;
	}
	if (handle == M4_HANDLE_GAME && fn && strcmp(fn, "dllEntry") == 0) {
		/* M5 rung 1 (§6.2 C8): cgame's syscall-table installer,
		 * code/cgame/cg_syscalls.cpp. Asked for by CL_InitCGameVM. */
		extern void *M4_GetDllEntryAddress(void);
		void *p = M4_GetDllEntryAddress();
		HLog("DISPATCH Sys_LoadFunction(\"dllEntry\") -> %p (jagame/cgame, static)", p);
		return p;
	}
	if (handle == M4_HANDLE_GAME && fn && strcmp(fn, "vmMain") == 0) {
		/* M5 rung 1 (§6.2 C8): cgame's entry point,
		 * code/cgame/cg_main.cpp. Asked for by CL_InitCGameVM. */
		extern void *M4_GetVmMainAddress(void);
		void *p = M4_GetVmMainAddress();
		HLog("DISPATCH Sys_LoadFunction(\"vmMain\") -> %p (jagame/cgame, static)", p);
		return p;
	}
	HLog("DISPATCH Sys_LoadFunction(\"%s\") -> NULL (no static module provides it for handle %p)", fn ? fn : "(null)", handle);
	return NULL;
}

void *Sys_LoadDll(const char *name, qboolean useSystemLib) {
	(void)useSystemLib;
	/* R9 (scope §4): CL_InitRef builds "rdsp-vanilla_armv6k.dll" and
	 * retries once with the default name after mutating the cvar.
	 * Accept any *-vanilla renderer name exactly the same way, so the
	 * primary and fallback branches both succeed identically. */
	if (name && strstr(name, "vanilla")) {
		HLog("DISPATCH Sys_LoadDll(\"%s\") -> renderer handle (static rd-vanilla)", name);
		return M4_HANDLE_RENDERER;
	}
	HLog("DISPATCH Sys_LoadDll(\"%s\") -> NULL (STUB: unknown module in M4-1)", name ? name : "(null)");
	return NULL;
}

void Sys_UnloadDll(void *dllHandle) {
	(void)dllHandle;
	HLog("DISPATCH Sys_UnloadDll: no-op (static link)");
}

void *Sys_LoadSPGameDll(const char *name, GetGameAPIProc **GetGameAPI) {
	/* M5 rung 1 (§6.2 C7): jagame (game + cgame + icarus + Ratl/
	 * Ravl/Rufl) is statically linked into this binary. Hand back
	 * the game handle and the real GetGameAPI from
	 * code/game/g_main.cpp. Only the SP name is honoured; anything
	 * else stays a loud NULL. */
	if (name && strcmp(name, "jagame") == 0) {
		extern void *M4_GetGameAPIAddress(void);
		if (GetGameAPI) *GetGameAPI = (GetGameAPIProc *)M4_GetGameAPIAddress();
		HLog("DISPATCH Sys_LoadSPGameDll(\"jagame\") -> static jagame");
		return M4_HANDLE_GAME;
	}
	HLog("DISPATCH Sys_LoadSPGameDll(\"%s\") -> NULL (unknown SP game module)", name ? name : "(null)");
	if (GetGameAPI) *GetGameAPI = NULL;
	return NULL;
}

void *Sys_LoadGameDll(const char *name, GetModuleAPIProc **moduleAPI) {
	HLog("DISPATCH Sys_LoadGameDll(\"%s\") -> NULL (STUB M4-1: cgame static link lands at M4-3)", name ? name : "(null)");
	if (moduleAPI) *moduleAPI = NULL;
	return NULL;
}

void *Sys_LoadLegacyGameDll(const char *name, VMMainProc **vmMain, SystemCallProc *systemcalls) {
	(void)systemcalls;
	HLog("DISPATCH Sys_LoadLegacyGameDll(\"%s\") -> NULL (STUB: no VM modules on target)", name ? name : "(null)");
	if (vmMain) *vmMain = NULL;
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Net syscalls (M10): fail-closed stubs. SP boot never needs them     */
/* (NET_Init is a no-op in the SP tree); net_chan.cpp links against    */
/* them, so they exist, log once, and refuse.                          */
/* ------------------------------------------------------------------ */
void Sys_SendPacket(int length, const void *data, const netadr_t *to) {
	(void)length; (void)data; (void)to;
	static bool logged = false;
	if (!logged) { logged = true; HLog("STUB Sys_SendPacket: dropped (no networking in M4; fail-closed)"); }
}
qboolean Sys_StringToAdr(const char *s, netadr_t *a) {
	(void)s;
	if (a) memset(a, 0, sizeof(*a));
	static bool logged = false;
	if (!logged) { logged = true; HLog("STUB Sys_StringToAdr: returns false (no networking in M4; fail-closed)"); }
	return qfalse;
}
qboolean Sys_IsLANAddress(const netadr_t *adr) { (void)adr; return qtrue; }
void Sys_ShowIP(void) { HLog("STUB Sys_ShowIP: no IP (networking stubbed in M4)"); }

/* ------------------------------------------------------------------ */
/* Remaining sys_local.h surface (link completeness; all logged).      */
/* ------------------------------------------------------------------ */
void Sys_PlatformInit(int argc, char *argv[]) {
	(void)argc; (void)argv;
	HLog("Sys_PlatformInit: 3DS (host main() owns gfx/apt; nothing further needed)");
}
void Sys_PlatformExit(void) {}
void Sys_SigHandler(int signal) {
	HLog("Sys_SigHandler: signal %d (no signal handlers installed on target; logged only)", signal);
}
void Sys_AnsiColorPrint(const char *msg) { if (msg) fputs(msg, stdout); }
qboolean Sys_GetPacket(netadr_t *net_from, msg_t *net_message) {
	(void)net_from; (void)net_message;
	return qfalse; /* fail-closed: no packets exist in M4 */
}
