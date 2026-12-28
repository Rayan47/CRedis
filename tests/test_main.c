#include "test_hash.h"
#include "test_hashtable.h"

#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    puts("Running database tests...\n");

    puts("=== Hash function tests ===");

    if (fnv() != 0) {
        return EXIT_FAILURE;
    }

    puts("\n=== Hash table tests ===");

    if (test_hashtable() != 0) {
        return EXIT_FAILURE;
    }

    puts("\nAll tests passed");

    return EXIT_SUCCESS;
}
