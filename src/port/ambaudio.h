/* ambaac.library: the codes of ambaudio's protocol (include/ambaudio.h in
 * aarambaudio) that its track reader returns. MIT, (c) 2026 Brian King. */
#ifndef AAC68K_AMBAUDIO_H
#define AAC68K_AMBAUDIO_H

#define AMB_CODEC_NONE 0u
#define AMB_CODEC_AAC  1u

#define AMB_E_FORMAT   -100 /* not a format this decodes */
#define AMB_E_CORRUPT  -101 /* broken file */
#define AMB_E_DECODE   -102 /* the decoder gave up */

#endif
