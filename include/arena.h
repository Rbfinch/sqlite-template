/*
 * arena.h - single-threaded bump allocator for memory that shares one lifetime.
 *
 * Allocate many small objects, then release them all at once with arena_free()
 * (or recycle the memory with arena_reset()). There is no per-object free.
 *
 *     struct arena arena;
 *     arena_init(&arena, 0);
 *     char *name = arena_strndup(&arena, line, len);
 *     ...
 *     arena_free(&arena);
 *
 * Every allocation is aligned to ARENA_ALIGNMENT bytes, which suits any C99
 * object type. Allocation functions return NULL when memory runs out.
 */
#ifndef ARENA_H
#define ARENA_H

#include <stddef.h>

enum {
    ARENA_ALIGNMENT = 16,
    ARENA_DEFAULT_CHUNK_SIZE = 64 * 1024,
    ARENA_MAX_CHUNK_SIZE = 16 * 1024 * 1024,
};

struct arena_chunk; /* private to arena.c */

struct arena {
    struct arena_chunk *head; /* most recent chunk; allocations come from here */
    size_t next_chunk_size;   /* capacity of the next chunk; doubles up to the max */
};

/* Prepare an empty arena. chunk_size 0 means ARENA_DEFAULT_CHUNK_SIZE. No memory is allocated yet.
 */
void arena_init(struct arena *arena, size_t chunk_size);

/* Allocate size bytes (uninitialised). */
void *arena_alloc(struct arena *arena, size_t size);

/* Allocate count * size bytes, zero-filled. Returns NULL on overflow. */
void *arena_calloc(struct arena *arena, size_t count, size_t size);

/* Copy len bytes of text and add a terminating NUL. */
char *arena_strndup(struct arena *arena, const char *text, size_t len);

/* Forget every allocation but keep the newest chunk for reuse. */
void arena_reset(struct arena *arena);

/* Release all memory. The arena can be reused after arena_init(). */
void arena_free(struct arena *arena);

#endif /* ARENA_H */
