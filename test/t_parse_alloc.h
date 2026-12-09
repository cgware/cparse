#ifndef T_PARSE_ALLOC_H
#define T_PARSE_ALLOC_H

#include "alloc.h"
#include "mem.h"

/* Each slot provides native alignment for pointer, integer and floating-point values. */
typedef union {
	void *ptr;
	long long integer;
	long double real;
} parse_slot_t;

typedef struct {
	parse_slot_t *slots;
	size_t capacity;
	size_t used;
} parse_storage_t;

#define PARSE_STORAGE(_slots) ((parse_storage_t){.slots = (_slots), .capacity = sizeof(_slots) / sizeof((_slots)[0])})

static void *parse_alloc(alloc_t *alloc, size_t size)
{
	parse_storage_t *storage = alloc->priv;
	size_t count		 = size / sizeof(parse_slot_t) + (size % sizeof(parse_slot_t) != 0);
	if (count > storage->capacity - storage->used) {
		return NULL;
	}

	void *ptr = storage->slots + storage->used;
	storage->used += count;
	return ptr;
}

static int parse_realloc(alloc_t *alloc, void **ptr, size_t *old_size, size_t size)
{
	void *next = parse_alloc(alloc, size);
	if (next == NULL) {
		return 1;
	}

	if (*ptr != NULL) {
		mem_copy(next, size, *ptr, *old_size < size ? *old_size : size);
	}
	*ptr	  = next;
	*old_size = size;
	return 0;
}

#endif
