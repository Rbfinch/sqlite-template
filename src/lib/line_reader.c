/* line_reader.c - getline()-based line reader, see line_reader.h. */
#include "line_reader.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

int line_reader_open(struct line_reader *reader, const char *path)
{
    assert(reader != NULL);
    assert(path != NULL);

    memset(reader, 0, sizeof(*reader));
    if (strcmp(path, "-") == 0) {
        reader->file = stdin;
        return 0;
    }
    reader->file = fopen(path, "r");
    if (reader->file == NULL) {
        return -1;
    }
    reader->owns_file = 1;
    return 0;
}

int line_reader_next(struct line_reader *reader, char **line, size_t *len)
{
    assert(reader != NULL && reader->file != NULL);
    assert(line != NULL && len != NULL);

    ssize_t read = getline(&reader->buffer, &reader->buffer_size, reader->file);
    if (read < 0) {
        return ferror(reader->file) ? -1 : 0;
    }

    size_t length = (size_t)read;
    if (length > 0 && reader->buffer[length - 1] == '\n') {
        length--;
    }
    if (length > 0 && reader->buffer[length - 1] == '\r') {
        length--;
    }
    reader->buffer[length] = '\0';
    reader->line_number++;

    *line = reader->buffer;
    *len = length;
    assert(length < reader->buffer_size);
    return 1;
}

void line_reader_close(struct line_reader *reader)
{
    assert(reader != NULL);

    free(reader->buffer);
    reader->buffer = NULL;
    reader->buffer_size = 0;
    if (reader->owns_file && reader->file != NULL) {
        (void)fclose(reader->file);
    }
    reader->file = NULL;
    reader->owns_file = 0;

    assert(reader->buffer == NULL && reader->file == NULL);
}
