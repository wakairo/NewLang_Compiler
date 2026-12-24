/* Print every request and release of the generated program in order. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

void *__real_malloc(size_t);
void __real_free(void *);
void *__wrap_malloc(size_t);
void __wrap_free(void *);

static struct {
    void *memory;
    long request;
    size_t size;
} live[256];
static long requests;

static long setting(const char *name)
{
    const char *const text = getenv(name);
    return text ? strtol(text, NULL, 10) : 0;
}

static void trace(char event, long request, size_t size)
{
#ifdef P2429_TRACE_SIZES
    printf("%c%ld:%zu ", event, request, size);
#else
    (void)size;
    printf("%c%ld ", event, request);
#endif
}

void *__wrap_malloc(size_t size)
{
    const long fail = setting("P2429_FAIL");
    ++requests;
    if (fail &&
        (requests == fail || (requests > fail && setting("P2429_LATER")))) {
        trace('N', requests, size);
        return NULL;
    }
    for (size_t i = 0; i < sizeof(live) / sizeof(*live); ++i) {
        if (live[i].memory)
            continue;
        live[i].memory = __real_malloc(size);
        live[i].request = requests;
        live[i].size = size;
        if (!live[i].memory)
            abort();
        trace('A', requests, size);
        return live[i].memory;
    }
    abort();
}

void __wrap_free(void *memory)
{
    for (size_t i = 0; i < sizeof(live) / sizeof(*live); ++i) {
        if (!memory || live[i].memory != memory)
            continue;
        trace('F', live[i].request, live[i].size);
        live[i].memory = NULL;
        __real_free(memory);
        return;
    }
    abort();
}
