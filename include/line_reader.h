/*
 * line_reader.h - read a text file one line at a time with POSIX getline().
 *
 * Ownership: getline() owns and grows a single heap buffer (malloc/realloc).
 * The reader keeps that one buffer for every line and frees it once in
 * line_reader_close(). Each line returned by line_reader_next() is a view into
 * that buffer, valid only until the next call. Nothing is copied: if you need a
 * line (or part of it) later, copy just that part, e.g. with arena_strndup().
 * The caller may modify the returned line in place (e.g. split it on tabs).
 *
 *     struct line_reader reader;
 *     if (line_reader_open(&reader, path) != 0) { ... }
 *     char *line; size_t len; int status;
 *     while ((status = line_reader_next(&reader, &line, &len)) == 1) { ... }
 *     line_reader_close(&reader);
 *     if (status < 0) { ... read error ... }
 */
#ifndef LINE_READER_H
#define LINE_READER_H

#include <stddef.h>
#include <stdio.h>

struct line_reader {
    FILE *file;
    char *buffer;       /* getline()'s buffer; owned, freed in line_reader_close() */
    size_t buffer_size; /* getline()'s capacity for buffer */
    size_t line_number; /* 1-based number of the line last returned */
    int owns_file;      /* 0 for stdin */
};

/* Open path for reading ("-" means stdin). Returns 0, or -1 with errno set. */
int line_reader_open(struct line_reader *reader, const char *path);

/*
 * Read the next line without its "\n" or "\r\n".
 * Returns 1 with *line and *len set, 0 at end of file, or -1 on a read error.
 */
int line_reader_next(struct line_reader *reader, char **line, size_t *len);

/* Free the buffer and close the file (not stdin). Safe to call twice. */
void line_reader_close(struct line_reader *reader);

#endif /* LINE_READER_H */
