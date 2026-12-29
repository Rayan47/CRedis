
#include "test_stress.h"
#include "hash.h"
#include "hashtable.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OPERATIONS 1000000
#define KEY_SPACE 10000
#define MAX_VALUE_SIZE 64
#define INITIAL_CAPACITY 4
#define VERIFY_INTERVAL 10000

#define RANDOM_SEED UINT64_C(88172645463325252)

typedef struct {
    bool present;
    size_t len;
    unsigned char value[MAX_VALUE_SIZE];
} ModelEntry;

/* ---------- Random number generation ---------- */

static uint64_t random_next(uint64_t *state)
{
    uint64_t x = *state;

    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;

    *state = x;

    return x;
}

/* ---------- Failure diagnostics ---------- */

static void check(bool condition, size_t step, size_t key_id, const char *message)
{
    if (!condition) {
        fprintf(stderr,
                "\nStress test failed\n"
                "  Seed:      %llu\n"
                "  Operation: %zu\n"
                "  Key ID:    %zu\n"
                "  Reason:    %s\n",
                (unsigned long long)RANDOM_SEED, step, key_id, message);

        abort();
    }
}

/* ---------- Key generation ---------- */

/*
 * Encode each key ID into four bytes.
 *
 * This deliberately produces binary keys,
 * including embedded null bytes.
 */
static void make_key(size_t id, char key[4])
{
    unsigned char bytes[4] = {(unsigned char)(id & 0xff), (unsigned char)((id >> 8) & 0xff),
                              (unsigned char)((id >> 16) & 0xff),
                              (unsigned char)((id >> 24) & 0xff)};

    memcpy(key, bytes, sizeof(bytes));
}

/* ---------- Reference model verification ---------- */

static void verify_entry(const HashMap *map, const ModelEntry *model, size_t id, size_t step)
{
    char key[4];
    make_key(id, key);

    const ModelEntry *expected = &model[id];

    const Block *actual = fetch(map, key, sizeof(key));

    if (!expected->present) {
        check(actual == NULL, step, id, "Absent key returned a value");

        check(!exists(map, key, sizeof(key)), step, id, "Absent key reported as present");

        return;
    }

    check(actual != NULL, step, id, "Existing key was not found");

    check(actual->len == expected->len, step, id, "Value length mismatch");

    if (expected->len > 0) {
        check(actual->memory != NULL, step, id, "Nonempty value has NULL buffer");

        check(memcmp(actual->memory, expected->value, expected->len) == 0, step, id,
              "Value bytes mismatch");
    } else {
        check(actual->memory == NULL, step, id, "Empty value has non-NULL buffer");
    }

    check(exists(map, key, sizeof(key)), step, id, "Existing key reported as absent");
}

/* ---------- Internal invariant verification ---------- */

static void verify_invariants(const HashMap *map, size_t expected_count, size_t step)
{
    check(map->capacity > 0, step, 0, "Zero capacity");

    check((map->capacity & (map->capacity - 1)) == 0, step, 0, "Capacity is not a power of two");

    check(map->table != NULL, step, 0, "NULL bucket array");

    check(map->load == expected_count, step, 0, "Incorrect entry count");

    size_t actual_count = 0;

    for (size_t i = 0; i < map->capacity; i++) {
        const LL *node = map->table[i];

        while (node != NULL) {
            actual_count++;

            check(actual_count <= expected_count, step, 0, "Excess nodes or linked-list cycle");

            check(node->key.len == 4, step, 0, "Incorrect key length");

            check(node->key.memory != NULL, step, 0, "NULL key buffer");

            check(node->data.len <= MAX_VALUE_SIZE, step, 0, "Incorrect value length");

            check((node->data.len == 0) == (node->data.memory == NULL), step, 0,
                  "Invalid value buffer representation");

            /*
             * Use modulo independently of the
             * production bitmask implementation.
             */
            size_t expected_index = hash64(node->key.memory, node->key.len) % map->capacity;

            check(expected_index == i, step, 0, "Node stored in incorrect bucket");

            node = node->next;
        }
    }

    check(actual_count == expected_count, step, 0, "Actual node count mismatch");
}

/* ---------- Full reference model verification ---------- */

static void verify_all(const HashMap *map, const ModelEntry *model, size_t expected_count,
                       size_t step)
{
    size_t model_count = 0;

    verify_invariants(map, expected_count, step);

    for (size_t id = 0; id < KEY_SPACE; id++) {
        verify_entry(map, model, id, step);

        if (model[id].present) {
            model_count++;
        }
    }

    check(model_count == expected_count, step, 0, "Reference model count mismatch");
}

/* ---------- Main stress test ---------- */

int test_stress(void)
{
    uint64_t rng = RANDOM_SEED;

    ModelEntry *model = calloc(KEY_SPACE, sizeof(*model));

    check(model != NULL, 0, 0, "Reference model allocation failed");

    HashMap *map = init_ht_size(INITIAL_CAPACITY);

    check(map != NULL, 0, 0, "HashMap initialization failed");

    size_t expected_count = 0;
    size_t peak_count = 0;
    size_t resize_count = 0;

    size_t sets = 0;
    size_t gets = 0;
    size_t deletes = 0;
    size_t existence_checks = 0;

    size_t inserts = 0;
    size_t updates = 0;
    size_t hits = 0;
    size_t misses = 0;
    size_t successful_deletes = 0;
    size_t missing_deletes = 0;

    printf("Randomized hash table stress test\n");
    printf("  Operations: %d\n", OPERATIONS);
    printf("  Key space:  %d\n", KEY_SPACE);
    printf("  Seed:       %llu\n", (unsigned long long)RANDOM_SEED);

    verify_all(map, model, expected_count, 0);

    for (size_t step = 1; step <= OPERATIONS; step++) {
        size_t id = (size_t)(random_next(&rng) % KEY_SPACE);

        unsigned int op = (unsigned int)(random_next(&rng) % 100);

        char key[4];
        make_key(id, key);

        ModelEntry *entry = &model[id];

        size_t previous_capacity = map->capacity;

        if (op < 35) {
            /* ---------- SET ---------- */

            unsigned char value[MAX_VALUE_SIZE];

            size_t len = (size_t)(random_next(&rng) % (MAX_VALUE_SIZE + 1));

            for (size_t i = 0; i < len; i++) {
                value[i] = (unsigned char)random_next(&rng);
            }

            int result = insert(map, key, sizeof(key), len > 0 ? value : NULL, len);

            check(result == 0, step, id, "SET failed");

            if (!entry->present) {
                expected_count++;
                inserts++;
            } else {
                updates++;
            }

            entry->present = true;
            entry->len = len;

            if (len > 0) {
                memcpy(entry->value, value, len);
            }

            /*
             * Overwrite the caller's value buffer.
             * The map must own an independent copy.
             */
            memset(value, 0xa5, sizeof(value));

            sets++;

            verify_entry(map, model, id, step);

        } else if (op < 70) {
            /* ---------- GET ---------- */

            if (entry->present) {
                hits++;
            } else {
                misses++;
            }

            verify_entry(map, model, id, step);

            gets++;

        } else if (op < 90) {
            /* ---------- DEL ---------- */

            int result = evict(map, key, sizeof(key));

            if (entry->present) {
                check(result == 0, step, id, "DEL failed for existing key");

                entry->present = false;
                entry->len = 0;

                expected_count--;
                successful_deletes++;

            } else {
                check(result == -1, step, id, "DEL succeeded for absent key");

                missing_deletes++;
            }

            verify_entry(map, model, id, step);

            deletes++;

        } else {
            /* ---------- EXISTS ---------- */

            bool actual = exists(map, key, sizeof(key));

            check(actual == entry->present, step, id, "EXISTS mismatch");

            existence_checks++;
        }

        /* Check inexpensive invariants every operation. */

        check(map->load == expected_count, step, id, "Entry count mismatch");

        if (expected_count > peak_count) {
            peak_count = expected_count;
        }

        /* Verify every entry immediately after resizing. */

        if (map->capacity != previous_capacity) {
            check(map->capacity == previous_capacity * 2, step, id, "Unexpected capacity change");

            resize_count++;

            verify_all(map, model, expected_count, step);
        }

        /* Periodic full verification. */

        if (step % VERIFY_INTERVAL == 0) {
            verify_all(map, model, expected_count, step);
        }

        if (step % 100000 == 0) {
            printf("  %zu/%d operations passed\n", step, OPERATIONS);
        }
    }

    /* ---------- Final verification ---------- */

    verify_all(map, model, expected_count, OPERATIONS);

    size_t final_capacity = map->capacity;
    size_t final_count = expected_count;

    /*
     * Delete every surviving entry.
     * Verify that all buckets become empty.
     */
    for (size_t id = 0; id < KEY_SPACE; id++) {
        if (model[id].present) {
            char key[4];
            make_key(id, key);

            int result = evict(map, key, sizeof(key));

            check(result == 0, OPERATIONS, id, "Final cleanup deletion failed");

            model[id].present = false;
            model[id].len = 0;

            expected_count--;
        }
    }

    check(expected_count == 0, OPERATIONS, 0, "Map not empty after cleanup");

    verify_all(map, model, 0, OPERATIONS);

    destroy_ht(map);
    free(model);

    /* ---------- Summary ---------- */

    printf("\nStress test results:\n");

    printf("  SET:               %zu\n", sets);
    printf("    New entries:     %zu\n", inserts);
    printf("    Updates:         %zu\n", updates);

    printf("  GET:               %zu\n", gets);
    printf("    Hits:            %zu\n", hits);
    printf("    Misses:          %zu\n", misses);

    printf("  DEL:               %zu\n", deletes);
    printf("    Successful:      %zu\n", successful_deletes);
    printf("    Missing:         %zu\n", missing_deletes);

    printf("  EXISTS:            %zu\n", existence_checks);
    printf("  Resizes:           %zu\n", resize_count);
    printf("  Peak entries:      %zu\n", peak_count);
    printf("  Final entries:     %zu\n", final_count);
    printf("  Final capacity:    %zu\n", final_capacity);

    puts("\nRandomized stress test: PASS");

    return 0;
}
