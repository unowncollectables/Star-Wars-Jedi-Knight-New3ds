/* Host stand-ins for the engine calls jk_bspsplit.cpp makes (test only). */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
typedef int qboolean;
#define qfalse 0
#define qtrue 1
typedef int fileHandle_t;
typedef enum { TAG_BSP_DISKIMAGE = 27 } memtag_t;
typedef struct { int fileofs, filelen; } lump_t;
#define HEADER_LUMPS 18
typedef struct { int ident; int version; lump_t lumps[HEADER_LUMPS]; } dheader_t;
static inline int LittleLong(int x) { return x; }
void *Z_Malloc(int size, memtag_t tag, qboolean zero);
int Z_Free(void *p);
int FS_FOpenFileRead(const char *name, fileHandle_t *h, qboolean unique);
int FS_Read(void *buf, int len, fileHandle_t h);
void FS_FCloseFile(fileHandle_t h);
#define Com_Printf printf
