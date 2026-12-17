/*
 * db.h - thin helpers around the SQLite C API.
 *
 * These only remove repetition (error reporting, extension loading); use the
 * sqlite3_* API directly for everything else. Every function returns 0 on
 * success or -1 after printing the SQLite error message with log_error().
 */
#ifndef DB_H
#define DB_H

#include <sqlite3.h>

/*
 * Open (or create) the database at path and allow extensions to be loaded
 * through the C API only (SQL load_extension() stays disabled).
 * On failure *db is NULL. Close with sqlite3_close().
 */
int db_open(const char *path, sqlite3 **db);

/* Load a loadable extension, e.g. db_vec_path(NULL) or "build/debug/example". */
int db_load_extension(sqlite3 *db, const char *path);

/* Run one or more SQL statements that return no rows needed by the caller. */
int db_exec(sqlite3 *db, const char *sql);

/* Prepare a single statement. Finalize with sqlite3_finalize(). */
int db_prepare(sqlite3 *db, const char *sql, sqlite3_stmt **stmt);

/*
 * Path of the sqlite-vec extension: override if not NULL, else the
 * SQLITE_VEC_PATH environment variable, else the path found at build time.
 */
const char *db_vec_path(const char *override);

#endif /* DB_H */
