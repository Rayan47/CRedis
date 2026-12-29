#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "hashtable.h"

#define START_SIZE 32
#define RESIZE_FACTOR 2
#define MAX_LOAD_FACTOR 0.75

static void free_block(Block *block);
static void free_LL(LL *node);
static double load_factor(const HashMap *map);
static void insert_node(LL **table, LL *node, size_t index);
static LL **resize_table(LL **table, size_t target_capacity, size_t curr_capacity);
static size_t calc_index(const void *key, size_t len, size_t capacity);

HashMap *init_ht_size(size_t capacity)
{
    if (capacity == 0 || (capacity & (capacity - 1)) != 0) {
        return NULL;
    }
    LL **array = calloc(capacity, sizeof(*array));
    if (array == NULL) {
        perror("calloc array");
        return NULL;
    }

    HashMap *map = malloc(sizeof(*map));
    if (map == NULL) {
        perror("malloc HashMap");
        free(array);
        return NULL;
    }

    map->table = array;
    map->capacity = capacity;
    map->load = 0;

    return map;
}

HashMap *init_ht(void)
{
    return init_ht_size(START_SIZE);
}

int insert(HashMap *map, const char *key, size_t key_len, const void *value, size_t len)
{
    size_t index = calc_index(key, key_len, map->capacity);
    Block mem = {0};
    if (len > 0) {
        mem.memory = malloc(len);
        if (mem.memory == NULL) {
            perror("malloc value");
            return -1;
        }

        memcpy(mem.memory, value, len);
    }

    mem.len = len;

    LL *node = map->table[index];

    while (node != NULL) {
        if (key_len == node->key.len &&
            (key_len == 0 || memcmp(node->key.memory, key, key_len) == 0)) {
            free_block(&node->data);
            node->data = mem;
            return 0;
        }

        node = node->next;
    }

    node = malloc(sizeof(*node));
    if (node == NULL) {
        perror("malloc LL");
        free_block(&mem);
        return -1;
    }

    node->data = mem;
    node->key.len = key_len;

    if (key_len > 0) {
        node->key.memory = malloc(key_len);
        if (node->key.memory == NULL) {
            perror("malloc key.memory");
            free_LL(node);
            return -1;
        }
        memcpy(node->key.memory, key, key_len);
    } else {
        node->key.memory = NULL;
    }
    insert_node(map->table, node, index);
    map->load += 1;
    if (load_factor(map) > MAX_LOAD_FACTOR && map->capacity <= SIZE_MAX / RESIZE_FACTOR) {
        size_t target_capacity = map->capacity * RESIZE_FACTOR;
        LL **new_table = resize_table(map->table, target_capacity, map->capacity);
        if (new_table != NULL) {
            free(map->table);
            map->capacity = target_capacity;
            map->table = new_table;
        }
    }

    return 0;
}

const Block *fetch(const HashMap *map, const char *key, size_t len)
{
    size_t index = calc_index(key, len, map->capacity);
    const LL *node = map->table[index];
    while (node != NULL) {
        if (len == node->key.len && (len == 0 || memcmp(key, node->key.memory, len) == 0)) {
            return &node->data;
        }
        node = node->next;
    }
    return NULL;
}

bool exists(const HashMap *map, const char *key, size_t len)
{
    return fetch(map, key, len) != NULL;
}

int evict(HashMap *map, const char *key, size_t len)
{
    size_t index = calc_index(key, len, map->capacity);
    LL **link = &map->table[index];
    while (*link != NULL) {
        LL *node = *link;
        if (len == node->key.len && (len == 0 || memcmp(key, node->key.memory, len) == 0)) {
            *link = node->next;
            free_LL(node);
            map->load -= 1;
            return 0;
        }
        link = &node->next;
    }
    return -1;
}

void destroy_ht(HashMap *map)
{
    if (map == NULL) {
        return;
    }
    for (size_t i = 0; i < map->capacity; i++) {
        LL *node = map->table[i];
        while (node != NULL) {
            LL *nn = node->next;
            free_LL(node);
            node = nn;
        }
    }
    free(map->table);
    free(map);
}

static void insert_node(LL **table, LL *node, size_t index)
{
    node->next = table[index];
    table[index] = node;
}

static LL **resize_table(LL **table, size_t target_capacity, size_t curr_capacity)
{
    LL **ret = calloc(target_capacity, sizeof(*ret));
    if (ret == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < curr_capacity; i++) {
        LL *node = table[i];
        while (node != NULL) {
            LL *next = node->next;
            insert_node(ret, node, calc_index(node->key.memory, node->key.len, target_capacity));
            node = next;
        }
    }
    return ret;
}

static void free_block(Block *block)
{
    free(block->memory);
}
static void free_LL(LL *node)
{
    free_block(&node->data);
    free_block(&node->key);
    free(node);
}

static double load_factor(const HashMap *map)
{
    return (double)map->load / (double)map->capacity;
}

static size_t calc_index(const void *key, size_t len, size_t capacity)
{
    return hash64(key, len) & (capacity - 1);
}
