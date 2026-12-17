#ifndef B360_UPDATER_CORE_H
#define B360_UPDATER_CORE_H
#include <stddef.h>

/* root is the application directory, with a trailing slash or backslash. */
typedef void (*B360UpdateProgress)(const char *phase, unsigned done, unsigned total, void *opaque);
int b360_apply_update(const char *root, char *status, size_t capacity,
                      B360UpdateProgress progress, void *opaque);
int b360_recover_update(const char *root, char *status, size_t capacity,
                        B360UpdateProgress progress, void *opaque);

#endif
