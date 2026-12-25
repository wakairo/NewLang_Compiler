#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Report each allocator operation with its count and size, and refuse the one
 * that P2507_FAIL names. */
void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void __real_free(void *address);
void *__wrap_malloc(size_t size);
void *__wrap_calloc(size_t count, size_t size);
void __wrap_free(void *address);

enum {
    LIVE = 16
};
static void *live[LIVE];
static size_t names[LIVE];
static size_t allocations;

static void *record(char kind, size_t name, void *address)
{
    printf("%c%zu", address ? kind : 'N', name);
    for (size_t i = 0; address && i < LIVE; ++i)
        if (!live[i]) {
            live[i] = address;
            names[i] = name;
            return address;
        }
    return address;
}

static int refused(size_t name)
{
    const char *const chosen = getenv("P2507_FAIL");
    return chosen && strtoul(chosen, NULL, 10) == name;
}

void *__wrap_calloc(size_t count, size_t size)
{
    const size_t name = ++allocations;
    void *address = NULL;
    if (count <= ((size_t)1 << 30) / size && !refused(name))
        address = __real_calloc(count, size);
    address = record('A', name, address);
    printf(":%zux%zu ", count, size);
    return address;
}

/* try_allocate_one can stand beside a heap array. */
void *__wrap_malloc(size_t size)
{
    const size_t name = ++allocations;
    void *const address =
        record('A', name, refused(name) ? NULL : __real_malloc(size));
    printf(":%zu ", size);
    return address;
}

void __wrap_free(void *address)
{
    for (size_t i = 0; i < LIVE; ++i)
        if (address && live[i] == address) {
            printf("F%zu ", names[i]);
            live[i] = NULL;
            __real_free(address);
            return;
        }
    fputs("a free of memory that is not live\n", stderr);
    abort();
}
