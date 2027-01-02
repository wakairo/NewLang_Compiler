#ifndef NEWLANG_TEST_PARTS_H
#define NEWLANG_TEST_PARTS_H

#include <stdbool.h>
#include <stdint.h>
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

/* The failure point that a run tries after `point`. It tries none first, which
 * is SIZE_MAX. */
static inline size_t nl_test_next_point(size_t point)
{
    size_t part, parts;
    if (!nl_test_part(&part, &parts))
        abort();
    return point == SIZE_MAX ? part : point + parts;
}

#endif
