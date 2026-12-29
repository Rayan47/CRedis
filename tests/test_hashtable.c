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
            if (node->key.len == key_len &&
                (key_len == 0 || memcmp(node->key.memory, key, key_len) == 0)) {

                assert(node->data.len == len);

                if (len > 0) {
                    assert(node->data.memory != NULL);
                    assert(memcmp(node->data.memory, value, len) == 0);
                } else {
                    assert(node->data.memory == NULL);
                }
                if (key_len == 0) {
                    assert(node->key.memory == NULL);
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

static void assert_fetch(const HashMap *map, const char *key, size_t key_len, const void *expected,
                         size_t expected_len)
{
    const Block *result = fetch(map, key, key_len);

    assert(result != NULL);
    assert(result->len == expected_len);

    if (expected_len > 0) {
        assert(result->memory != NULL);
        assert(memcmp(result->memory, expected, expected_len) == 0);
    } else {
        assert(result->memory == NULL);
    }
}

static void assert_missing(const HashMap *map, const char *key, size_t key_len)
{
    assert(fetch(map, key, key_len) == NULL);
    assert(!exists(map, key, key_len));
}

static void checked_evict(HashMap *map, const char *key, size_t key_len)
{
    int result = evict(map, key, key_len);
    assert(result == 0);

    assert_missing(map, key, key_len);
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

/* ---------- Fetch tests ---------- */

static void test_fetch_existing(void)
{
    HashMap *map = create_map();

    checked_insert(map, "hello", 5, "world", 5);

    assert_fetch(map, "hello", 5, "world", 5);

    destroy_ht(map);
}

static void test_fetch_missing(void)
{
    HashMap *map = create_map();

    assert_missing(map, "missing", 7);

    checked_insert(map, "hello", 5, "world", 5);

    assert_missing(map, "missing", 7);
    assert_missing(map, "hell", 4);
    assert_missing(map, "hello", 6);

    destroy_ht(map);
}

static void test_fetch_updated(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, "old", 3);
    assert_fetch(map, "key", 3, "old", 3);

    checked_insert(map, "key", 3, "new value", 9);
    assert_fetch(map, "key", 3, "new value", 9);

    assert(count_entries(map) == 1);

    destroy_ht(map);
}

static void test_fetch_binary(void)
{
    HashMap *map = create_map();

    const char key1[] = {'a', '\0', 'b'};
    const char key2[] = {'a', '\0', 'c'};

    const unsigned char value1[] = {0x00, 0xff, 0x80};
    const unsigned char value2[] = {0x12, 0x00, 0x34};

    checked_insert(map, key1, sizeof(key1), value1, sizeof(value1));

    checked_insert(map, key2, sizeof(key2), value2, sizeof(value2));

    assert_fetch(map, key1, sizeof(key1), value1, sizeof(value1));

    assert_fetch(map, key2, sizeof(key2), value2, sizeof(value2));

    assert_missing(map, key1, 1);
    assert_missing(map, key1, 2);

    destroy_ht(map);
}

static void test_fetch_empty_key(void)
{
    HashMap *map = create_map();

    checked_insert(map, NULL, 0, "empty key", 9);

    assert_fetch(map, NULL, 0, "empty key", 9);
    assert_fetch(map, "", 0, "empty key", 9);

    /* A single null byte is a different key. */
    assert_missing(map, "\0", 1);

    destroy_ht(map);
}

static void test_fetch_empty_value(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, NULL, 0);

    const Block *result = fetch(map, "key", 3);

    assert(result != NULL);
    assert(result->memory == NULL);
    assert(result->len == 0);
    assert(exists(map, "key", 3));

    destroy_ht(map);
}

/* ---------- Exists tests ---------- */

static void test_exists_lifecycle(void)
{
    HashMap *map = create_map();

    assert(!exists(map, "key", 3));

    checked_insert(map, "key", 3, "value", 5);
    assert(exists(map, "key", 3));

    checked_insert(map, "key", 3, "updated", 7);
    assert(exists(map, "key", 3));

    checked_evict(map, "key", 3);
    assert(!exists(map, "key", 3));

    checked_insert(map, "key", 3, "restored", 8);
    assert(exists(map, "key", 3));

    destroy_ht(map);
}

static void test_exists_empty(void)
{
    HashMap *map = create_map();

    assert(!exists(map, NULL, 0));

    checked_insert(map, NULL, 0, NULL, 0);

    assert(exists(map, NULL, 0));
    assert(exists(map, "", 0));
    assert(!exists(map, "\0", 1));

    destroy_ht(map);
}

/* ---------- Eviction tests ---------- */

static void test_evict_single(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, "value", 5);

    size_t index = hash64("key", 3) % map->capacity;

    checked_evict(map, "key", 3);

    assert(map->table[index] == NULL);
    assert(count_entries(map) == 0);

    destroy_ht(map);
}

static void test_evict_missing(void)
{
    HashMap *map = create_map();

    assert(evict(map, "missing", 7) == -1);

    checked_insert(map, "key", 3, "value", 5);

    assert(evict(map, "missing", 7) == -1);

    assert(count_entries(map) == 1);
    assert_fetch(map, "key", 3, "value", 5);

    destroy_ht(map);
}

static void test_evict_twice(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, "value", 5);

    checked_evict(map, "key", 3);

    assert(evict(map, "key", 3) == -1);
    assert(count_entries(map) == 0);

    destroy_ht(map);
}

static void test_evict_empty(void)
{
    HashMap *map = create_map();

    checked_insert(map, NULL, 0, NULL, 0);
    checked_insert(map, "\0", 1, "null byte", 9);

    checked_evict(map, "", 0);

    assert_missing(map, NULL, 0);
    assert_fetch(map, "\0", 1, "null byte", 9);
    assert(count_entries(map) == 1);

    destroy_ht(map);
}

static void test_evict_binary(void)
{
    HashMap *map = create_map();

    const char key1[] = {'a', '\0', 'b'};
    const char key2[] = {'a', '\0', 'c'};

    checked_insert(map, key1, sizeof(key1), "one", 3);
    checked_insert(map, key2, sizeof(key2), "two", 3);

    checked_evict(map, key1, sizeof(key1));

    assert_fetch(map, key2, sizeof(key2), "two", 3);
    assert(count_entries(map) == 1);

    destroy_ht(map);
}

static void test_evict_reinsert(void)
{
    HashMap *map = create_map();

    checked_insert(map, "key", 3, "original", 8);
    checked_evict(map, "key", 3);

    checked_insert(map, "key", 3, "replacement", 11);

    assert_fetch(map, "key", 3, "replacement", 11);
    assert(count_entries(map) == 1);

    destroy_ht(map);
}

/* ---------- Collision-chain tests ---------- */

static void find_three_collisions(const HashMap *map, char keys[3][32])
{
    size_t target_bucket = hash64("0000", 4) % map->capacity;
    size_t found = 0;

    for (size_t i = 0; i < 10000 && found < 3; i++) {
        char candidate[32];

        int len = snprintf(candidate, sizeof(candidate), "%04zu", i);

        assert(len == 4);

        size_t index = hash64(candidate, 4) % map->capacity;

        if (index == target_bucket) {
            memcpy(keys[found], candidate, 5);
            found++;
        }
    }

    assert(found == 3);
}

static void test_evict_collision_chain(void)
{
    /*
     * Insertion order: A, B, C
     * Actual chain:    C -> B -> A
     *
     * Each iteration deletes a different position
     * from a freshly initialized collision chain.
     */
    const char *positions[] = {"tail", "middle", "head"};

    for (size_t target = 0; target < 3; target++) {
        HashMap *map = create_map();

        char keys[3][32];
        find_three_collisions(map, keys);

        const char values[] = {'A', 'B', 'C'};

        for (size_t i = 0; i < 3; i++) {
            checked_insert(map, keys[i], 4, &values[i], 1);
        }

        assert(count_entries(map) == 3);

        size_t index = hash64(keys[0], 4) % map->capacity;

        /* Verify the expected chain order. */
        const LL *node = map->table[index];

        for (size_t i = 3; i > 0; i--) {
            assert(node != NULL);
            assert(node->key.len == 4);
            assert(memcmp(node->key.memory, keys[i - 1], 4) == 0);

            node = node->next;
        }

        assert(node == NULL);

        printf("\n    Deleting collision-chain %s ... ", positions[target]);
        fflush(stdout);

        checked_evict(map, keys[target], 4);

        assert(count_entries(map) == 2);

        /* Every other entry must remain accessible. */
        for (size_t i = 0; i < 3; i++) {
            if (i == target) {
                assert_missing(map, keys[i], 4);
            } else {
                assert_fetch(map, keys[i], 4, &values[i], 1);
            }
        }

        /* Remove the remaining entries. */
        for (size_t i = 0; i < 3; i++) {
            if (i != target) {
                checked_evict(map, keys[i], 4);
            }
        }

        assert(map->table[index] == NULL);
        assert(count_entries(map) == 0);

        destroy_ht(map);

        printf("PASS");
    }

    printf("\n  ");
}

/* ---------- Integration tests ---------- */

static void test_bulk_operations(void)
{
    HashMap *map = create_map();

    const size_t entries = 5000;

    /* Insert 5000 entries. */
    for (size_t i = 0; i < entries; i++) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        assert(len > 0);
        assert((size_t)len < sizeof(key));

        checked_insert(map, key, (size_t)len, &i, sizeof(i));
    }

    assert(count_entries(map) == entries);

    /* Fetch and verify every entry. */
    for (size_t i = 0; i < entries; i++) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        assert(exists(map, key, (size_t)len));
        assert_fetch(map, key, (size_t)len, &i, sizeof(i));
    }

    /* Delete every even-numbered key. */
    for (size_t i = 0; i < entries; i += 2) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        checked_evict(map, key, (size_t)len);
    }

    assert(count_entries(map) == entries / 2);

    /* Verify that only odd-numbered keys remain. */
    for (size_t i = 0; i < entries; i++) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        if (i % 2 == 0) {
            assert_missing(map, key, (size_t)len);
        } else {
            assert_fetch(map, key, (size_t)len, &i, sizeof(i));
        }
    }

    /* Reinsert deleted keys with different values. */
    for (size_t i = 0; i < entries; i += 2) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        size_t value = i + entries;

        checked_insert(map, key, (size_t)len, &value, sizeof(value));
    }

    assert(count_entries(map) == entries);

    /* Verify original and replacement values. */
    for (size_t i = 0; i < entries; i++) {
        char key[32];

        int len = snprintf(key, sizeof(key), "key-%zu", i);

        size_t expected = i % 2 == 0 ? i + entries : i;

        assert_fetch(map, key, (size_t)len, &expected, sizeof(expected));
    }

    destroy_ht(map);
}

static void test_destroy_null(void)
{
    destroy_ht(NULL);
}

/* ---------- Test suite runner ---------- */

int test_hashtable(void)
{
    const struct {
        const char *name;
        void (*run)(void);
    } tests[] = {/* Existing tests */
                 {"Initialization", test_initialization},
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
                 {"Bulk insertion", test_bulk_insert},

                 /* Fetch */
                 {"Fetch existing key", test_fetch_existing},
                 {"Fetch missing key", test_fetch_missing},
                 {"Fetch updated value", test_fetch_updated},
                 {"Fetch binary data", test_fetch_binary},
                 {"Fetch empty key", test_fetch_empty_key},
                 {"Fetch empty value", test_fetch_empty_value},

                 /* Exists */
                 {"Exists lifecycle", test_exists_lifecycle},
                 {"Exists empty key and value", test_exists_empty},

                 /* Evict */
                 {"Evict single node", test_evict_single},
                 {"Evict missing key", test_evict_missing},
                 {"Evict twice", test_evict_twice},
                 {"Evict empty key", test_evict_empty},
                 {"Evict binary key", test_evict_binary},
                 {"Evict and reinsert", test_evict_reinsert},
                 {"Evict collision chain", test_evict_collision_chain},

                 /* Integration */
                 {"Bulk operations", test_bulk_operations},
                 {"Destroy NULL", test_destroy_null}};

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
