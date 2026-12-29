/* Hash table benchmarks. Prints CSV to stdout.
 * Usage: bench [-n max_entries] [-r repetitions] [-f name_filter] */
#include "hash.h"
#include "hashtable.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    char bytes[24];
    size_t len;
} Key;

typedef struct {
    size_t n;
    Key *hit, *miss; /* n present keys, n absent keys, both shuffled */
} Data;

static volatile uint64_t sink; /* keeps results from being optimized away */

static void die(const char *msg)
{
    fprintf(stderr, "bench: %s\n", msg);
    exit(EXIT_FAILURE);
}

static uint64_t now_ns(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        die("clock_gettime");
    }
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static Key *make_keys(const char *prefix, size_t n)
{
    Key *k = malloc(n * sizeof(*k));
    if (k == NULL) {
        die("out of memory");
    }
    for (size_t i = 0; i < n; i++) {
        k[i].len = (size_t)snprintf(k[i].bytes, sizeof(k[i].bytes), "%s-%zu", prefix, i);
    }
    uint64_t x = 88172645463325252ULL; /* fixed seed: same order every run */
    for (size_t i = n; i > 1; i--) {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        size_t j = x % i;
        Key tmp = k[i - 1];
        k[i - 1] = k[j];
        k[j] = tmp;
    }
    return k;
}

static void put(HashMap *map, const Key *k, uint64_t value)
{
    if (insert(map, k->bytes, k->len, &value, sizeof(value)) != 0) {
        die("insert failed");
    }
}

static HashMap *build(size_t capacity)
{
    HashMap *map = capacity ? init_ht_size(capacity) : init_ht();
    if (map == NULL) {
        die("init failed");
    }
    return map;
}

static HashMap *filled(const Data *d)
{
    HashMap *map = build(0);
    for (size_t i = 0; i < d->n; i++) {
        put(map, &d->hit[i], i);
    }
    return map;
}

static HashMap *empty(const Data *d)
{
    (void)d;
    return build(0);
}

static HashMap *presized(const Data *d)
{
    size_t cap = 1;
    while (cap * 3 / 4 < d->n) {
        cap *= 2;
    }
    return build(cap);
}

/* Each workload performs exactly d->n operations. */
static void w_insert(HashMap *map, const Data *d)
{
    for (size_t i = 0; i < d->n; i++) {
        put(map, &d->hit[i], i);
    }
}

static void w_hit(HashMap *map, const Data *d)
{
    for (size_t i = d->n; i-- > 0;) {
        const Block *b = fetch(map, d->hit[i].bytes, d->hit[i].len);
        if (b == NULL) {
            die("missing key");
        }
        sink += b->len;
    }
}

static void w_miss(HashMap *map, const Data *d)
{
    for (size_t i = 0; i < d->n; i++) {
        sink += fetch(map, d->miss[i].bytes, d->miss[i].len) != NULL;
    }
}

static void w_evict(HashMap *map, const Data *d)
{
    for (size_t i = d->n; i-- > 0;) {
        sink += (uint64_t)evict(map, d->hit[i].bytes, d->hit[i].len);
    }
}

/* 80% fetch, 10% evict, 10% reinsert of the evicted key. */
static void w_mixed(HashMap *map, const Data *d)
{
    for (size_t i = 0; i < d->n; i++) {
        size_t r = i % 10;
        if (r == 8) {
            sink += (uint64_t)evict(map, d->hit[i].bytes, d->hit[i].len);
        } else if (r == 9) {
            put(map, &d->hit[i - 1], i);
        } else {
            sink += fetch(map, d->hit[i].bytes, d->hit[i].len) != NULL;
        }
    }
}

static const struct {
    const char *name;
    HashMap *(*setup)(const Data *);
    void (*run)(HashMap *, const Data *);
} workloads[] = {
    {"insert_growing", empty, w_insert}, {"insert_presized", presized, w_insert},
    {"update", filled, w_insert},        {"fetch_hit", filled, w_hit},
    {"fetch_miss", filled, w_miss},      {"evict", filled, w_evict},
    {"mixed_80_10_10", filled, w_mixed},
};

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* Chain statistics separate a poor hash distribution from slow code. */
static void print_chain_stats(const Data *d)
{
    HashMap *map = filled(d);
    size_t longest = 0, used = 0;

    for (size_t i = 0; i < map->capacity; i++) {
        size_t len = 0;
        for (const LL *node = map->table[i]; node != NULL; node = node->next) {
            len++;
        }
        used += len > 0;
        if (len > longest) {
            longest = len;
        }
    }
    fprintf(stderr, "n=%zu capacity=%zu load=%.2f used_buckets=%zu max_chain=%zu\n", d->n,
            map->capacity, (double)map->load / (double)map->capacity, used, longest);
    destroy_ht(map);
}

int main(int argc, char **argv)
{
    size_t max_n = 1000000, reps = 7;
    const char *filter = "";

    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) {
            die("usage: bench [-n max] [-r reps] [-f filter]");
        } else if (strcmp(argv[i], "-n") == 0) {
            max_n = strtoull(argv[i + 1], NULL, 10);
        } else if (strcmp(argv[i], "-r") == 0) {
            reps = strtoull(argv[i + 1], NULL, 10);
        } else if (strcmp(argv[i], "-f") == 0) {
            filter = argv[i + 1];
        } else {
            die("unknown option");
        }
    }
    if (reps == 0 || reps > 101) {
        die("repetitions must be 1..101");
    }

    puts("workload,n,median_ns_op,min_ns_op,max_ns_op");

    for (size_t n = 1000; n <= max_n; n *= 10) {
        Data d = {n, make_keys("hit", n), make_keys("miss", n)};
        print_chain_stats(&d);

        for (size_t w = 0; w < sizeof(workloads) / sizeof(workloads[0]); w++) {
            if (strstr(workloads[w].name, filter) == NULL) {
                continue;
            }
            double ns[101];
            /* Run 0 is warmup and is discarded. Setup/teardown are untimed. */
            for (size_t r = 0; r <= reps; r++) {
                HashMap *map = workloads[w].setup(&d);
                uint64_t start = now_ns();
                workloads[w].run(map, &d);
                uint64_t elapsed = now_ns() - start;
                destroy_ht(map);
                if (r > 0) {
                    ns[r - 1] = (double)elapsed / (double)n;
                }
            }
            qsort(ns, reps, sizeof(ns[0]), cmp_double);
            printf("%s,%zu,%.1f,%.1f,%.1f\n", workloads[w].name, n, ns[reps / 2], ns[0],
                   ns[reps - 1]);
            fflush(stdout);
        }
        free(d.hit);
        free(d.miss);
    }
    return 0;
}
