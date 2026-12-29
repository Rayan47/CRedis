
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "hashtable.h"

#define START_SIZE 100

static void free_block(Block *block);
static void free_LL(LL *node);

HashMap *init_ht(void)
{
    LL **array = calloc(START_SIZE, sizeof(*array));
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
    map->capacity = START_SIZE;

    return map;
}

int insert(HashMap *map, const char *key, size_t key_len, const void *value, size_t len)
{
    size_t index = hash64(key, key_len) % map->capacity;

    Block *mem = malloc(sizeof(*mem));
    if (mem == NULL) {
        perror("malloc Block");
        return -1;
    }

    if (len > 0) {
        mem->memory = malloc(len);
        if (mem->memory == NULL) {
            perror("malloc value");
            free(mem);
            return -1;
        }

        memcpy(mem->memory, value, len);
    } else {
        mem->memory = NULL;
    }

    mem->len = len;

    LL *node = map->table[index];

    while (node != NULL) {
        if (key_len == node->len && (key_len == 0 || memcmp(node->key, key, key_len) == 0)) {
            free_block(node->data);
            node->data = mem;
            return 0;
        }

        node = node->next;
    }

    node = malloc(sizeof(*node));
    if (node == NULL) {
        perror("malloc LL");
        free_block(mem);
        return -1;
    }

    node->data = mem;
    node->len = key_len;
    node->next = map->table[index];

    if (key_len > 0) {
        node->key = malloc(key_len);
        if (node->key == NULL) {
            perror("malloc key");
            free_block(mem);
            free(node);
            return -1;
        }

        memcpy(node->key, key, key_len);
    } else {
        node->key = NULL;
    }

    map->table[index] = node;

    return 0;
}

const Block *fetch(const HashMap *map, const char *key, size_t len)
{
    size_t index = hash64(key, len) % map->capacity;
    LL *node = map->table[index];
    while (node != NULL) {
        if (len == node->len && (len == 0 || memcmp(key, node->key, len) == 0)) {
            return node->data;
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
    size_t index = hash64(key, len) % map->capacity;
    LL **link = &map->table[index];
    while (*link != NULL) {
        LL *node = *link;
        if (len == node->len && (len == 0 || memcmp(key, node->key, len) == 0)) {
            *link = node->next;
            free_LL(node);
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

static void free_block(Block *block)
{
    free(block->memory);
    free(block);
}
static void free_LL(LL *node)
{
    free_block(node->data);
    free(node->key);
    free(node);
}
