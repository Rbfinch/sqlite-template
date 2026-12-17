/* common.c - shared helpers. */
#include "common.h"

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>

void log_error(const char *fmt, ...)
{
    assert(fmt != NULL);
    assert(fmt[0] != '\0');

    va_list args;
    va_start(args, fmt);
    (void)fputs("error: ", stderr);
    (void)vfprintf(stderr, fmt, args);
    (void)fputc('\n', stderr);
    va_end(args);
}
