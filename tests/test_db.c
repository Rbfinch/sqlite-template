/* test_db.c - tests for db.h and the sqlite-vec extension. */
#include "db.h"
#include "test.h"

#include <string.h>

static void test_open_failure_returns_null(void)
{
    sqlite3 *db = (sqlite3 *)1;
    CHECK(db_open("/nonexistent/dir/test.db", &db) == -1);
    CHECK(db == NULL);
}

static void test_vec_version(void)
{
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    REQUIRE(db_open(":memory:", &db) == 0);
    CHECK(db_load_extension(db, db_vec_path(NULL)) == 0);
    CHECK(db_prepare(db, "SELECT vec_version()", &stmt) == 0);
    CHECK(sqlite3_step(stmt) == SQLITE_ROW);
    const char *version = (const char *)sqlite3_column_text(stmt, 0);
    CHECK(version != NULL && version[0] == 'v');
    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

static void test_knn_query(void)
{
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    REQUIRE(db_open(":memory:", &db) == 0);
    CHECK(db_load_extension(db, db_vec_path(NULL)) == 0);
    CHECK(db_exec(db, "CREATE VIRTUAL TABLE items USING vec0(embedding float[4]);"
                      "INSERT INTO items(rowid, embedding) VALUES"
                      " (1, '[0.1, 0.1, 0.1, 0.1]'), (2, '[0.2, 0.2, 0.2, 0.2]'),"
                      " (3, '[0.3, 0.3, 0.3, 0.3]'), (4, '[0.4, 0.4, 0.4, 0.4]'),"
                      " (5, '[0.5, 0.5, 0.5, 0.5]');") == 0);
    CHECK(db_prepare(db,
                     "SELECT rowid, distance FROM items"
                     " WHERE embedding MATCH '[0.3, 0.3, 0.3, 0.3]' AND k = 3 ORDER BY distance",
                     &stmt) == 0);

    int rows = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        double distance = sqlite3_column_double(stmt, 1);
        if (rows == 0) {
            CHECK(sqlite3_column_int64(stmt, 0) == 3);
            CHECK(distance < 1e-6);
        } else {
            CHECK(distance > 0.19 && distance < 0.21);
        }
        rows++;
    }
    CHECK(rows == 3);
    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

static void test_exec_and_prepare_report_errors(void)
{
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = (sqlite3_stmt *)1;
    REQUIRE(db_open(":memory:", &db) == 0);
    CHECK(db_exec(db, "NOT SQL") == -1);
    CHECK(db_prepare(db, "SELECT * FROM missing_table", &stmt) == -1);
    CHECK(stmt == NULL);
    CHECK(db_load_extension(db, "/nonexistent/extension") == -1);
    sqlite3_close(db);
}

static void test_vec_path_override(void)
{
    CHECK(strcmp(db_vec_path("/custom/vec0"), "/custom/vec0") == 0);
    CHECK(db_vec_path(NULL)[0] != '\0');
}

int main(void)
{
    RUN(test_open_failure_returns_null);
    RUN(test_vec_version);
    RUN(test_knn_query);
    RUN(test_exec_and_prepare_report_errors);
    RUN(test_vec_path_override);
    return test_summary();
}
