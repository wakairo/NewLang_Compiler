#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

static void *active;
static unsigned attempts, releases;

int __real_main(void);
void *__real_malloc(size_t size);
void __real_free(void *pointer);

void *__wrap_malloc(size_t size)
{
    assert(!active && size == 2 * sizeof(uint8_t));
    if (++attempts == 1)
        return NULL;
    assert(attempts == 2);
    active = __real_malloc(size);
    assert(active);
    return active;
}

void __wrap_free(void *pointer)
{
    assert(active && pointer == active && attempts == 2 && releases == 0);
    const unsigned char *bytes = pointer;
    assert(bytes[0] == 53 && bytes[1] == 83);
    active = NULL;
    ++releases;
    __real_free(pointer);
}

int __wrap_main(void)
{
    int code = __real_main();
    assert(code == 0 && attempts == 2 && releases == 1 && !active);
    return code;
}
