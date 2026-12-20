/*
 * Linux runner for the contract above. Link with GNU --wrap=main,
 * --wrap=malloc, --wrap=aligned_alloc, and --wrap=free.
 * Probe state and logging never allocate during the tested call.
 */
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct {
    const char *label;
    size_t minimum_size;
    size_t origin;
    bool fail;
} Event;

/* A nonzero size denotes an allocation attempt. Zero denotes a release. */
static const Event expected[] = {
    {"first failure: A failed", 1, 0, true},
    {"second failure: A granted", 1, 1, false},
    {"second failure: B failed", 2, 0, true},
    {"second failure: A freed", 0, 1, false},
    {"success: A granted", 1, 2, false},
    {"success: B granted", 2, 3, false},
    {"success: B freed", 0, 3, false},
    {"success: A freed", 0, 2, false},
#ifdef V2379_CHANGED
    {"withdrawn: A granted", 1, 4, false},
    {"withdrawn: B granted", 2, 5, false},
    {"withdrawn: B freed", 0, 5, false},
    {"withdrawn: A freed", 0, 4, false},
#endif
};

static void *live[6];
static size_t observed;
static bool measuring;

int __real_main(void);
void *__real_malloc(size_t size);
void *__real_aligned_alloc(size_t alignment, size_t size);
void __real_free(void *pointer);

static const Event *next_event(void)
{
    assert(observed < sizeof expected / sizeof expected[0]);
    return &expected[observed++];
}

static const Event *observe_request(size_t size)
{
    const Event *event = next_event();
    assert(event->minimum_size != 0);
    assert(size >= event->minimum_size);
    return event;
}

static void *observe_grant(const Event *event, void *pointer)
{
    assert(pointer != NULL);
    for (size_t i = 1; i < sizeof live / sizeof live[0]; ++i) {
        assert(pointer != live[i]);
    }
    assert(live[event->origin] == NULL);
    live[event->origin] = pointer;
    return pointer;
}

void *__wrap_malloc(size_t size)
{
    if (!measuring) {
        return __real_malloc(size);
    }
    const Event *event = observe_request(size);
    if (event->fail) {
        return NULL;
    }
    return observe_grant(event, __real_malloc(size));
}

void *__wrap_aligned_alloc(size_t alignment, size_t size)
{
    if (!measuring) {
        return __real_aligned_alloc(alignment, size);
    }
    const Event *event = observe_request(size);
    if (event->fail) {
        return NULL;
    }
    return observe_grant(event, __real_aligned_alloc(alignment, size));
}

void __wrap_free(void *pointer)
{
    if (measuring) {
        const Event *event = next_event();
        assert(event->minimum_size == 0);
        assert(pointer != NULL);
        assert(pointer == live[event->origin]);
        live[event->origin] = NULL;
    }
    __real_free(pointer);
}

int __wrap_main(void)
{
    measuring = true;
    const int status = __real_main();
    measuring = false;
    assert(status == 0);
    assert(observed == sizeof expected / sizeof expected[0]);
    for (size_t i = 1; i < sizeof live / sizeof live[0]; ++i) {
        assert(live[i] == NULL);
    }
    for (size_t i = 0; i < observed; ++i) {
        puts(expected[i].label);
    }
    return status;
}
