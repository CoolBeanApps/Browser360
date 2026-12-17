#ifndef B360_UPDATES_H
#define B360_UPDATES_H

#include <stddef.h>

/* Checks public release metadata only; it never downloads on a check. */
int b360_updates_check(char *status, size_t capacity);
/* Returns 1 if the published release list contains a newer semantic version. */
int b360_updates_find_newer(const char *json, const char *installed,
                            char *version, size_t capacity);

#endif
