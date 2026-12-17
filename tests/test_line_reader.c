/* test_line_reader.c - tests for line_reader.h. */
#include "line_reader.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { LONG_LINE_LEN = 10000 };

/* Write content to a new temporary file; returns its path in path_out (caller unlinks). */
static int write_temp_file(const char *content, size_t len, char *path_out, size_t path_size)
{
    const char template_path[] = "/tmp/line_reader_test_XXXXXX";
    if (path_size < sizeof(template_path)) {
        return -1;
    }
    memcpy(path_out, template_path, sizeof(template_path));
    int fd = mkstemp(path_out);
    if (fd < 0) {
        return -1;
    }
    ssize_t written = write(fd, content, len);
    (void)close(fd);
    return written == (ssize_t)len ? 0 : -1;
}

static void test_line_endings(void)
{
    const char content[] = "first\nsecond\r\n\nlast without newline";
    char path[64];
    REQUIRE(write_temp_file(content, strlen(content), path, sizeof(path)) == 0);

    struct line_reader reader;
    REQUIRE(line_reader_open(&reader, path) == 0);
    const char *expected[] = {"first", "second", "", "last without newline"};
    char *line = NULL;
    size_t len = 0;
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        CHECK(line_reader_next(&reader, &line, &len) == 1);
        CHECK(len == strlen(expected[i]));
        CHECK(strcmp(line, expected[i]) == 0);
        CHECK(reader.line_number == i + 1);
    }
    CHECK(line_reader_next(&reader, &line, &len) == 0);
    line_reader_close(&reader);
    line_reader_close(&reader); /* second close is harmless */
    (void)unlink(path);
}

static void test_long_line_grows_single_buffer(void)
{
    char *content = malloc(LONG_LINE_LEN + 3);
    REQUIRE(content != NULL);
    memset(content, 'a', LONG_LINE_LEN);
    memcpy(content + LONG_LINE_LEN, "\nb", 3);
    char path[64];
    int written = write_temp_file(content, LONG_LINE_LEN + 2, path, sizeof(path));
    free(content);
    REQUIRE(written == 0);

    struct line_reader reader;
    REQUIRE(line_reader_open(&reader, path) == 0);
    char *line = NULL;
    size_t len = 0;
    CHECK(line_reader_next(&reader, &line, &len) == 1);
    CHECK(len == LONG_LINE_LEN);
    CHECK(line == reader.buffer); /* a view into getline()'s buffer, not a copy */
    CHECK(line_reader_next(&reader, &line, &len) == 1);
    CHECK(len == 1 && line[0] == 'b');
    CHECK(line == reader.buffer); /* the same buffer is reused for the next line */
    line_reader_close(&reader);
    CHECK(reader.buffer == NULL);
    (void)unlink(path);
}

static void test_missing_file(void)
{
    struct line_reader reader;
    CHECK(line_reader_open(&reader, "/nonexistent/file.txt") == -1);
    line_reader_close(&reader);
}

int main(void)
{
    RUN(test_line_endings);
    RUN(test_long_line_grows_single_buffer);
    RUN(test_missing_file);
    return test_summary();
}
