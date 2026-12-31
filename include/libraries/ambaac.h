/*
 * ambaac.library: AAC (AAC-LC, HE-AAC v1 and v2) from MP4/M4A files or
 * ADTS streams, decoded by the 680x0 itself (FAAD2) to 16-bit PCM.
 *
 * Two builds of the same library: ambaac.library (68020 and up, no FPU:
 * FAAD2's fixed-point build) and ambaacfpu.library (a 68040 or 68060 with
 * its FPU, or an emulator's: FAAD2's floating-point build). A program
 * opens the one that fits, or times both (as Ambiance does).
 *
 * A stream: AacOpen (a file by name, or the program's hook for its
 * bytes), AacRead for frames (interleaved, AacStreamInfo's ai_OutChannels each:
 * 2, or 1 with AACF_MONO), AacSeek by milliseconds, AacClose. A stream is
 * used by one task at a time; the decoder runs on the stream's own stack
 * (AAC_STACK bytes), so a caller with a small stack is safe.
 *
 * This header, aac_lib.sfd and the headers made from it: (c) 2026 Brian
 * King, MIT. The library itself is GPL-3.0-or-later (FAAD2 inside is
 * GPL-2.0-or-later).
 */
#ifndef LIBRARIES_AMBAAC_H
#define LIBRARIES_AMBAAC_H

#include <exec/types.h>
#include <utility/hooks.h>

#define AACNAME     "ambaac.library"
#define AACFPUNAME  "ambaacfpu.library"
#define AACVERSION  1

#define AAC_STACK   (48UL * 1024UL)

/* AacOpen's flags */
#define AACF_MONO       (1UL << 0)  /* one channel out: left and right averaged */
#define AACF_SBR_CORE   (1UL << 1)  /* HE-AAC (implicit SBR) at its core rate: half the
                                     * rate, much less work (FAAD2's downsampled SBR) */

/* Errors (AacRead and AacSeek return them; AacOpen leaves one in ai_Error) */
#define AACERR_NOMEM    -3          /* memory */
#define AACERR_IO       -1          /* the file or the hook failed */
#define AACERR_NOFILE   -5          /* no such file */
#define AACERR_FORMAT   -100        /* not AAC in MP4/M4A or ADTS */
#define AACERR_CORRUPT  -101        /* a damaged file */
#define AACERR_DECODE   -102        /* the decoder gave up */
#define AACERR_ARGS     -2          /* a bad argument */

struct AacStreamInfo {
    ULONG ai_Rate;          /* Hz of the frames AacRead gives */
    ULONG ai_Channels;      /* the source's channels (1, 2, 6 ...) */
    ULONG ai_OutChannels;   /* in each frame AacRead gives: 2, or 1 (AACF_MONO) */
    ULONG ai_DurationMs;    /* 0 if not known (ADTS) */
    ULONG ai_Bitrate;       /* bit/s, 0 if not known */
    LONG  ai_Error;         /* AacOpen's failure, AACERR_* (0 when it opened) */
    ULONG ai_Reserved[5];
};

/* The hook for a program's bytes: called as CallHookPkt (a0 the hook, a2
 * the handle given to AacOpen, a1 a struct AacAccess). Returns the bytes
 * read (AAC_ACCESS_READ), the new position (AAC_ACCESS_SEEK, from the
 * start), the length (AAC_ACCESS_SIZE, -1 if not known), or -1 for a
 * failure. */
#define AAC_ACCESS_READ 1
#define AAC_ACCESS_SEEK 2
#define AAC_ACCESS_SIZE 3

struct AacAccess {
    ULONG aa_Op;            /* AAC_ACCESS_* */
    APTR  aa_Buffer;        /* READ: where */
    LONG  aa_Length;        /* READ: how many bytes */
    LONG  aa_Position;      /* SEEK: from the start */
};

#endif
