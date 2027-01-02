/*
 * ambaac.library: AAC (AAC-LC, HE-AAC v1 and v2) in MP4/M4A files or ADTS
 * streams, decoded by the 680x0 itself to 16-bit PCM (include/libraries/
 * ambaac.h). FAAD2 2.11.2 decodes (third_party/faad2); the track reader
 * (src/aac.c, mp4.c, io.c, track.h) is ambaudio's, unchanged, its file
 * calls answered here by a DOS file or the program's hook.
 *
 * Built twice (Makefile): ambaac.library with FAAD2's fixed point (68020
 * and up, no FPU), ambaacfpu.library with its floating point (a 68040 or
 * 68060 with an FPU, or an emulator's).
 *
 * (c) 2026 Brian King. ambaac.library is free software under the GNU
 * General Public License, version 3 or (at your option) any later version
 * (LICENSE); FAAD2 inside is GPL-2.0-or-later (third_party/faad2/COPYING).
 */
#include <string.h>
#include <stdint.h>
#include "track.h"
#include "aar/app.h"
#include "ambaudio.h"
#include <libraries/ambaac.h>

#ifdef __amigaos__
#include <exec/libraries.h>
#include <exec/memory.h>
#include <exec/tasks.h>
#include <exec/semaphores.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include "stabs.h"

const char LibName[] = AAC_LIBNAME;
const char LibIdString[] = AAC_LIBID;
static const char __attribute__((used)) LibVerTag[] = "$VER: " AAC_LIBID;
const UWORD LibVersion = 1;
const UWORD LibRevision = 0;

struct ExecBase *SysBase;
struct DosLibrary *DOSBase;
static struct SignalSemaphore lock;     /* the file table */

/* src/stack.s */
LONG aac_onstack(LONG (*f)(APTR), APTR arg, struct StackSwapStruct *sss);
ULONG aac_callhook(struct Hook *h, APTR object, APTR message);

#define RAW_ALLOC(n) AllocVec(n, MEMF_ANY)
#define RAW_FREE(p)  FreeVec(p)
#define LOCK()       ObtainSemaphore(&lock)
#define UNLOCK()     ReleaseSemaphore(&lock)
#else
/* on the host (tests/aac_test.c): stdio, no stack switch */
#include <stdio.h>
#include <stdlib.h>
#define RAW_ALLOC(n) malloc(n)
#define RAW_FREE(p)  free(p)
#define LOCK()
#define UNLOCK()
#endif

/* ---- memory: FAAD2 and the reader call malloc, calloc, realloc and free.
 * In the library they are these (no C start-up to set up libnix's); each
 * block keeps its size in front for realloc. */
#ifdef __amigaos__
void *malloc(size_t n)
{
    size_t *p = RAW_ALLOC(n + 8);
    if (!p)
        return NULL;
    p[0] = n;
    return (char *)p + 8;       /* (8: doubles aligned as FAAD2 likes) */
}

void free(void *p)
{
    if (p)
        RAW_FREE((char *)p - 8);
}

void *calloc(size_t n, size_t m)
{
    void *p = malloc(n * m);
    if (p)
        memset(p, 0, n * m);
    return p;
}

void *realloc(void *p, size_t n)
{
    void *q;
    size_t old;
    if (!p)
        return malloc(n);
    old = *(size_t *)((char *)p - 8);
    if (n <= old)
        return p;
    if (!(q = malloc(n)))
        return NULL;
    memcpy(q, p, old);
    free(p);
    return q;
}
#endif

#ifdef __amigaos__
/* ps_dec.c's one fprintf (to stderr: a should-not-happen note), built
 * with -Dfprintf=aac_nofprintf (Makefile): no stdio in the library */
int aac_nofprintf(void *f, const char *fmt, ...)
{
    (void)f;
    (void)fmt;
    return 0;
}
#endif

/* ---- the file calls ambaudio's reader makes (src/io.c): a small table of
 * open sources, a DOS file or a program's hook each */
#define MAX_SRC 16

struct Src {
    BOOL used;
#ifdef __amigaos__
    BPTR fh;
#else
    FILE *fp;
#endif
    struct Hook *hook;
    APTR handle;
    int64_t pos, size;
};

static struct Src srcs[MAX_SRC];
/* AacOpen with a hook: the source io_open's aar_file_open takes (its
 * path is "", under the lock) */
static struct Hook *open_hook;
static APTR open_handle;

static LONG hook_call(struct Src *s, ULONG op, APTR buf, LONG len, LONG pos)
{
    struct AacAccess a;
    a.aa_Op = op;
    a.aa_Buffer = buf;
    a.aa_Length = len;
    a.aa_Position = pos;
#ifdef __amigaos__
    return (LONG)aac_callhook(s->hook, s->handle, &a);
#else
    return ((LONG (*)(struct Hook *, APTR, struct AacAccess *))s->hook->h_Entry)(s->hook, s->handle, &a);
#endif
}

int aar_file_open(const char *path, uint32_t flags)
{
    int i;
    struct Src *s;
    (void)flags;
    for (i = 0; i < MAX_SRC && srcs[i].used; i++)
        ;
    if (i == MAX_SRC)
        return AAR_E_NOMEM;
    s = &srcs[i];
    memset(s, 0, sizeof(*s));
    if (!path[0] && open_hook) {
        LONG n;
        s->hook = open_hook;
        s->handle = open_handle;
        n = hook_call(s, AAC_ACCESS_SIZE, NULL, 0, 0);
        s->size = n < 0 ? -1 : n;
    } else {
#ifdef __amigaos__
        if (!(s->fh = Open((CONST_STRPTR)path, MODE_OLDFILE)))
            return AAR_E_NOENT;
        Seek(s->fh, 0, OFFSET_END);
        s->size = Seek(s->fh, 0, OFFSET_BEGINNING);
        if (s->size < 0) {
            Close(s->fh);
            return AAR_E_IO;
        }
#else
        if (!(s->fp = fopen(path, "rb")))
            return AAR_E_NOENT;
        fseek(s->fp, 0, SEEK_END);
        s->size = ftell(s->fp);
        fseek(s->fp, 0, SEEK_SET);
#endif
    }
    s->used = TRUE;
    return i;
}

int aar_file_read(int fd, void *buf, uint32_t n, uint32_t *got)
{
    struct Src *s = &srcs[fd];
    LONG r;
    *got = 0;
    if (s->hook)
        r = hook_call(s, AAC_ACCESS_READ, buf, (LONG)n, 0);
    else
#ifdef __amigaos__
        r = Read(s->fh, buf, (LONG)n);
#else
        r = (LONG)fread(buf, 1, n, s->fp);
#endif
    if (r < 0)
        return AAR_E_IO;
    s->pos += r;
    *got = (uint32_t)r;
    return AAR_OK;
}

int aar_file_seek(int fd, int64_t off, int whence, int64_t *pos)
{
    struct Src *s = &srcs[fd];
    int64_t to = whence == AAR_SEEK_END ? s->size + off : whence == AAR_SEEK_CUR ? s->pos + off : off;
    LONG r;
    if (whence == AAR_SEEK_END && s->size < 0)
        return AAR_E_INVAL;     /* a hook's stream of unknown length: io_open's size stays unknown */
    if (to < 0)
        return AAR_E_INVAL;
    if (s->hook)
        r = hook_call(s, AAC_ACCESS_SEEK, NULL, 0, (LONG)to);
    else
#ifdef __amigaos__
        r = Seek(s->fh, (LONG)to, OFFSET_BEGINNING) < 0 ? -1 : (LONG)to;
#else
        r = fseek(s->fp, (long)to, SEEK_SET) ? -1 : (LONG)to;
#endif
    if (r < 0)
        return AAR_E_IO;
    s->pos = r;
    if (pos)
        *pos = r;
    return AAR_OK;
}

int aar_file_close(int fd)
{
    struct Src *s = &srcs[fd];
#ifdef __amigaos__
    if (s->fh)
        Close(s->fh);
#else
    if (s->fp)
        fclose(s->fp);
#endif
    LOCK();
    s->used = FALSE;
    UNLOCK();
    return AAR_OK;
}

/* ---- a stream */
struct AacDec {
    amb_track t;
    ULONG flags;
    BOOL open, ended;
    const int16_t *left;            /* frames decoded, not yet given (stereo) */
    uint32_t nleft;
    /* a call's arguments, for the function run on the stream's own stack */
    const char *name;
    WORD *buf;
    LONG frames;
    ULONG ms;
    LONG rc;
#ifdef __amigaos__
    struct StackSwapStruct sss;
    UBYTE *stack;
#endif
};

static LONG run(struct AacDec *d, LONG (*f)(APTR))
{
#ifdef __amigaos__
    return aac_onstack(f, d, &d->sss);
#else
    return f(d);
#endif
}

static LONG do_open(APTR arg)
{
    struct AacDec *d = arg;
    return track_open(&d->t, d->name);
}

/* frames into d->buf, as AacRead says */
static LONG do_read(APTR arg)
{
    struct AacDec *d = arg;
    LONG done = 0;
    while (done < d->frames) {
        uint32_t n, i;
        const int16_t *s;
        WORD *o;
        if (!d->nleft) {
            int rc;
            if (d->ended)
                break;
            rc = track_decode(&d->t, &d->left, &d->nleft);
            if (rc == 1) {
                d->ended = TRUE;
                break;
            }
            if (rc < 0)
                return done ? done : rc;
            continue;
        }
        n = d->nleft;
        if (n > (uint32_t)(d->frames - done))
            n = (uint32_t)(d->frames - done);
        s = d->left;
        if (d->flags & AACF_MONO) {
            o = d->buf + done;
            for (i = 0; i < n; i++, s += 2)
                o[i] = (WORD)(((LONG)s[0] + s[1]) >> 1);
        } else {
            memcpy(d->buf + done * 2, s, n * 4);
            s += n * 2;
        }
        d->left = s;
        d->nleft -= n;
        done += (LONG)n;
    }
    return done;
}

static LONG do_seek(APTR arg)
{
    struct AacDec *d = arg;
    uint32_t got = 0;
    int rc = track_seek(&d->t, d->ms, &got);
    d->nleft = 0;
    d->ended = FALSE;
    return rc ? rc : (LONG)got;
}

static LONG do_close(APTR arg)
{
    struct AacDec *d = arg;
    track_close(&d->t);
    return 0;
}

static void dec_free(struct AacDec *d)
{
#ifdef __amigaos__
    if (d->stack)
        RAW_FREE(d->stack);
#endif
    RAW_FREE(d);
}

/* The library's functions: plain C, their arguments put on the stack
 * from the registers aac_lib.sfd names by the jump table's stubs (libnix's
 * ADDTABL, below). */
APTR AacOpen(STRPTR name, struct Hook *hook, APTR handle, ULONG flags, struct AacStreamInfo *info)
{
    struct AacDec *d;
    LONG rc;
    if (!info)
        return NULL;
    memset(info, 0, sizeof(*info));
    if ((!name || !name[0]) && !hook) {
        info->ai_Error = AACERR_ARGS;
        return NULL;
    }
    if (!(d = RAW_ALLOC(sizeof(*d)))) {
        info->ai_Error = AACERR_NOMEM;
        return NULL;
    }
    memset(d, 0, sizeof(*d));
#ifdef __amigaos__
    if (!(d->stack = RAW_ALLOC(AAC_STACK))) {
        dec_free(d);
        info->ai_Error = AACERR_NOMEM;
        return NULL;
    }
    d->sss.stk_Lower = d->stack;
    d->sss.stk_Upper = (ULONG)(d->stack + AAC_STACK);
    d->sss.stk_Pointer = d->stack + AAC_STACK;
#endif
    d->flags = flags;
    d->name = hook ? "" : (const char *)name;
    LOCK();                         /* (open_hook, track_sbr_core: this open's) */
    open_hook = hook;
    open_handle = handle;
    track_sbr_core = (flags & AACF_SBR_CORE) != 0;
    rc = run(d, do_open);
    open_hook = NULL;
    UNLOCK();
    if (rc) {
        info->ai_Error = rc;
        dec_free(d);
        return NULL;
    }
    d->open = TRUE;
    info->ai_Rate = d->t.rate;
    info->ai_Channels = d->t.channels;
    info->ai_OutChannels = (flags & AACF_MONO) ? 1 : 2;
    info->ai_DurationMs = d->t.duration_ms;
    info->ai_Bitrate = d->t.bitrate;
    return d;
}

LONG AacRead(APTR dec, WORD *buf, LONG frames)
{
    struct AacDec *d = dec;
    if (!d || !d->open || !buf || frames < 0)
        return AACERR_ARGS;
    d->buf = buf;
    d->frames = frames;
    return run(d, do_read);
}

LONG AacSeek(APTR dec, ULONG ms)
{
    struct AacDec *d = dec;
    if (!d || !d->open)
        return AACERR_ARGS;
    d->ms = ms;
    return run(d, do_seek);
}

VOID AacClose(APTR dec)
{
    struct AacDec *d = dec;
    if (!d)
        return;
    if (d->open)
        run(d, do_close);
    dec_free(d);
}

#ifdef __amigaos__
/* libnix's maths reach the ROM's IEEE libraries through bases only a
 * program's start-up opens, so a library opens them itself, or the first
 * call jumps through an empty base (#80000003 on Brian's 68060, 31 Dec
 * 2026): the FPU build's pow() calls mathieeedoubtrans.library on some
 * paths (IEEEDPPow); the fixed-point build's few doubles (the MDCT of an
 * unusual frame length, SBR's limiter tables: HE-AAC) are
 * mathieeedoubbas.library's */
#ifndef FIXED_POINT
extern struct Library *MathIeeeDoubTransBase;
#define MATH_BASE MathIeeeDoubTransBase
#define MATH_NAME "mathieeedoubtrans.library"
/* (libfaad3's float maths, powf, logf, sinf: mathieeesingtrans.library) */
extern struct Library *MathIeeeSingTransBase;
#define MATH_BASE2 MathIeeeSingTransBase
#define MATH_NAME2 "mathieeesingtrans.library"
#else
extern struct Library *MathIeeeDoubBasBase;
#define MATH_BASE MathIeeeDoubBasBase
#define MATH_NAME "mathieeedoubbas.library"
#endif

int __UserLibInit(struct Library *lib)
{
    (void)lib;
    SysBase = *(struct ExecBase *volatile *)4L;
    InitSemaphore(&lock);
    if (!(DOSBase = (struct DosLibrary *)OpenLibrary((CONST_STRPTR)"dos.library", 37)))
        return 1;
    if (!(MATH_BASE = OpenLibrary((CONST_STRPTR)MATH_NAME, 37))) {
        CloseLibrary((struct Library *)DOSBase);
        DOSBase = NULL;
        return 1;
    }
#ifdef MATH_BASE2
    if (!(MATH_BASE2 = OpenLibrary((CONST_STRPTR)MATH_NAME2, 37))) {
        CloseLibrary(MATH_BASE);
        MATH_BASE = NULL;
        CloseLibrary((struct Library *)DOSBase);
        DOSBase = NULL;
        return 1;
    }
#endif
    return 0;
}

void __UserLibCleanup(void)
{
#ifdef MATH_BASE2
    if (MATH_BASE2)
        CloseLibrary(MATH_BASE2);
    MATH_BASE2 = NULL;
#endif
    if (MATH_BASE)
        CloseLibrary(MATH_BASE);
    MATH_BASE = NULL;
    if (DOSBase)
        CloseLibrary((struct Library *)DOSBase);
    DOSBase = NULL;
}

/* the jump table, in aac_lib.sfd's order (from bias 30); libnix's
 * stabs.h stops at four arguments */
#define ADDTABL_5(name,arg1,arg2,arg3,arg4,arg5) \
_ADDTABL_START(name);                   \
_ADDTABL_ARG(arg5);                     \
_ADDTABL_ARG(arg4);                     \
_ADDTABL_ARG(arg3);                     \
_ADDTABL_ARG(arg2);                     \
_ADDTABL_ARG(arg1);                     \
_ADDTABL_CALL(name);                    \
_ADDTABL_ENDN(name,5)
ADDTABL_5(AacOpen, a0, a1, a2, d0, a3);
ADDTABL_3(AacRead, a0, a1, d0);
ADDTABL_2(AacSeek, a0, d0);
ADDTABL_1(AacClose, a0);
ADDTABL_END();
#endif
