/*
 * example.c - a minimal SQLite loadable extension to copy for new extensions.
 *
 * Functions:
 *   example_version()           -> text   static string (SQLITE_STATIC)
 *   example_word_count(text)    -> int    words separated by ASCII whitespace
 *   example_repeat(text, n)     -> text   text repeated n times (sqlite3_malloc'd result)
 *
 * Build: make ext   -> build/<mode>/example.so
 * Load:  sqlite3 :memory: '.load build/debug/example' "SELECT example_repeat('ab', 3)"
 *
 * Extensions are self-contained: they use only <sqlite3ext.h> and the C library,
 * and allocate with sqlite3_malloc64() so SQLite can free results with sqlite3_free().
 */
#include <sqlite3ext.h>
SQLITE_EXTENSION_INIT1

#include <assert.h>
#include <ctype.h>
#include <string.h>

#define EXAMPLE_VERSION "0.1.0"

enum { MAX_RESULT_BYTES = 1 << 20 };

static void example_version(sqlite3_context *context, int argc, sqlite3_value **argv)
{
    assert(context != NULL);
    assert(argc == 0);
    (void)argv;

    sqlite3_result_text(context, EXAMPLE_VERSION, -1, SQLITE_STATIC);
}

static void example_word_count(sqlite3_context *context, int argc, sqlite3_value **argv)
{
    assert(context != NULL && argv != NULL);
    assert(argc == 1);

    const unsigned char *text = sqlite3_value_text(argv[0]);
    if (text == NULL) {
        sqlite3_result_null(context); /* NULL in, NULL out */
        return;
    }
    sqlite3_int64 words = 0;
    int in_word = 0;
    for (const unsigned char *p = text; *p != '\0'; p++) {
        if (isspace(*p)) {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            words++;
        }
    }
    assert(words >= 0);
    sqlite3_result_int64(context, words);
}

static void example_repeat(sqlite3_context *context, int argc, sqlite3_value **argv)
{
    assert(context != NULL && argv != NULL);
    assert(argc == 2);

    const unsigned char *text = sqlite3_value_text(argv[0]);
    sqlite3_int64 times = sqlite3_value_int64(argv[1]);
    if (text == NULL || sqlite3_value_type(argv[1]) == SQLITE_NULL) {
        sqlite3_result_null(context);
        return;
    }
    if (times < 0) {
        sqlite3_result_error(context, "example_repeat: count must be >= 0", -1);
        return;
    }
    sqlite3_int64 len = sqlite3_value_bytes(argv[0]);
    if (len > 0 && times > MAX_RESULT_BYTES / len) {
        sqlite3_result_error_toobig(context);
        return;
    }
    sqlite3_int64 total = len * times;
    char *result = sqlite3_malloc64((sqlite3_uint64)total + 1);
    if (result == NULL) {
        sqlite3_result_error_nomem(context);
        return;
    }
    for (sqlite3_int64 i = 0; i < times; i++) {
        memcpy(result + i * len, text, (size_t)len);
    }
    result[total] = '\0';
    assert((sqlite3_int64)strlen(result) == total);
    /* Ownership passes to SQLite, which frees result with sqlite3_free(). */
    sqlite3_result_text64(context, result, (sqlite3_uint64)total, sqlite3_free, SQLITE_UTF8);
}

/*
 * Entry point. SQLite derives the name from the file name: example.so -> sqlite3_example_init.
 * Exported, so it is the one function without static linkage (declared first for
 * -Wmissing-prototypes).
 */
int sqlite3_example_init(sqlite3 *db, char **error_message, const sqlite3_api_routines *api);

int sqlite3_example_init(sqlite3 *db, char **error_message, const sqlite3_api_routines *api)
{
    assert(db != NULL);
    assert(api != NULL);
    (void)error_message;
    SQLITE_EXTENSION_INIT2(api);

    const int flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS;
    int rc =
        sqlite3_create_function(db, "example_version", 0, flags, NULL, example_version, NULL, NULL);
    if (rc == SQLITE_OK) {
        rc = sqlite3_create_function(db, "example_word_count", 1, flags, NULL, example_word_count,
                                     NULL, NULL);
    }
    if (rc == SQLITE_OK) {
        rc = sqlite3_create_function(db, "example_repeat", 2, flags, NULL, example_repeat, NULL,
                                     NULL);
    }
    return rc;
}
