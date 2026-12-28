#include "hash.h"
#include <stddef.h>
#include <stdint.h>

uint64_t hash64(const void *key, size_t len)
{
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    const uint64_t prime = UINT64_C(0x100000001b3);
    const unsigned char *bytes = key;

    for (size_t i = 0; i < len; i++) {
        hash ^= bytes[i];
        hash *= prime;
    }
    return hash;
}
