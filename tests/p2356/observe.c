#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct Record {
    uint8_t code;
    size_t amount;
};
static void *live[2];
static int fail, calls, releases;

static void *allocate(size_t bytes)
{
    int i = calls++;
    assert(i < 2);
    assert(bytes == (i && !SAME ? 1 : sizeof(struct Record)));
    if (fail == calls)
        return NULL;
    live[i] = malloc(bytes);
    assert(live[i]);
    assert((uintptr_t)live[i] % (i && !SAME ? 1 : _Alignof(struct Record)) ==
           0);
    if (i)
        assert(live[0] && live[0] != live[1]);
    return live[i];
}

static void release(void *ptr)
{
    int i = calls - (fail != 0) - ++releases;
    assert(i >= 0 && i < 2 && ptr && ptr == live[i]);
    if (i && !SAME) {
        assert(*(unsigned char *)ptr == 47);
    } else {
        struct Record actual;
        memcpy(&actual, ptr, sizeof actual);
        assert(actual.code == (i ? 19 : 73));
        assert(actual.amount == (i ? 47u : FIRST_AMOUNT));
    }
    live[i] = NULL;
    free(ptr);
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
    assert(!checked_main());
    assert(calls == (fail == 1 ? 1 : 2));
    assert(releases == calls - (fail != 0));
    assert(!live[0] && !live[1]);
    return 0;
}
