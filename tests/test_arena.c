/* test_arena.c - tests for arena.h. */
#include "arena.h"
#include "test.h"

#include <stdint.h>
#include <string.h>

static void test_alignment_and_distinct_pointers(void)
{
    struct arena arena;
    arena_init(&arena, 0);

    char *a = arena_alloc(&arena, 1);
    char *b = arena_alloc(&arena, 3);
    char *c = arena_alloc(&arena, 0);
    REQUIRE(a != NULL && b != NULL && c != NULL);
    CHECK(a != b && b != c);
    CHECK((uintptr_t)a % ARENA_ALIGNMENT == 0);
    CHECK((uintptr_t)b % ARENA_ALIGNMENT == 0);
    CHECK((uintptr_t)c % ARENA_ALIGNMENT == 0);

    arena_free(&arena);
}

static void test_grows_past_one_chunk(void)
{
    struct arena arena;
    arena_init(&arena, 64);

    for (int i = 0; i < 1000; i++) {
        int *value = arena_alloc(&arena, sizeof(*value));
        REQUIRE(value != NULL);
        *value = i;
    }
    char *big = arena_alloc(&arena, 1 << 20); /* larger than any chunk so far */
    REQUIRE(big != NULL);
    memset(big, 'x', 1 << 20);

    arena_free(&arena);
    CHECK(arena.head == NULL);
}

static void test_strndup_and_calloc(void)
{
    struct arena arena;
    arena_init(&arena, 0);

    const char *copy = arena_strndup(&arena, "hello world", 5);
    REQUIRE(copy != NULL);
    CHECK(strcmp(copy, "hello") == 0);

    const char *empty = arena_strndup(&arena, NULL, 0);
    REQUIRE(empty != NULL);
    CHECK(empty[0] == '\0');

    const int *zeros = arena_calloc(&arena, 8, sizeof(*zeros));
    REQUIRE(zeros != NULL);
    for (int i = 0; i < 8; i++) {
        CHECK(zeros[i] == 0);
    }
    CHECK(arena_calloc(&arena, SIZE_MAX, 2) == NULL); /* count * size overflows */

    arena_free(&arena);
}

static void test_reset_reuses_memory(void)
{
    struct arena arena;
    arena_init(&arena, 128);

    const char *first = arena_alloc(&arena, 16);
    REQUIRE(first != NULL);
    arena_reset(&arena);
    const char *again = arena_alloc(&arena, 16);
    CHECK(again == first);

    arena_free(&arena);
}

int main(void)
{
    RUN(test_alignment_and_distinct_pointers);
    RUN(test_grows_past_one_chunk);
    RUN(test_strndup_and_calloc);
    RUN(test_reset_reuses_memory);
    return test_summary();
}
