
#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    void *memory;
    size_t len;
} Block;

typedef struct LL {
    Block data;
    Block key;
    struct LL *next;
} LL;

typedef struct {
    LL **table;
    size_t capacity;
    size_t load;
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
 * ALso provides best effort resizing.
 *
 * Returns 0 on success and -1 on allocation failure.
 */
int insert(HashMap *map, const char *key, size_t key_len, const void *value, size_t len);

/*
 * Retrieves the value associated with a key.
 *
 * Returns NULL if the key does not exist.
 * An empty value returns a valid Block with length zero.
 *
 * The returned Block and its buffer are owned by the map.
 * The caller must not modify or free either.
 *
 * The returned pointer becomes invalid when the entry is
 * updated, deleted, or the map is destroyed.
 */
const Block *fetch(const HashMap *map, const char *key, size_t len);

/*
 * Returns true if the key exists, including keys
 * associated with empty values.
 */
bool exists(const HashMap *map, const char *key, size_t len);

/*
 * Removes a key-value pair and frees its associated memory.
 *
 * Returns 0 on success and -1 if the key does not exist.
 */
int evict(HashMap *map, const char *key, size_t len);

/*
 * Releases the map and all memory owned by it.
 * Accepts NULL.
 *
 * The caller must not use the map after destruction.
 */
void destroy_ht(HashMap *map);

/*
 * Creates an empty hash map with the specified capacity.
 * Capacity must be a nonzero power of two.
 *
 * Returns NULL on invalid capacity or allocation failure.
 */
HashMap *init_ht_size(size_t capacity);

#endif
