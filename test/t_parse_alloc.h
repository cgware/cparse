#ifndef T_PARSE_ALLOC_H
#define T_PARSE_ALLOC_H

#include "alloc.h"
#include "mem.h"

typedef struct {
	unsigned char *data;
	size_t capacity;
	size_t used;
} parse_storage_t;

static void *parse_alloc(alloc_t *alloc, size_t size)
{
	parse_storage_t *storage = alloc->priv;
	size_t alignment	 = _Alignof(max_align_t);
	size_t padding		 = (alignment - storage->used % alignment) % alignment;
	size_t available	 = storage->capacity - storage->used;
	if (padding > available || size > available - padding) {
		return NULL;
	}

	storage->used += padding;
	void *ptr = storage->data + storage->used;
	storage->used += size;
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
