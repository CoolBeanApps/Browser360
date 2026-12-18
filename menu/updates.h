#ifndef B360_UPDATES_H
#define B360_UPDATES_H

#include <stddef.h>

typedef struct {
    char version[48];
    char tag[48];
    char url[256];
    char sha256[65];
    unsigned size;
} B360Release;

/* Returns 1 for a downloadable newer release, 0 for none, -1 for an error. */
int b360_updates_check(B360Release *release, char *status, size_t capacity);
int b360_updates_find_release(const char *json, const char *installed, B360Release *out);
/* Returns 1 if the published release list contains a newer semantic version. */
int b360_updates_find_newer(const char *json, const char *installed,
                            char *version, size_t capacity);

#endif
