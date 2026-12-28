
#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stddef.h>

typedef struct {
    void *memory;
    size_t len;
} Block;

typedef struct LL {
    Block *data;
    char *key;
    size_t len;
    struct LL *next;
} LL;

typedef struct {
    LL **table;
    size_t capacity;
} HashMap;

/*
 * Creates an empty hash map.
 * Returns NULL on allocation failure.
 */
HashMap *init_ht(void);

/*
 * Inserts or updates a key-value pair.
 *
 * The map owns independent copies of the key and value.
 * NULL buffers are permitted when their lengths are zero.
 *
 * Returns 0 on success and -1 on allocation failure.
 */
int insert(HashMap *map, const char *key, size_t key_len, const void *value, size_t len);

/*
 * Releases the map and all memory owned by it.
 * Accepts NULL.
 */
void destroy_ht(HashMap *map);

#endif
