
#include "test_hash.h"
#include "hash.h"

#include <assert.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

int fnv(void)
{
    struct test_case {
        const char *name;
        const void *key;
        size_t len;
        uint64_t expected;
    };

    unsigned char binary[256];

    for (size_t i = 0; i < sizeof(binary); i++) {
        binary[i] = (unsigned char)i;
    }

    const struct test_case cases[] = {
        /* Basic test vectors */
        {"Empty string", "", 0, UINT64_C(0xcbf29ce484222325)},
        {"Single character a", "a", 1, UINT64_C(0xaf63dc4c8601ec8c)},
        {"Single character b", "b", 1, UINT64_C(0xaf63df4c8601f1a5)},
        {"Hello", "hello", 5, UINT64_C(0xa430d84680aabd0b)},
        {"Foobar", "foobar", 6, UINT64_C(0x85944171f73967e8)},

        /* Zero-length input */
        {"NULL key", NULL, 0, UINT64_C(0xcbf29ce484222325)},
        {"Non-empty key, zero length", "hello", 0, UINT64_C(0xcbf29ce484222325)},

        /* Embedded null bytes */
        {"Null byte", "\0", 1, UINT64_C(0xaf63bd4c8601b7df)},
        {"Embedded null", "a\0b", 3, UINT64_C(0xe5d29919042666b2)},
        {"Trailing null", "a\0", 2, UINT64_C(0x089be207b544f1e4)},

        /* High-value bytes */
        {"Byte 0x80", "\x80", 1, UINT64_C(0xaf643d4c8602915f)},
        {"Byte 0xff", "\xff", 1, UINT64_C(0xaf64724c8602eb6e)},
        {"Mixed binary bytes", "\x00\x7f\x80\xff", 4, UINT64_C(0x29bdf07e674617ed)},

        /* Partial buffer */
        {"First three bytes of hello", "hello", 3, UINT64_C(0x334a30192fe3892e)},

        /* Every possible byte value */
        {"All 256 byte values", binary, sizeof(binary), UINT64_C(0x4242dc5249c33625)}};

    const size_t n = sizeof(cases) / sizeof(cases[0]);

    for (size_t i = 0; i < n; i++) {
        uint64_t actual = hash64(cases[i].key, cases[i].len);
        if (actual != cases[i].expected) {
            fprintf(stderr,
                    "FAIL: %s\n"
                    "  Expected: 0x%016" PRIx64 "\n"
                    "  Actual:   0x%016" PRIx64 "\n",
                    cases[i].name, cases[i].expected, actual);
        }

        assert(actual == cases[i].expected);
    }

    printf("FNV-1a: %zu/%zu tests passed\n", n, n);

    return 0;
}
