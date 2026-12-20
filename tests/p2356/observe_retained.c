#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct Ledger {
    size_t count;
    uint16_t signature;
    uint8_t flags;
};
struct Sample {
    uint16_t sample;
    uint8_t sequence;
};

static void *live[2];
static unsigned calls, releases, fail_at;

static void *allocate(size_t bytes)
{
    const unsigned index = calls++;
    assert(index < 2);
    const bool ledger_layout = index == 0 || SAME_LAYOUT;
    assert(bytes ==
           (ledger_layout ? sizeof(struct Ledger) : sizeof(struct Sample)));
    if (index == 1)
        assert((live[0] == NULL) == LEDGER_CLOSED_BEFORE_TRIAL);
    if (calls == fail_at)
        return NULL;
    live[index] = malloc(bytes);
    assert(live[index]);
    const size_t align =
        ledger_layout ? _Alignof(struct Ledger) : _Alignof(struct Sample);
    assert((uintptr_t)live[index] % align == 0);
    if (index == 1 && live[0])
        assert(live[0] != live[1]);
    return live[index];
}

static void release(void *ptr)
{
    assert(releases < 2);
    const unsigned index = fail_at || LEDGER_FIRST ? releases : 1u - releases;
    ++releases;
    assert(ptr && ptr == live[index]);
    if (index == 0 || SAME_LAYOUT) {
        struct Ledger value;
        memcpy(&value, ptr, sizeof value);
        assert(value.count == (index ? 101u : LEDGER_COUNT));
        assert(value.signature == (index ? 777u : 313u));
        assert(value.flags == (index ? 6u : 29u));
    } else {
        struct Sample value;
        memcpy(&value, ptr, sizeof value);
        assert(value.sample == 101u && value.sequence == 6u);
    }
    live[index] = NULL;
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
    fail_at = (unsigned)atoi(argv[1]);
    assert(fail_at <= 2);
    assert(checked_main() == 0);
    assert(calls == (fail_at == 1 ? 1u : 2u));
    assert(releases == calls - (fail_at != 0));
    assert(!live[0] && !live[1]);
    return 0;
}
