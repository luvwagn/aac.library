/* ambaac.library: the few AAR names ambaudio's track reader (src/aac.c,
 * mp4.c, io.c, as ambaudio has them) uses, served here by the library's own
 * file access (src/ambaac.c: a DOS file or the program's hook) instead of
 * AAR's file calls. MIT, (c) 2026 Brian King. */
#ifndef AAC68K_AAR_APP_H
#define AAC68K_AAR_APP_H

#include <stdint.h>

#define AAR_OK          0
#define AAR_E_INVAL    -2
#define AAR_E_NOMEM    -3
#define AAR_E_IO       -1
#define AAR_E_NOENT    -5

#define AAR_FILE_READ   1u
#define AAR_SEEK_SET    0
#define AAR_SEEK_CUR    1
#define AAR_SEEK_END    2

int aar_file_open(const char *path, uint32_t flags);
int aar_file_read(int fd, void *buf, uint32_t n, uint32_t *got);
int aar_file_seek(int fd, int64_t off, int whence, int64_t *pos);
int aar_file_close(int fd);

#endif
