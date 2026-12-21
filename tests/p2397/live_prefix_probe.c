#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint16_t value;
    uint8_t quality;
} Decoded;

typedef struct {
    size_t size;
    bool second, fail;
} Attempt;

static const Attempt expected[] = {
    {sizeof(uint8_t), false, true}, {sizeof(uint8_t), false, false},
    {sizeof(Decoded), true, true},  {sizeof(uint8_t), false, false},
    {sizeof(Decoded), true, false},
};

static size_t attempts, first_releases, second_releases;
static void *first, *second;

int __real_main(void);
void *__real_malloc(size_t);
void __real_free(void *);

void *__wrap_malloc(size_t size)
{
    assert(attempts < sizeof expected / sizeof expected[0]);
    const Attempt step = expected[attempts++];
    assert(size == step.size && !second && (first != NULL) == step.second);
    if (step.fail)
        return NULL;
    void *const p = __real_malloc(size);
    assert(p);
    if (step.second)
        second = p;
    else
        first = p;
    return p;
}

void __wrap_free(void *pointer)
{
    assert(first && pointer && pointer == (second ? second : first));
    if (second) {
        const unsigned char *bytes = second;
        uint16_t observed;
        memcpy(&observed, bytes, sizeof observed);
        assert(observed == 569 && bytes[sizeof observed] == 61);
        second = NULL;
        ++second_releases;
    } else {
        first = NULL;
        ++first_releases;
    }
    __real_free(pointer);
}

int __wrap_main(void)
{
    assert(__real_main() == 0);
    assert(attempts == sizeof expected / sizeof expected[0]);
    assert(!first && !second && first_releases == 2 && second_releases == 1);
    return 0;
}
