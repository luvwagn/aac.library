/* ambaac.library's prototypes (from aac_lib.sfd). MIT, (c) 2026 Brian King. */
#ifndef CLIB_AMBAAC_PROTOS_H
#define CLIB_AMBAAC_PROTOS_H

#include <libraries/ambaac.h>

APTR AacOpen(STRPTR name, struct Hook *hook, APTR handle, ULONG flags, struct AacStreamInfo *info);
LONG AacRead(APTR dec, WORD *buffer, LONG frames);
LONG AacSeek(APTR dec, ULONG ms);
VOID AacClose(APTR dec);

#endif
