#include "native_wrap.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void __real_free(void *address);

static uintptr_t addresses[2];
static size_t extents[2];
static int live[2];
static unsigned attempts;

unsigned r11_site_at(const void *address, size_t offset)
{
    uintptr_t value = (uintptr_t)address;
    for (unsigned i = 0; i < 2; ++i) {
        if (addresses[i] != 0 && value >= offset && value - offset == addresses[i]) {
            return i + 1;
        }
    }
    return 0;
}

unsigned r11_site(const void *address)
{
    return r11_site_at(address, 0);
}

size_t r11_extent(unsigned site)
{
    return (site >= 1 && site <= 2 && live[site - 1]) ? extents[site - 1] : 0;
}

static int should_fail(void)
{
    const char *requested = getenv("R11_FAIL_ALLOCATION");
    ++attempts;
    return requested != NULL && requested[0] == (int)('0' + attempts)
           && requested[1] == '\0';
}

static void *record(void *address, size_t size, int injected)
{
    if (attempts <= 2 && address != NULL) {
        addresses[attempts - 1] = (uintptr_t)address;
        extents[attempts - 1] = size;
        live[attempts - 1] = 1;
    }
    fprintf(stderr, "R11 alloc %u %d %d %zu\n",
            attempts, address != NULL, injected, size);
    return address;
}

void *__wrap_malloc(size_t size)
{
    int fail = should_fail();
    return record(fail ? NULL : __real_malloc(size), size, fail);
}

void *__wrap_calloc(size_t count, size_t size)
{
    int fail = should_fail();
    return record(fail ? NULL : __real_calloc(count, size), count * size, fail);
}

void __wrap_free(void *address)
{
    unsigned site = r11_site(address);
    fprintf(stderr, "R11 free %u\n", site);
    __real_free(address);
    if (site != 0) {
        live[site - 1] = 0;
    }
}
