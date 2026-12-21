#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t size;
    bool fail;
} Attempt;

typedef struct {
    uint16_t datum;
    uint8_t quality;
} Payload;

static const Attempt expected[] = {
    {sizeof(uint8_t), true},  {sizeof(uint8_t), false}, {sizeof(Payload), true},
    {sizeof(uint8_t), false}, {sizeof(Payload), false},
};

static size_t attempts, releases;
static void *current;

int __real_main(void);
void *__real_malloc(size_t);
void __real_free(void *);

void *__wrap_malloc(size_t size)
{
    assert(!current && attempts < sizeof expected / sizeof expected[0]);
    const Attempt step = expected[attempts++];
    assert(size == step.size);
    if (step.fail)
        return NULL;
    current = __real_malloc(size);
    assert(current);
    return current;
}

void __wrap_free(void *pointer)
{
    assert(current && pointer == current);
    const unsigned char *bytes = pointer;
    if (expected[attempts - 1].size == sizeof(uint8_t)) {
        assert(bytes[0] == 29);
    } else {
        uint16_t datum;
        memcpy(&datum, bytes, sizeof datum);
        assert(datum == 417 && bytes[sizeof datum] == 71);
    }
    current = NULL;
    ++releases;
    __real_free(pointer);
}

int __wrap_main(void)
{
    assert(__real_main() == 0);
    assert(attempts == sizeof expected / sizeof expected[0]);
    assert(!current && releases == 3);
    return 0;
}
