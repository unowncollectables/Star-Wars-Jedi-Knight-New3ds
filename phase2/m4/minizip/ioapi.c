/* ioapi.h -- IO base function header for compress/uncompress .zip
   part of the MiniZip project - ( http://www.winimage.com/zLibDll/minizip.html )

         Copyright (C) 1998-2010 Gilles Vollant (minizip) ( http://www.winimage.com/zLibDll/minizip.html )

         Modifications for Zip64 support
         Copyright (C) 2009-2010 Mathias Svensson ( http://result42.com )

         For more info read MiniZip_info.txt

*/

#if defined(_WIN32) && (!(defined(_CRT_SECURE_NO_WARNINGS)))
        #define _CRT_SECURE_NO_WARNINGS
#endif

#if defined(__APPLE__) || defined(IOAPI_NO_64)
// In darwin and perhaps other BSD variants off_t is a 64 bit value, hence no need for specific 64 bit functions
#define FOPEN_FUNC(filename, mode) fopen(filename, mode)
#define FTELLO_FUNC(stream) ftello(stream)
#define FSEEKO_FUNC(stream, offset, origin) fseeko(stream, offset, origin)
#else
#define FOPEN_FUNC(filename, mode) fopen64(filename, mode)
#define FTELLO_FUNC(stream) ftello64(stream)
#define FSEEKO_FUNC(stream, offset, origin) fseeko64(stream, offset, origin)
#endif


#include "ioapi.h"

voidpf call_zopen64 (const zlib_filefunc64_32_def* pfilefunc,const void*filename,int mode)
{
    if (pfilefunc->zfile_func64.zopen64_file != NULL)
        return (*(pfilefunc->zfile_func64.zopen64_file)) (pfilefunc->zfile_func64.opaque,filename,mode);
    else
    {
        return (*(pfilefunc->zopen32_file))(pfilefunc->zfile_func64.opaque,(const char*)filename,mode);
    }
}

long call_zseek64 (const zlib_filefunc64_32_def* pfilefunc,voidpf filestream, ZPOS64_T offset, int origin)
{
    if (pfilefunc->zfile_func64.zseek64_file != NULL)
        return (*(pfilefunc->zfile_func64.zseek64_file)) (pfilefunc->zfile_func64.opaque,filestream,offset,origin);
    else
    {
        uLong offsetTruncated = (uLong)offset;
        if (offsetTruncated != offset)
            return -1;
        else
            return (*(pfilefunc->zseek32_file))(pfilefunc->zfile_func64.opaque,filestream,offsetTruncated,origin);
    }
}

ZPOS64_T call_ztell64 (const zlib_filefunc64_32_def* pfilefunc,voidpf filestream)
{
    if (pfilefunc->zfile_func64.zseek64_file != NULL)
        return (*(pfilefunc->zfile_func64.ztell64_file)) (pfilefunc->zfile_func64.opaque,filestream);
    else
    {
        uLong tell_uLong = (*(pfilefunc->ztell32_file))(pfilefunc->zfile_func64.opaque,filestream);
        if ((tell_uLong) == MAXU32)
            return (ZPOS64_T)-1;
        else
            return tell_uLong;
    }
}

void fill_zlib_filefunc64_32_def_from_filefunc32(zlib_filefunc64_32_def* p_filefunc64_32,const zlib_filefunc_def* p_filefunc32)
{
    p_filefunc64_32->zfile_func64.zopen64_file = NULL;
    p_filefunc64_32->zopen32_file = p_filefunc32->zopen_file;
    p_filefunc64_32->zfile_func64.zerror_file = p_filefunc32->zerror_file;
    p_filefunc64_32->zfile_func64.zread_file = p_filefunc32->zread_file;
    p_filefunc64_32->zfile_func64.zwrite_file = p_filefunc32->zwrite_file;
    p_filefunc64_32->zfile_func64.ztell64_file = NULL;
    p_filefunc64_32->zfile_func64.zseek64_file = NULL;
    p_filefunc64_32->zfile_func64.zclose_file = p_filefunc32->zclose_file;
    p_filefunc64_32->zfile_func64.zerror_file = p_filefunc32->zerror_file;
    p_filefunc64_32->zfile_func64.opaque = p_filefunc32->opaque;
    p_filefunc64_32->zseek32_file = p_filefunc32->zseek_file;
    p_filefunc64_32->ztell32_file = p_filefunc32->ztell_file;
}



/* JK 3DS M5B39 PK3READ: minizip's stdio callbacks ran on newlib FILEs
 * with the default ~1 KB buffer, so each 16 KB unzip read was ~16 SD
 * card reads. M5B37 hardware: the 11.8 MB humanoid GLA took 13-17 s
 * (~0.8 MB/s) and each ~1.3 MB player GLM ~6 s. Streams are now wrapped:
 * the FILE is unbuffered, reads of JKZ_DIRECT bytes or more go straight
 * to the card in one read, and small reads (zip headers, the central
 * directory walk at startup) come from a JKZ_BUF read-ahead window.
 * Position is tracked here, so a seek costs nothing until the next read. */
#include <stdlib.h>
#include <string.h>

#define JKZ_BUF		(32 * 1024)
#define JKZ_DIRECT	(8 * 1024)
/* M5B40: the window starts small after a jump (opening a file inside the
 * pk3 reads a 30-byte local header) and doubles while reads stay
 * sequential (the central directory walk), up to JKZ_BUF. */
#define JKZ_RA_MIN	(4 * 1024)

typedef struct
{
    FILE          *f;
    unsigned char *buf;       /* NULL for write-mode streams */
    ZPOS64_T       bufStart;
    uLong          bufLen;
    ZPOS64_T       pos;       /* logical position */
    ZPOS64_T       fpos;      /* where the FILE really is, or (ZPOS64_T)-1 */
    uLong          ra;        /* current read-ahead size */
} jkzstream_t;

static voidpf jkz_open (const char *filename, int mode)
{
    const char* mode_fopen = NULL;
    int readonly = 0;
    if ((mode & ZLIB_FILEFUNC_MODE_READWRITEFILTER)==ZLIB_FILEFUNC_MODE_READ)
    {
        mode_fopen = "rb";
        readonly = 1;
    }
    else
    if (mode & ZLIB_FILEFUNC_MODE_EXISTING)
        mode_fopen = "r+b";
    else
    if (mode & ZLIB_FILEFUNC_MODE_CREATE)
        mode_fopen = "wb";

    if (filename == NULL || mode_fopen == NULL)
        return NULL;
    jkzstream_t *z = (jkzstream_t *)calloc(1, sizeof(jkzstream_t));
    if (z == NULL)
        return NULL;
    if (readonly)
    {
        z->buf = (unsigned char *)malloc(JKZ_BUF);
        if (z->buf == NULL)
        {
            free(z);
            return NULL;
        }
    }
    z->f = fopen(filename, mode_fopen);
    if (z->f == NULL)
    {
        free(z->buf);
        free(z);
        return NULL;
    }
    if (readonly)
        setvbuf(z->f, NULL, _IONBF, 0);
    z->fpos = 0;
    z->ra = JKZ_RA_MIN;
    return z;
}

static int jkz_sync (jkzstream_t *z)
{
    if (z->fpos == z->pos)
        return 0;
    if (FSEEKO_FUNC(z->f, (long)z->pos, SEEK_SET) != 0)
    {
        z->fpos = (ZPOS64_T)-1;
        return -1;
    }
    z->fpos = z->pos;
    return 0;
}

static voidpf ZCALLBACK fopen_file_func (voidpf opaque, const char* filename, int mode)
{
    return jkz_open(filename, mode);
}

static voidpf ZCALLBACK fopen64_file_func (voidpf opaque, const void* filename, int mode)
{
    return jkz_open((const char *)filename, mode);
}

static uLong ZCALLBACK fread_file_func (voidpf opaque, voidpf stream, void* buf, uLong size)
{
    jkzstream_t *z = (jkzstream_t *)stream;
    unsigned char *dst = (unsigned char *)buf;
    uLong total = 0;

    if (z->buf == NULL)
    {
        if (jkz_sync(z) != 0)
            return 0;
        total = (uLong)fread(buf, 1, (size_t)size, z->f);
        z->pos += total;
        z->fpos = z->pos;
        return total;
    }
    while (size > 0)
    {
        if (z->bufLen && z->pos >= z->bufStart && z->pos < z->bufStart + z->bufLen)
        {
            uLong off = (uLong)(z->pos - z->bufStart);
            uLong n = z->bufLen - off;
            if (n > size)
                n = size;
            memcpy(dst, z->buf + off, n);
            dst += n; size -= n; total += n; z->pos += n;
            continue;
        }
        if (jkz_sync(z) != 0)
            break;
        if (size >= JKZ_DIRECT)
        {
            uLong n = (uLong)fread(dst, 1, (size_t)size, z->f);
            z->pos += n;
            z->fpos = z->pos;
            total += n;
            break;
        }
        if (z->bufLen && z->pos == z->bufStart + z->bufLen)
        {
            z->ra <<= 1;
            if (z->ra > JKZ_BUF)
                z->ra = JKZ_BUF;
        }
        else
            z->ra = JKZ_RA_MIN;
        z->bufStart = z->pos;
        z->bufLen = (uLong)fread(z->buf, 1, z->ra, z->f);
        z->fpos = z->pos + z->bufLen;
        if (z->bufLen == 0)
            break;
    }
    return total;
}

static uLong ZCALLBACK fwrite_file_func (voidpf opaque, voidpf stream, const void* buf, uLong size)
{
    jkzstream_t *z = (jkzstream_t *)stream;
    if (jkz_sync(z) != 0)
        return 0;
    uLong ret = (uLong)fwrite(buf, 1, (size_t)size, z->f);
    z->pos += ret;
    z->fpos = z->pos;
    z->bufLen = 0;
    return ret;
}

static long ZCALLBACK ftell_file_func (voidpf opaque, voidpf stream)
{
    return (long)((jkzstream_t *)stream)->pos;
}

static ZPOS64_T ZCALLBACK ftell64_file_func (voidpf opaque, voidpf stream)
{
    return ((jkzstream_t *)stream)->pos;
}

static long jkz_seek (jkzstream_t *z, ZPOS64_T offset, int origin)
{
    switch (origin)
    {
    case ZLIB_FILEFUNC_SEEK_CUR :
        z->pos += offset;
        return 0;
    case ZLIB_FILEFUNC_SEEK_SET :
        z->pos = offset;
        return 0;
    case ZLIB_FILEFUNC_SEEK_END :
        if (FSEEKO_FUNC(z->f, 0, SEEK_END) != 0)
        {
            z->fpos = (ZPOS64_T)-1;
            return -1;
        }
        z->fpos = (ZPOS64_T)FTELLO_FUNC(z->f);
        z->pos = z->fpos + offset;
        return 0;
    default:
        return -1;
    }
}

static long ZCALLBACK fseek_file_func (voidpf  opaque, voidpf stream, uLong offset, int origin)
{
    return jkz_seek((jkzstream_t *)stream, (ZPOS64_T)offset, origin);
}

static long ZCALLBACK fseek64_file_func (voidpf  opaque, voidpf stream, ZPOS64_T offset, int origin)
{
    return jkz_seek((jkzstream_t *)stream, offset, origin);
}

static int ZCALLBACK fclose_file_func (voidpf opaque, voidpf stream)
{
    jkzstream_t *z = (jkzstream_t *)stream;
    int ret = fclose(z->f);
    free(z->buf);
    free(z);
    return ret;
}

static int ZCALLBACK ferror_file_func (voidpf opaque, voidpf stream)
{
    return ferror(((jkzstream_t *)stream)->f);
}

void fill_fopen_filefunc (zlib_filefunc_def* pzlib_filefunc_def)
{
    pzlib_filefunc_def->zopen_file = fopen_file_func;
    pzlib_filefunc_def->zread_file = fread_file_func;
    pzlib_filefunc_def->zwrite_file = fwrite_file_func;
    pzlib_filefunc_def->ztell_file = ftell_file_func;
    pzlib_filefunc_def->zseek_file = fseek_file_func;
    pzlib_filefunc_def->zclose_file = fclose_file_func;
    pzlib_filefunc_def->zerror_file = ferror_file_func;
    pzlib_filefunc_def->opaque = NULL;
}

void fill_fopen64_filefunc (zlib_filefunc64_def*  pzlib_filefunc_def)
{
    pzlib_filefunc_def->zopen64_file = fopen64_file_func;
    pzlib_filefunc_def->zread_file = fread_file_func;
    pzlib_filefunc_def->zwrite_file = fwrite_file_func;
    pzlib_filefunc_def->ztell64_file = ftell64_file_func;
    pzlib_filefunc_def->zseek64_file = fseek64_file_func;
    pzlib_filefunc_def->zclose_file = fclose_file_func;
    pzlib_filefunc_def->zerror_file = ferror_file_func;
    pzlib_filefunc_def->opaque = NULL;
}
