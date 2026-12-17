/* arena.c - chunked bump allocator, see arena.h. */
#include "arena.h"

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct arena_chunk {
    struct arena_chunk *next; /* older chunk */
    size_t capacity;          /* bytes in data[] */
    size_t used;              /* bytes of data[] handed out, including padding */
    unsigned char data[];     /* C99 flexible array member */
};

static int is_power_of_two(size_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

/* Padding needed so that address + padding is a multiple of ARENA_ALIGNMENT. */
static size_t padding_for(const unsigned char *address)
{
    assert(address != NULL);
    assert(is_power_of_two(ARENA_ALIGNMENT));

    size_t misalignment = (size_t)((uintptr_t)address & (ARENA_ALIGNMENT - 1));
    return misalignment == 0 ? 0 : ARENA_ALIGNMENT - misalignment;
}

static struct arena_chunk *chunk_new(size_t capacity)
{
    assert(capacity > 0);
    assert(capacity <= SIZE_MAX - sizeof(struct arena_chunk));

    struct arena_chunk *chunk = malloc(sizeof(*chunk) + capacity);
    if (chunk == NULL) {
        return NULL;
    }
    chunk->next = NULL;
    chunk->capacity = capacity;
    chunk->used = 0;
    return chunk;
}

/* Try to carve size bytes from the head chunk; NULL if it does not fit. */
static void *take_from_head(struct arena *arena, size_t size)
{
    assert(arena != NULL);
    assert(size > 0);

    struct arena_chunk *chunk = arena->head;
    if (chunk == NULL) {
        return NULL;
    }
    assert(chunk->used <= chunk->capacity);

    size_t start = chunk->used + padding_for(chunk->data + chunk->used);
    if (start > chunk->capacity || size > chunk->capacity - start) {
        return NULL;
    }
    chunk->used = start + size;
    return chunk->data + start;
}

void arena_init(struct arena *arena, size_t chunk_size)
{
    assert(arena != NULL);

    arena->head = NULL;
    arena->next_chunk_size = chunk_size != 0 ? chunk_size : ARENA_DEFAULT_CHUNK_SIZE;

    assert(arena->next_chunk_size > 0);
}

void *arena_alloc(struct arena *arena, size_t size)
{
    assert(arena != NULL);
    assert(arena->next_chunk_size > 0);

    if (size == 0) {
        size = 1; /* every allocation gets a distinct address */
    }

    void *memory = take_from_head(arena, size);
    if (memory != NULL) {
        return memory;
    }

    /* Start a new chunk, large enough for this request plus worst-case padding. */
    if (size > SIZE_MAX - sizeof(struct arena_chunk) - ARENA_ALIGNMENT) {
        return NULL;
    }
    size_t capacity = arena->next_chunk_size;
    if (capacity < size + ARENA_ALIGNMENT) {
        capacity = size + ARENA_ALIGNMENT;
    }
    struct arena_chunk *chunk = chunk_new(capacity);
    if (chunk == NULL) {
        return NULL;
    }
    chunk->next = arena->head;
    arena->head = chunk;
    if (arena->next_chunk_size < ARENA_MAX_CHUNK_SIZE) {
        arena->next_chunk_size *= 2;
    }

    memory = take_from_head(arena, size);
    assert(memory != NULL); /* the fresh chunk was sized for this request */
    return memory;
}

void *arena_calloc(struct arena *arena, size_t count, size_t size)
{
    assert(arena != NULL);
    assert(size > 0);

    if (count != 0 && size > SIZE_MAX / count) {
        return NULL;
    }
    void *memory = arena_alloc(arena, count * size);
    if (memory != NULL) {
        memset(memory, 0, count * size);
    }
    return memory;
}

char *arena_strndup(struct arena *arena, const char *text, size_t len)
{
    assert(arena != NULL);
    assert(text != NULL || len == 0);

    if (len == SIZE_MAX) {
        return NULL;
    }
    char *copy = arena_alloc(arena, len + 1);
    if (copy == NULL) {
        return NULL;
    }
    if (len > 0) {
        memcpy(copy, text, len);
    }
    copy[len] = '\0';
    return copy;
}

void arena_reset(struct arena *arena)
{
    assert(arena != NULL);

    struct arena_chunk *keep = arena->head;
    if (keep == NULL) {
        return;
    }
    struct arena_chunk *chunk = keep->next;
    while (chunk != NULL) {
        struct arena_chunk *next = chunk->next;
        free(chunk);
        chunk = next;
    }
    keep->next = NULL;
    keep->used = 0;

    assert(arena->head == keep && keep->next == NULL);
}

void arena_free(struct arena *arena)
{
    assert(arena != NULL);

    struct arena_chunk *chunk = arena->head;
    while (chunk != NULL) {
        struct arena_chunk *next = chunk->next;
        free(chunk);
        chunk = next;
    }
    arena->head = NULL;

    assert(arena->head == NULL);
}
