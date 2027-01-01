#ifndef NEWLANG_TEST_PARTS_H
#define NEWLANG_TEST_PARTS_H

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/* One of several runs of a test, as in parts.py. The run takes every
 * `parts`-th case, starting at `part`. Together the runs take each once. */
static inline bool nl_test_part(size_t *part, size_t *parts)
{
    const char *const text = getenv("NEWLANG_TEST_PART");
    *part = 0;
    *parts = 1;
    return !text ||
           (sscanf(text, "%zu/%zu", part, parts) == 2 && *part < *parts);
}

#endif
