/* test_example_ext.c - load ext/example as a real extension and call its functions. */
#include "db.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The Makefile sets EXT_DIR to build/<mode>, where the extensions of the same mode are. */
static const char *extension_path(void)
{
    static char path[256];
    const char *dir = getenv("EXT_DIR");
    int written = snprintf(path, sizeof(path), "%s/example", dir != NULL ? dir : "build/fast");
    return written > 0 && (size_t)written < sizeof(path) ? path : "build/fast/example";
}

/* Run a one-row, one-column query and copy the text result into out. */
static int query_text(sqlite3 *db, const char *sql, char *out, size_t out_size)
{
    sqlite3_stmt *stmt = NULL;
    int rc = -1;
    if (db_prepare(db, sql, &stmt) != 0) {
        goto cleanup;
    }
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        goto cleanup;
    }
    const char *text = (const char *)sqlite3_column_text(stmt, 0);
    size_t len = text != NULL ? strlen(text) : 0;
    if (text == NULL || len >= out_size) {
        goto cleanup;
    }
    memcpy(out, text, len + 1);
    rc = 0;

cleanup:
    sqlite3_finalize(stmt);
    return rc;
}

static void test_functions(void)
{
    sqlite3 *db = NULL;
    char out[64];
    REQUIRE(db_open(":memory:", &db) == 0);
    REQUIRE(db_load_extension(db, extension_path()) == 0);

    CHECK(query_text(db, "SELECT example_version()", out, sizeof(out)) == 0);
    CHECK(strcmp(out, "0.1.0") == 0);
    CHECK(query_text(db, "SELECT example_word_count('  one two\tthree ')", out, sizeof(out)) == 0);
    CHECK(strcmp(out, "3") == 0);
    CHECK(query_text(db, "SELECT example_repeat('ab', 3)", out, sizeof(out)) == 0);
    CHECK(strcmp(out, "ababab") == 0);
    CHECK(query_text(db, "SELECT example_repeat('ab', 0) = ''", out, sizeof(out)) == 0);
    CHECK(strcmp(out, "1") == 0);
    CHECK(query_text(db, "SELECT example_word_count(NULL) IS NULL", out, sizeof(out)) == 0);
    CHECK(strcmp(out, "1") == 0);
    CHECK(query_text(db, "SELECT example_repeat('ab', -1)", out, sizeof(out)) == -1);

    sqlite3_close(db);
}

int main(void)
{
    RUN(test_functions);
    return test_summary();
}
