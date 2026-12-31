/*
 * ambaac.library's test: each file decoded through AacOpen/AacRead (and
 * AacSeek), a line of what came out (rate, channels, length, frames, a
 * CRC-32 of the samples) for each. Built twice: on this computer with the
 * library's code linked in, and for the 68k against the library (run
 * under vamos); the two must print the same.
 *
 *   aac_test [-m] [-c] [-k] [-s ms] [-t] [-w raw] file...
 *     -m  mono (AACF_MONO)        -c  HE-AAC at its core rate (AACF_SBR_CORE)
 *     -k  the bytes through a hook (as a program's stream would be)
 *     -s  a seek to ms after the first second's frames
 *     -t  the time each file took (68k: ticks of 1/50 s), not compared
 *     -w  the last file's samples into raw (16-bit, the host's order)
 *
 * (c) 2026 Brian King. MIT.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __amigaos__
#include <exec/types.h>
#include <utility/hooks.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/ambaac.h>
struct Library *AacBase;
#ifndef AAC_TEST_LIB
#define AAC_TEST_LIB "ambaac.library"
#endif
#else
#include <libraries/ambaac.h>
APTR AacOpen(STRPTR name, struct Hook *hook, APTR handle, ULONG flags, struct AacStreamInfo *info);
LONG AacRead(APTR dec, WORD *buf, LONG frames);
LONG AacSeek(APTR dec, ULONG ms);
VOID AacClose(APTR dec);
#endif

static unsigned long crc_tab[256];

static void crc_init(void)
{
    unsigned long c;
    int i, k;
    for (i = 0; i < 256; i++) {
        c = (unsigned long)i;
        for (k = 0; k < 8; k++)
            c = c & 1 ? 0xedb88320UL ^ (c >> 1) : c >> 1;
        crc_tab[i] = c;
    }
}

/* the samples as big-endian bytes, whatever the computer: both builds alike */
static unsigned long crc_words(unsigned long crc, const WORD *w, long n)
{
    long i;
    for (i = 0; i < n; i++) {
        unsigned char b[2];
        b[0] = (unsigned char)((unsigned short)w[i] >> 8);
        b[1] = (unsigned char)w[i];
        crc = crc_tab[(crc ^ b[0]) & 0xff] ^ (crc >> 8);
        crc = crc_tab[(crc ^ b[1]) & 0xff] ^ (crc >> 8);
    }
    return crc;
}

/* the hook (-k): a FILE's bytes */
#ifdef __amigaos__
static ULONG hook_fn(struct Hook *h __asm("a0"), APTR obj __asm("a2"),
                              struct AacAccess *a __asm("a1"))
#else
static ULONG hook_fn(struct Hook *h, APTR obj, struct AacAccess *a)
#endif
{
    FILE *f = (FILE *)obj;
    (void)h;
    switch (a->aa_Op) {
    case AAC_ACCESS_READ:
        return (ULONG)(LONG)fread(a->aa_Buffer, 1, (size_t)a->aa_Length, f);
    case AAC_ACCESS_SEEK:
        return fseek(f, a->aa_Position, SEEK_SET) ? (ULONG)-1 : (ULONG)a->aa_Position;
    case AAC_ACCESS_SIZE: {
        long here = ftell(f), end;
        fseek(f, 0, SEEK_END);
        end = ftell(f);
        fseek(f, here, SEEK_SET);
        return (ULONG)end;
    }
    }
    return (ULONG)-1;
}

static WORD buf[2 * 4096];

int main(int argc, char **argv)
{
    ULONG flags = 0;
    long seek = -1, seek_at;
    int i, hook = 0, timed = 0, rc = 0;
    const char *raw = NULL;
    FILE *out = NULL;
    struct Hook h;
    crc_init();
#ifdef __amigaos__
    if (!(AacBase = OpenLibrary((CONST_STRPTR)"PROGDIR:Libs/" AAC_TEST_LIB, 1)) &&
        !(AacBase = OpenLibrary((CONST_STRPTR)AAC_TEST_LIB, 1))) {
        printf("%s would not open\n", AAC_TEST_LIB);
        return 20;
    }
#endif
    memset(&h, 0, sizeof(h));
    h.h_Entry = (ULONG (*)())hook_fn;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        struct AacStreamInfo info;
        APTR dec;
        FILE *f = NULL;
        unsigned long crc = 0xffffffffUL, frames = 0;
        seek_at = seek;
        long n, start = 0, ticks = 0;
        if (!strcmp(a, "-m")) { flags |= AACF_MONO; continue; }
        if (!strcmp(a, "-c")) { flags |= AACF_SBR_CORE; continue; }
        if (!strcmp(a, "-k")) { hook = 1; continue; }
        if (!strcmp(a, "-t")) { timed = 1; continue; }
        if (!strcmp(a, "-s") && i + 1 < argc) { seek = atol(argv[++i]); continue; }
        if (!strcmp(a, "-w") && i + 1 < argc) { raw = argv[++i]; continue; }
        if (hook && !(f = fopen(a, "rb"))) {
            printf("%s: not found\n", a);
            rc = 10;
            continue;
        }
#ifdef __amigaos__
        {
            struct DateStamp ds;
            DateStamp(&ds);
            start = ds.ds_Minute * 3000L + ds.ds_Tick;
        }
#endif
        dec = AacOpen(hook ? NULL : (STRPTR)a, hook ? &h : NULL, f, flags, &info);
        if (!dec) {
            printf("%s: error %ld\n", a, (long)info.ai_Error);
            if (f)
                fclose(f);
            rc = 10;
            continue;
        }
        if (raw) {
            if (out)
                fclose(out);
            out = fopen(raw, "wb");
        }
        while ((n = AacRead(dec, buf, 4096 / 2 * 2 / (long)info.ai_OutChannels)) > 0) {
            crc = crc_words(crc, buf, n * (long)info.ai_OutChannels);
            if (out)
                fwrite(buf, 2, (size_t)(n * (long)info.ai_OutChannels), out);
            frames += (unsigned long)n;
            if (seek_at >= 0 && frames >= info.ai_Rate) {
                long got = AacSeek(dec, (ULONG)seek_at);
                printf("  seek to %ld: %ld\n", seek_at, got);
                seek_at = -1;
                frames = 0;
                crc = 0xffffffffUL;     /* from the seek on */
            }
        }
#ifdef __amigaos__
        {
            struct DateStamp ds;
            DateStamp(&ds);
            ticks = ds.ds_Minute * 3000L + ds.ds_Tick - start;
        }
#endif
        printf("%s: %lu Hz, %lu ch (out %lu), %lu ms, %lu bit/s: %lu frames, crc %08lx%s\n", a,
               (unsigned long)info.ai_Rate, (unsigned long)info.ai_Channels,
               (unsigned long)info.ai_OutChannels, (unsigned long)info.ai_DurationMs,
               (unsigned long)info.ai_Bitrate, frames, crc ^ 0xffffffffUL, n < 0 ? " (error)" : "");
        if (timed && info.ai_Rate)
            fprintf(stderr, "%s: %ld ticks for %lu ms of sound\n", a, ticks,
                    (unsigned long)(frames * 1000UL / info.ai_Rate));
        AacClose(dec);
        if (f)
            fclose(f);
    }
    if (out)
        fclose(out);
#ifdef __amigaos__
    CloseLibrary(AacBase);
#endif
    return rc;
}
