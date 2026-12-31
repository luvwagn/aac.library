/* ambaac.library's calls for gcc (written from aac_lib.sfd as sfdc would
 * make them). MIT, (c) 2026 Brian King. */
#ifndef _INLINE_AMBAAC_H
#define _INLINE_AMBAAC_H

#ifndef __INLINE_MACROS_H
#include <inline/macros.h>
#endif

#ifndef AMBAAC_BASE_NAME
#define AMBAAC_BASE_NAME AacBase
#endif

#define AacOpen(___name, ___hook, ___handle, ___flags, ___info) \
      LP5(0x1e, APTR, AacOpen , STRPTR, ___name, a0, struct Hook *, ___hook, a1, APTR, ___handle, a2, ULONG, ___flags, d0, struct AacStreamInfo *, ___info, a3,\
      , AMBAAC_BASE_NAME)

#define AacRead(___dec, ___buffer, ___frames) \
      LP3(0x24, LONG, AacRead , APTR, ___dec, a0, WORD *, ___buffer, a1, LONG, ___frames, d0,\
      , AMBAAC_BASE_NAME)

#define AacSeek(___dec, ___ms) \
      LP2(0x2a, LONG, AacSeek , APTR, ___dec, a0, ULONG, ___ms, d0,\
      , AMBAAC_BASE_NAME)

#define AacClose(___dec) \
      LP1NR(0x30, AacClose , APTR, ___dec, a0,\
      , AMBAAC_BASE_NAME)

#endif /* !_INLINE_AMBAAC_H */
