
#include "test_hashtable.h"
#include "hash.h"
#include "hashtable.h"

#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ---------- Test helpers ---------- */

static HashMap *create_map(void)
{
    HashMap *map = init_ht();
    assert(map != NULL);

    return map;
}

static void checked_insert(HashMap *map, const char *key, size_t key_len, const void *value,
                           size_t len)
{
    int result = insert(map, key, key_len, value, len);
    assert(result == 0);
}

static size_t count_entries(const HashMap *map)
{
    size_t count = 0;

    for (size_t i = 0; i < map->capacity; i++) {
        const LL *node = map->table[i];

        while (node != NULL) {
            count++;
            node = node->next;
        }
    }

    return count;
}

/*
 * White-box test helper.
 * Scans the entire map independently of bucket selection.
 */
static void assert_entry(const HashMap *map, const char *key, size_t key_len, const void *value,
                         size_t len)
{
    size_t matches = 0;

    for (size_t i = 0; i < map->capacity; i++) {
        const LL *node = map->table[i];

        while (node != NULL) {
            if (node->len == key_len && (key_len == 0 || memcmp(node->key, key, key_len) == 0)) {

                assert(node->data != NULL);
                assert(node->data->len == len);

                if (len > 0) {
                    assert(node->data->memory != NULL);
                    assert(memcmp(node->data->memory, value, len) == 0);
                }

                assert(i == hash64(key, key_len) % map->capacity);

                matches++;
            }

            node = node->next;
        }
    }

    /* The key must exist exactly once. */
    assert(matches == 1);
}

/* ---------- Individual tests ---------- */

static void test_initialization(void)
{
    HashMap *map = create_map();

    assert(map->table != NULL);
    assert(map->capacity > 0);

    for (size_t i = 0; i < map->capacity; i++) {
        assert(map->table[i] == NULL);
    }

    assert(count_entries(map) == 0);

    destroy_ht(map);
}

static void test_single_insert(void)
{
    HashMap *map = create_map();

    checked_insert(map, "hello", 5, "world", 5);

    assert(count_entries(map) == 1);
    assert_entry(map, "hello", 5, "world", 5);

    destroy_ht(map);
}

static void test_multiple_inserts(void)
{
    HashMap *map = create_map();

    checked_insert(map, "a", 1, "one", 3);
    checked_insert(map, "b", 1, "two", 3);
    checked_insert(map, "c", 1, "three", 5);

    assert(count_entries(map) == 3);

    assert_entry(map, "a", 1, "one", 3);
    assert_entry(map, "b", 1, "two", 3);
    assert_entry(map, "c", 1, "three", 5);

    destroy_ht(map);
}

static void test_update_existing_key(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, "old", 3);
    checked_insert(map, "key", 3, "new value", 9);

    assert(count_entries(map) == 1);
    assert_entry(map, "key", 3, "new value", 9);

    destroy_ht(map);
}

static void test_repeated_updates(void)
{
    HashMap *map = create_map();

    for (size_t i = 0; i < 1000; i++) {
        checked_insert(map, "counter", 7, &i, sizeof(i));
    }

    size_t expected = 999;

    assert(count_entries(map) == 1);
    assert_entry(map, "counter", 7, &expected, sizeof(expected));

    destroy_ht(map);
}

static void test_prefix_keys(void)
{
    HashMap *map = create_map();

    checked_insert(map, "abc", 3, "first", 5);
    checked_insert(map, "abcdef", 6, "second", 6);

    assert(count_entries(map) == 2);

    assert_entry(map, "abc", 3, "first", 5);
    assert_entry(map, "abcdef", 6, "second", 6);

    destroy_ht(map);
}

static void test_binary_keys(void)
{
    HashMap *map = create_map();

    const char key1[] = {'a', '\0', 'b'};
    const char key2[] = {'a', '\0', 'c'};

    checked_insert(map, key1, sizeof(key1), "one", 3);
    checked_insert(map, key2, sizeof(key2), "two", 3);

    assert(count_entries(map) == 2);

    assert_entry(map, key1, sizeof(key1), "one", 3);
    assert_entry(map, key2, sizeof(key2), "two", 3);

    destroy_ht(map);
}

static void test_binary_value(void)
{
    HashMap *map = create_map();

    const unsigned char value[] = {0x00, 0xff, 0x80, 0x01, 0x00};

    checked_insert(map, "binary", 6, value, sizeof(value));

    assert_entry(map, "binary", 6, value, sizeof(value));

    destroy_ht(map);
}

static void test_empty_key(void)
{
    HashMap *map = create_map();

    checked_insert(map, NULL, 0, "value", 5);

    assert(count_entries(map) == 1);
    assert_entry(map, NULL, 0, "value", 5);

    /* Both represent the same zero-length key. */
    checked_insert(map, "", 0, "updated", 7);

    assert(count_entries(map) == 1);
    assert_entry(map, NULL, 0, "updated", 7);

    destroy_ht(map);
}

static void test_empty_value(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, NULL, 0);

    assert(count_entries(map) == 1);
    assert_entry(map, "key", 3, NULL, 0);

    destroy_ht(map);
}

static void test_empty_value_updates(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, "value", 5);
    checked_insert(map, "key", 3, NULL, 0);

    assert(count_entries(map) == 1);
    assert_entry(map, "key", 3, NULL, 0);

    checked_insert(map, "key", 3, "restored", 8);

    assert(count_entries(map) == 1);
    assert_entry(map, "key", 3, "restored", 8);

    destroy_ht(map);
}

static void test_empty_vs_null_byte(void)
{
    HashMap *map = create_map();

    checked_insert(map, "", 0, "empty", 5);
    checked_insert(map, "\0", 1, "null byte", 9);

    assert(count_entries(map) == 2);

    assert_entry(map, "", 0, "empty", 5);
    assert_entry(map, "\0", 1, "null byte", 9);

    destroy_ht(map);
}

static void test_memory_ownership(void)
{
    HashMap *map = create_map();

    char key[] = "hello";
    char value[] = "world";

    checked_insert(map, key, 5, value, 5);

    memset(key, 'X', 5);
    memset(value, 'Y', 5);

    assert_entry(map, "hello", 5, "world", 5);

    destroy_ht(map);
}

static void test_collisions(void)
{
    HashMap *map = create_map();

    char key1[32];
    char key2[32];

    int found = 0;

    /*
     * Find two distinct, equal-length keys
     * that map to the same bucket.
     */
    for (size_t i = 0; i < 1000 && !found; i++) {
        snprintf(key1, sizeof(key1), "%04zu", i);

        for (size_t j = i + 1; j < 1000; j++) {
            snprintf(key2, sizeof(key2), "%04zu", j);

            if (hash64(key1, 4) % map->capacity == hash64(key2, 4) % map->capacity) {
                found = 1;
                break;
            }
        }
    }

    assert(found);

    checked_insert(map, key1, 4, "first", 5);
    checked_insert(map, key2, 4, "second", 6);

    assert(count_entries(map) == 2);

    assert_entry(map, key1, 4, "first", 5);
    assert_entry(map, key2, 4, "second", 6);

    /* Update the entry deeper in the collision chain. */
    checked_insert(map, key1, 4, "updated", 7);

    assert(count_entries(map) == 2);

    assert_entry(map, key1, 4, "updated", 7);
    assert_entry(map, key2, 4, "second", 6);

    destroy_ht(map);
}

static void test_bulk_insert(void)
{
    HashMap *map = create_map();

    const size_t entries = 5000;

    for (size_t i = 0; i < entries; i++) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        assert(len > 0);
        assert((size_t)len < sizeof(key));

        checked_insert(map, key, (size_t)len, &i, sizeof(i));
    }

    assert(count_entries(map) == entries);

    for (size_t i = 0; i < entries; i++) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        assert(len > 0);
        assert((size_t)len < sizeof(key));

        assert_entry(map, key, (size_t)len, &i, sizeof(i));
    }

    destroy_ht(map);
}

/* ---------- Test suite runner ---------- */

int test_hashtable(void)
{
    const struct {
        const char *name;
        void (*run)(void);
    } tests[] = {{"Initialization", test_initialization},
                 {"Single insert", test_single_insert},
                 {"Multiple inserts", test_multiple_inserts},
                 {"Update existing key", test_update_existing_key},
                 {"Repeated updates", test_repeated_updates},
                 {"Prefix keys", test_prefix_keys},
                 {"Binary keys", test_binary_keys},
                 {"Binary value", test_binary_value},
                 {"Empty key", test_empty_key},
                 {"Empty value", test_empty_value},
                 {"Empty value updates", test_empty_value_updates},
                 {"Empty vs null byte", test_empty_vs_null_byte},
                 {"Memory ownership", test_memory_ownership},
                 {"Hash collisions", test_collisions},
                 {"Bulk insertion", test_bulk_insert}};

    const size_t n = sizeof(tests) / sizeof(tests[0]);

    for (size_t i = 0; i < n; i++) {
        printf("  Running: %s ... ", tests[i].name);
        fflush(stdout);

        tests[i].run();

        puts("PASS");
    }

    printf("HashMap: %zu/%zu tests passed\n", n, n);

    return 0;
}
