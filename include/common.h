/*
 * common.h - small helpers shared by every module.
 *
 * Build flags (set by the Makefile, not here): -std=c99 -D_POSIX_C_SOURCE=200809L
 */
#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>

/* Number of elements in a true array (not a pointer). */
#define ARRAY_LEN(array) (sizeof(array) / sizeof((array)[0]))

/* Mark a parameter as intentionally unused. */
#define UNUSED(x) ((void)(x))

#if defined(__GNUC__) || defined(__clang__)
#define PRINTF_LIKE(fmt_index, args_index) __attribute__((format(printf, fmt_index, args_index)))
#else
#define PRINTF_LIKE(fmt_index, args_index)
#endif

/* Print "error: <message>\n" to stderr. */
void log_error(const char *fmt, ...) PRINTF_LIKE(1, 2);

#endif /* COMMON_H */
