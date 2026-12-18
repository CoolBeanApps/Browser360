#ifndef B360_COMPAT_H
#define B360_COMPAT_H

#ifndef MENU_PREVIEW
#include <stdarg.h>
#include <stdio.h>

/* The Xbox CRT predates C99 snprintf. Always terminate bounded messages. */
static int b360_snprintf(char *out, size_t capacity, const char *format, ...)
{
    int count;
    va_list args;
    if (!out || !capacity) return -1;
    va_start(args, format);
    count = vsnprintf(out, capacity, format, args);
    va_end(args);
    out[capacity - 1] = 0;
    return count;
}
#define snprintf b360_snprintf
#endif

#endif
