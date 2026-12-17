/* db.c - SQLite helpers, see db.h. */
#include "db.h"

#include "common.h"

#include <assert.h>
#include <stdlib.h>

/* Set by the Makefile from the sqlite-vec Python package; "vec0" falls back to the loader path. */
#ifndef VEC_DEFAULT_PATH
#define VEC_DEFAULT_PATH "vec0"
#endif

int db_open(const char *path, sqlite3 **db)
{
    assert(path != NULL);
    assert(db != NULL);

    int rc = -1;
    sqlite3 *handle = NULL;

    if (sqlite3_open(path, &handle) != SQLITE_OK) {
        log_error("open %s: %s", path, handle != NULL ? sqlite3_errmsg(handle) : "out of memory");
        goto cleanup;
    }
    if (sqlite3_db_config(handle, SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION, 1, NULL) != SQLITE_OK) {
        log_error("enable extension loading: %s", sqlite3_errmsg(handle));
        goto cleanup;
    }
    rc = 0;

cleanup:
    if (rc != 0) {
        sqlite3_close(handle); /* sqlite3_open() allocates a handle even when it fails */
        handle = NULL;
    }
    *db = handle;
    return rc;
}

int db_load_extension(sqlite3 *db, const char *path)
{
    assert(db != NULL);
    assert(path != NULL);

    char *message = NULL;
    if (sqlite3_load_extension(db, path, NULL, &message) != SQLITE_OK) {
        log_error("load extension %s: %s", path, message != NULL ? message : "unknown error");
        sqlite3_free(message);
        return -1;
    }
    return 0;
}

int db_exec(sqlite3 *db, const char *sql)
{
    assert(db != NULL);
    assert(sql != NULL);

    char *message = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &message) != SQLITE_OK) {
        log_error("%s", message != NULL ? message : sqlite3_errmsg(db));
        sqlite3_free(message);
        return -1;
    }
    return 0;
}

int db_prepare(sqlite3 *db, const char *sql, sqlite3_stmt **stmt)
{
    assert(db != NULL && sql != NULL);
    assert(stmt != NULL);

    if (sqlite3_prepare_v2(db, sql, -1, stmt, NULL) != SQLITE_OK) {
        log_error("prepare \"%s\": %s", sql, sqlite3_errmsg(db));
        *stmt = NULL;
        return -1;
    }
    return 0;
}

const char *db_vec_path(const char *override)
{
    if (override != NULL && override[0] != '\0') {
        return override;
    }
    const char *from_env = getenv("SQLITE_VEC_PATH");
    if (from_env != NULL && from_env[0] != '\0') {
        return from_env;
    }
    assert(VEC_DEFAULT_PATH[0] != '\0');
    return VEC_DEFAULT_PATH;
}
