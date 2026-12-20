#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

static void *live;
static size_t attempts, releases;

int __real_main(void);
void *__real_malloc(size_t);
void __real_free(void *);

void *__wrap_malloc(size_t size)
{
    assert(size == sizeof(uint8_t));
    assert(!live && ++attempts <= ATTEMPTS);
    if (attempts == FAIL_ATTEMPT)
        return NULL;
    live = __real_malloc(size);
    assert(live);
    return live;
}

void __wrap_free(void *pointer)
{
    static const uint8_t inputs[] = {27, 41, 61};
    assert(live && pointer == live);
    assert(*(uint8_t *)pointer == inputs[attempts - 1]);
    ++releases;
    live = NULL;
    __real_free(pointer);
}

int __wrap_main(void)
{
    assert(__real_main() == 0);
    assert(attempts == ATTEMPTS && releases + (FAIL_ATTEMPT != 0) == attempts);
    assert(!live);
    return 0;
}
