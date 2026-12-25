#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Report each allocator operation with its count and size, and refuse the one
 * that P2507_FAIL names. The memory is dirty before the runtime clears it. */
void *__real_calloc(size_t count, size_t size);
void __real_free(void *address);
void *__wrap_calloc(size_t count, size_t size);
void __wrap_free(void *address);

enum {
    LIVE = 16
};
static void *live[LIVE];
static size_t names[LIVE];
static size_t allocations;

void *__wrap_calloc(size_t count, size_t size)
{
    const char *const refused = getenv("P2507_FAIL");
    const size_t name = ++allocations;
    void *address = NULL;
    if (count <= SIZE_MAX / 2 / size && count * size <= (size_t)1 << 30 &&
        (!refused || strtoul(refused, NULL, 10) != name))
        address = __real_calloc(count, size);
    printf("%c%zu:%zux%zu ", address ? 'A' : 'N', name, count, size);
    for (size_t i = 0; address && i < LIVE; ++i)
        if (!live[i]) {
            live[i] = address;
            names[i] = name;
            return address;
        }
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
    printf("unknown ");
    abort();
}
