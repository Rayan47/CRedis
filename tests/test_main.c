#include "test_hash.h"

#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    puts("Running database tests...\n");

    if (fnv() != 0) {
        fprintf(stderr, "Hash tests failed\n");
        return EXIT_FAILURE;
    }

    puts("\nAll tests passed");

    return EXIT_SUCCESS;
}
