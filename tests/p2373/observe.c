#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void *original;
static int attempts, releases;
static int fail;

static void *allocate(size_t size)
{
    ++attempts;
    assert(attempts == 1);
    assert(size == sizeof(GRANT_TYPE));
    if (fail)
        return NULL;
    original = malloc(size);
    assert(original);
    assert((uintptr_t)original % _Alignof(GRANT_TYPE) == 0);
    return original;
}

static void release(void *storage)
{
    ++releases;
    assert(releases == 1);
    assert(storage && storage == original);
    GRANT_TYPE stored;
    memcpy(&stored, storage, sizeof(stored));
    assert(stored == LAST_VALUE);
    original = NULL;
    free(storage);
}

#define main checked_main
#define malloc allocate
#define free release
#include "generated.c"
#undef free
#undef malloc
#undef main

int main(int argc, char **argv)
{
    assert(argc == 2);
    fail = atoi(argv[1]);
    const int result = checked_main();
    assert(result == 0);
    assert(attempts == 1);
    assert(releases == (fail ? 0 : 1));
    assert(original == NULL);
    return 0;
}
