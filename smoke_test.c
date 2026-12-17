/*
 * smoke_test.c - minimal C99 smoke test for SQLite + the sqlite-vec extension.
 *
 * Creates an on-disk database, loads sqlite-vec at runtime, creates a vec0
 * virtual table, inserts a few vectors and runs a KNN query.
 *
 * Build (gcc or tcc):
 *   cc -std=c99 -Wall -Wextra -o smoke_test smoke_test.c -lsqlite3
 *   tcc -o smoke_test smoke_test.c -lsqlite3
 *
 * Run:
 *   ./smoke_test [path/to/vec0] [db-file]
 *
 * The extension path defaults to the SQLITE_VEC_PATH environment variable,
 * then to the copy shipped with the sqlite-vec Python package.
 */
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>

#define DEFAULT_VEC_PATH \
    "/usr/local/lib/python3.13/dist-packages/sqlite_vec/vec0"
#define DEFAULT_DB_PATH "smoke_test.db"

static int fail(sqlite3 *db, const char *what)
{
    fprintf(stderr, "FAIL: %s: %s\n", what, db ? sqlite3_errmsg(db) : "?");
    sqlite3_close(db);
    return EXIT_FAILURE;
}

int main(int argc, char **argv)
{
    const char *env = getenv("SQLITE_VEC_PATH");
    const char *vec_path = argc > 1 ? argv[1] : (env ? env : DEFAULT_VEC_PATH);
    const char *db_path = argc > 2 ? argv[2] : DEFAULT_DB_PATH;
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    char *err = NULL;
    int rc, rows = 0;

    remove(db_path); /* start from a fresh file each run */

    if (sqlite3_open(db_path, &db) != SQLITE_OK)
        return fail(db, "open database");

    /* Enable extension loading through the C API only (not SQL load_extension). */
    if (sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION, 1, NULL)
        != SQLITE_OK)
        return fail(db, "enable extension loading");

    if (sqlite3_load_extension(db, vec_path, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "FAIL: load %s: %s\n", vec_path, err ? err : "?");
        sqlite3_free(err);
        sqlite3_close(db);
        return EXIT_FAILURE;
    }

    /* 1. Versions */
    if (sqlite3_prepare_v2(db, "SELECT sqlite_version(), vec_version()", -1,
                           &stmt, NULL) != SQLITE_OK)
        return fail(db, "prepare version query");
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return fail(db, "step version query");
    }
    printf("sqlite %s, sqlite-vec %s\n",
           (const char *)sqlite3_column_text(stmt, 0),
           (const char *)sqlite3_column_text(stmt, 1));
    sqlite3_finalize(stmt);

    /* 2. Schema + data */
    rc = sqlite3_exec(db,
        "CREATE VIRTUAL TABLE items USING vec0(embedding float[4]);"
        "INSERT INTO items(rowid, embedding) VALUES"
        "  (1, '[0.1, 0.1, 0.1, 0.1]'),"
        "  (2, '[0.2, 0.2, 0.2, 0.2]'),"
        "  (3, '[0.3, 0.3, 0.3, 0.3]'),"
        "  (4, '[0.4, 0.4, 0.4, 0.4]'),"
        "  (5, '[0.5, 0.5, 0.5, 0.5]');",
        NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "FAIL: create/insert: %s\n", err ? err : "?");
        sqlite3_free(err);
        sqlite3_close(db);
        return EXIT_FAILURE;
    }

    /* 3. KNN query: 3 nearest neighbours of [0.3, 0.3, 0.3, 0.3] */
    if (sqlite3_prepare_v2(db,
            "SELECT rowid, distance FROM items"
            " WHERE embedding MATCH ? AND k = 3"
            " ORDER BY distance",
            -1, &stmt, NULL) != SQLITE_OK)
        return fail(db, "prepare KNN query");
    sqlite3_bind_text(stmt, 1, "[0.3, 0.3, 0.3, 0.3]", -1, SQLITE_STATIC);

    printf("KNN results (rowid, distance):\n");
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        printf("  %lld  %.6f\n",
               (long long)sqlite3_column_int64(stmt, 0),
               sqlite3_column_double(stmt, 1));
        rows++;
    }
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE)
        return fail(db, "step KNN query");

    sqlite3_close(db);

    if (rows != 3) {
        fprintf(stderr, "FAIL: expected 3 rows, got %d\n", rows);
        return EXIT_FAILURE;
    }
    printf("PASS (database: %s)\n", db_path);
    return EXIT_SUCCESS;
}
