/*
 * vecdemo.c - load vectors into a sqlite-vec table and run KNN queries.
 *
 *   vecdemo load DB FILE         FILE ("-" = stdin) has lines: id<TAB>label<TAB>[v1, v2, ...]
 *   vecdemo query DB K VECTOR    print the K rows nearest to VECTOR, e.g. '[0.3, 0.3]'
 *
 * Shows the template's patterns end to end: getline() through line_reader with
 * in-place parsing (no copies), one transaction with a reused prepared
 * statement, single-exit cleanup, and an arena for query results that must
 * outlive sqlite3_step().
 */
#include "arena.h"
#include "common.h"
#include "db.h"
#include "line_reader.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_K = 1000, SQL_BUFFER_SIZE = 256 };

/* One input line, split in place: label and vector point into the line buffer. */
struct record {
    sqlite3_int64 id;
    const char *label;
    const char *vector;
};

/* One query result, copied into an arena because column pointers die at the next step. */
struct result {
    sqlite3_int64 id;
    double distance;
    const char *label;
};

static void usage(const char *program)
{
    assert(program != NULL);
    assert(program[0] != '\0');

    (void)fprintf(stderr,
                  "usage:\n"
                  "  %s load DB FILE        lines: id<TAB>label<TAB>[v1, v2, ...]\n"
                  "  %s query DB K VECTOR   K nearest rows to VECTOR\n",
                  program, program);
}

/* Cut text at its first tab: the tab becomes NUL. Returns the text after it, or NULL if none. */
static char *split_at_tab(char *text)
{
    assert(text != NULL);

    size_t tab = strcspn(text, "\t");
    if (text[tab] == '\0') {
        return NULL;
    }
    text[tab] = '\0';
    assert(strlen(text) == tab);
    return text + tab + 1;
}

/* Split "id\tlabel\tvector" in place. Returns 0, or -1 if the line is malformed. */
static int parse_record(char *line, struct record *record)
{
    assert(line != NULL);
    assert(record != NULL);

    char *label = split_at_tab(line);
    char *vector = label != NULL ? split_at_tab(label) : NULL;
    if (vector == NULL) {
        return -1;
    }

    char *end = NULL;
    errno = 0;
    long long id = strtoll(line, &end, 10);
    if (errno != 0 || end == line || *end != '\0') {
        return -1;
    }
    record->id = id;
    record->label = label;
    record->vector = vector;
    return 0;
}

/* Parse a decimal integer in [min, max]. Returns 0, or -1 if invalid. */
static int parse_int(const char *text, long min, long max, long *value)
{
    assert(text != NULL && value != NULL);
    assert(min <= max);

    char *end = NULL;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || parsed < min || parsed > max) {
        return -1;
    }
    *value = parsed;
    return 0;
}

/* Create the items table sized for first_vector and prepare the INSERT statement. */
static int prepare_table(sqlite3 *db, const char *first_vector, sqlite3_stmt **insert)
{
    assert(db != NULL && first_vector != NULL);
    assert(insert != NULL && *insert == NULL);

    int rc = -1;
    sqlite3_stmt *length_query = NULL;
    char sql[SQL_BUFFER_SIZE];

    if (db_prepare(db, "SELECT vec_length(?)", &length_query) != 0) {
        goto cleanup;
    }
    (void)sqlite3_bind_text(length_query, 1, first_vector, -1, SQLITE_STATIC);
    if (sqlite3_step(length_query) != SQLITE_ROW) {
        log_error("invalid vector %s: %s", first_vector, sqlite3_errmsg(db));
        goto cleanup;
    }
    int dimensions = sqlite3_column_int(length_query, 0);

    int written = snprintf(sql, sizeof(sql),
                           "CREATE VIRTUAL TABLE IF NOT EXISTS items"
                           " USING vec0(embedding float[%d], +label text)",
                           dimensions);
    assert(written > 0 && (size_t)written < sizeof(sql));
    if (db_exec(db, sql) != 0) {
        goto cleanup;
    }
    if (db_prepare(db, "INSERT INTO items(rowid, embedding, label) VALUES (?, ?, ?)", insert) !=
        0) {
        goto cleanup;
    }
    rc = 0;

cleanup:
    sqlite3_finalize(length_query);
    return rc;
}

/* Bind a record to the reusable INSERT statement, run it and reset it. */
static int insert_record(sqlite3 *db, sqlite3_stmt *insert, const struct record *record)
{
    assert(db != NULL && insert != NULL);
    assert(record != NULL && record->label != NULL && record->vector != NULL);

    /* SQLITE_STATIC is safe: the line buffer is unchanged until the statement is reset below. */
    (void)sqlite3_bind_int64(insert, 1, record->id);
    (void)sqlite3_bind_text(insert, 2, record->vector, -1, SQLITE_STATIC);
    (void)sqlite3_bind_text(insert, 3, record->label, -1, SQLITE_STATIC);
    int step = sqlite3_step(insert);
    (void)sqlite3_reset(insert);
    if (step != SQLITE_DONE) {
        log_error("insert id %lld: %s", (long long)record->id, sqlite3_errmsg(db));
        return -1;
    }
    return 0;
}

/* Insert every record from reader. Creates the table from the first record. */
static int insert_lines(sqlite3 *db, struct line_reader *reader, const char *input_path,
                        size_t *loaded)
{
    assert(db != NULL && reader != NULL);
    assert(input_path != NULL && loaded != NULL);

    int rc = -1;
    sqlite3_stmt *insert = NULL;
    char *line = NULL;
    size_t len = 0;
    int status = 0;

    while ((status = line_reader_next(reader, &line, &len)) == 1) {
        if (len == 0 || line[0] == '#') {
            continue;
        }
        struct record record;
        if (parse_record(line, &record) != 0) {
            log_error("%s:%zu: expected id<TAB>label<TAB>[vector]", input_path,
                      reader->line_number);
            goto cleanup;
        }
        if (insert == NULL && prepare_table(db, record.vector, &insert) != 0) {
            goto cleanup;
        }
        if (insert_record(db, insert, &record) != 0) {
            goto cleanup;
        }
        (*loaded)++;
    }
    if (status < 0) {
        log_error("read %s: %s", input_path, strerror(errno));
        goto cleanup;
    }
    rc = 0;

cleanup:
    sqlite3_finalize(insert);
    return rc;
}

static int load(const char *db_path, const char *input_path)
{
    assert(db_path != NULL);
    assert(input_path != NULL);

    int rc = -1;
    sqlite3 *db = NULL;
    struct line_reader reader = {0};
    int in_transaction = 0;
    size_t loaded = 0;

    if (db_open(db_path, &db) != 0 || db_load_extension(db, db_vec_path(NULL)) != 0) {
        goto cleanup;
    }
    if (line_reader_open(&reader, input_path) != 0) {
        log_error("open %s: %s", input_path, strerror(errno));
        goto cleanup;
    }
    if (db_exec(db, "BEGIN") != 0) {
        goto cleanup;
    }
    in_transaction = 1;
    if (insert_lines(db, &reader, input_path, &loaded) != 0 || db_exec(db, "COMMIT") != 0) {
        goto cleanup;
    }
    in_transaction = 0;
    (void)printf("loaded %zu rows into %s\n", loaded, db_path);
    rc = 0;

cleanup:
    if (in_transaction) {
        (void)db_exec(db, "ROLLBACK");
    }
    line_reader_close(&reader);
    sqlite3_close(db);
    return rc;
}

static void print_results(const struct result *results, size_t count)
{
    assert(results != NULL || count == 0);

    int label_width = (int)strlen("label");
    for (size_t i = 0; i < count; i++) {
        int width = (int)strlen(results[i].label);
        label_width = width > label_width ? width : label_width;
    }
    (void)printf("%10s  %-*s  %s\n", "rowid", label_width, "label", "distance");
    for (size_t i = 0; i < count; i++) {
        (void)printf("%10lld  %-*s  %.6f\n", (long long)results[i].id, label_width,
                     results[i].label, results[i].distance);
    }
    assert(label_width >= (int)strlen("label"));
}

static int query(const char *db_path, const char *k_text, const char *vector)
{
    assert(db_path != NULL && k_text != NULL);
    assert(vector != NULL);

    int rc = -1;
    sqlite3 *db = NULL;
    sqlite3_stmt *knn = NULL;
    struct arena arena;
    arena_init(&arena, 0);

    long k = 0;
    if (parse_int(k_text, 1, MAX_K, &k) != 0) {
        log_error("K must be an integer from 1 to %d, got \"%s\"", MAX_K, k_text);
        goto cleanup;
    }
    if (db_open(db_path, &db) != 0 || db_load_extension(db, db_vec_path(NULL)) != 0) {
        goto cleanup;
    }
    if (db_prepare(db,
                   "SELECT rowid, distance, label FROM items"
                   " WHERE embedding MATCH ? AND k = ? ORDER BY distance",
                   &knn) != 0) {
        goto cleanup;
    }
    (void)sqlite3_bind_text(knn, 1, vector, -1, SQLITE_STATIC);
    (void)sqlite3_bind_int(knn, 2, (int)k);

    struct result *results = arena_calloc(&arena, (size_t)k, sizeof(*results));
    if (results == NULL) {
        log_error("out of memory");
        goto cleanup;
    }
    size_t count = 0;
    int step = 0;
    while ((step = sqlite3_step(knn)) == SQLITE_ROW) {
        assert(count < (size_t)k); /* sqlite-vec returns at most k rows */
        const char *label = (const char *)sqlite3_column_text(knn, 2);
        size_t label_len = (size_t)sqlite3_column_bytes(knn, 2);
        results[count].id = sqlite3_column_int64(knn, 0);
        results[count].distance = sqlite3_column_double(knn, 1);
        results[count].label = arena_strndup(&arena, label != NULL ? label : "", label_len);
        if (results[count].label == NULL) {
            log_error("out of memory");
            goto cleanup;
        }
        count++;
    }
    if (step != SQLITE_DONE) {
        log_error("query: %s", sqlite3_errmsg(db));
        goto cleanup;
    }
    print_results(results, count);
    rc = 0;

cleanup:
    sqlite3_finalize(knn);
    sqlite3_close(db);
    arena_free(&arena);
    return rc;
}

int main(int argc, char **argv)
{
    assert(argc >= 1);
    assert(argv != NULL && argv[0] != NULL);

    if (argc == 4 && strcmp(argv[1], "load") == 0) {
        return load(argv[2], argv[3]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (argc == 5 && strcmp(argv[1], "query") == 0) {
        return query(argv[2], argv[3], argv[4]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    usage(argv[0]);
    return 2;
}
