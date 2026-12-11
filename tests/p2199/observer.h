#ifndef NEWLANG_TEST_P2199_OBSERVER_H
#define NEWLANG_TEST_P2199_OBSERVER_H

#include <stdbool.h>
#include <stdio.h>

#define REQUIRE(condition)                                                     \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "P2199 observation line %d: %s\n", __LINE__,       \
                    #condition);                                               \
            abort();                                                           \
        }                                                                      \
    } while (0)

size_t test_malloc_calls(void);
size_t test_free_calls(void);
uintptr_t test_allocated_address(size_t);
void test_observe_free(uintptr_t);

static unsigned stage[2];
static size_t selected = P2199_SELECTED;
static size_t released[2], release_count, trials, domains, reads;
static size_t observed_bindings, continuations;
static bool payload_pending;

static size_t original(uintptr_t address)
{
    REQUIRE(address);
    for (size_t i = 0; i < 2; ++i)
        if (test_allocated_address(i) == address) {
            REQUIRE(stage[i] != 8);
            return i;
        }
    abort();
}

static void observe_trial(const void *p, size_t size, size_t align)
{
    REQUIRE(trials < 2 && size == 24 && align == 8 &&
            (uintptr_t)p == test_allocated_address(trials));
    if (p)
        stage[trials] = 1;
    ++trials;
}

#if P2199_TYPED
static size_t domain;

static void observe_slot(const void *p, size_t length)
{
    const size_t i = original((uintptr_t)p);
    REQUIRE(P2199_TYPED && length == 24 && i == selected && stage[i] == 1 &&
            stage[1 - i] == 8);
    stage[i] = 2;
}

static void observe_domain(size_t token)
{
    REQUIRE(stage[selected] == 2 && token && domains++ == 0);
    domain = token;
    stage[selected] = 3;
}

static void observe_initialize(const nl_node *p, size_t token)
{
    const size_t i = original((uintptr_t)p);
    REQUIRE(i == selected && stage[i] == 3 && token == domain &&
            p->f0.tag == 0 && p->f0.ptr == NULL && p->f1 == 43);
    stage[i] = 4;
}

static void observe_field(const nl_node *p, const void *field)
{
    REQUIRE(original((uintptr_t)p) == selected && stage[selected] == 4 &&
            field == &p->f1 && reads++ == 0 && p->f1 == 43);
    payload_pending = true;
}

#endif

static void observe_binding(size_t kind, const void *p)
{
    if (payload_pending) {
        REQUIRE(kind == 4 && *(const uint8_t *)p == 43);
        payload_pending = false;
        ++observed_bindings;
    }
    if (P2199_TRACK_CONTINUATION && kind == 4 && stage[selected] == 1 &&
        stage[1 - selected] == 8) {
        REQUIRE(*(const uint8_t *)p == 73);
        ++continuations;
    }
}

#if P2199_TYPED
static void observe_end(const nl_node *p, size_t token)
{
    REQUIRE(original((uintptr_t)p) == selected && stage[selected] == 4 &&
            token == domain && reads == 1 && observed_bindings == 1);
    stage[selected] = 5;
}

static void observe_raw(const void *p, size_t length)
{
    REQUIRE(original((uintptr_t)p) == selected && stage[selected] == 5 &&
            length == 24);
    stage[selected] = 6;
}

static void observe_finalize(size_t token)
{
    REQUIRE(token == domain && stage[selected] == 6);
    stage[selected] = 7;
}

#endif

static void observe_release(const void *allocation, const void *raw,
                            size_t length)
{
    const size_t i = original((uintptr_t)allocation);
    REQUIRE(allocation == raw && length == 24 && release_count < 2 &&
            (stage[i] == 1 || stage[i] == 7));
    if (test_allocated_address(1)) {
        REQUIRE(i == (release_count ? selected : 1 - selected));
        REQUIRE(stage[i] == (release_count && P2199_TYPED ? 7 : 1));
    } else {
        REQUIRE(i == 0 && stage[i] == 1 && trials == 2);
    }
    released[release_count++] = i + 1;
    stage[i] = 9;
}

void test_observe_free(uintptr_t address)
{
    const size_t i = original(address);
    REQUIRE(stage[i] == 9);
    stage[i] = 8;
}

static void observe_finish(void)
{
    const bool first = test_allocated_address(0) != 0;
    const bool second = test_allocated_address(1) != 0;
    REQUIRE(test_malloc_calls() == (first ? 2u : 1u) &&
            test_malloc_calls() == trials &&
            test_free_calls() == release_count &&
            release_count == (size_t)first + (size_t)second &&
            stage[0] == (first ? 8 : 0) && stage[1] == (second ? 8 : 0) &&
            reads == (second && P2199_TYPED ? 1u : 0u) && domains == reads &&
            observed_bindings == reads && !payload_pending &&
            continuations == (second ? (size_t)P2199_EXPECT_CONTINUATION : 0u));
    printf("trials=%zu cleanup=%zu,%zu payload=%u normal=%zu\n", trials,
           released[0], released[1], reads ? 43u : 0u, continuations);
}

#define NL_NODE_BIND(frame, symbol, kind, p) observe_binding(kind, p)
#define NL_NODE_REPLACE(...) ((void)0)
#define NL_NODE_ARM(...) ((void)0)
#define NL_NODE_RELOAN(...) ((void)0)
#define NL_NODE_FINISH() ((void)0)

#define NL_HEAP_TRIAL(p, n, a) observe_trial(p, n, a)
#define NL_HEAP_ARM(...) ((void)0)
#define NL_HEAP_RELOAN(...) ((void)0)
#define NL_HEAP_ROOT(...) ((void)0)
#define NL_HEAP_COPY(...) ((void)0)
#define NL_HEAP_CHANGE(...) ((void)0)
#define NL_HEAP_SCOPE_END(...) ((void)0)
#if P2199_TYPED
#define NL_HEAP_DOMAIN(d) observe_domain(d)
#define NL_HEAP_SLOT(p, n) observe_slot(p, n)
#define NL_HEAP_INITIALIZE(p, d) observe_initialize(p, d)
#define NL_HEAP_FIELD(p, f, ...) observe_field(p, f)
#define NL_HEAP_END(p, d) observe_end(p, d)
#define NL_HEAP_RAW(p, n) observe_raw(p, n)
#define NL_HEAP_FINALIZE(d) observe_finalize(d)
#else
#define NL_HEAP_DOMAIN(...) abort()
#define NL_HEAP_SLOT(...) abort()
#define NL_HEAP_INITIALIZE(...) abort()
#define NL_HEAP_FIELD(...) abort()
#define NL_HEAP_END(...) abort()
#define NL_HEAP_RAW(...) abort()
#define NL_HEAP_FINALIZE(...) abort()
#endif
#define NL_HEAP_RELEASE(a, r, n) observe_release(a, r, n)
#define NL_HEAP_FINISH() observe_finish()

#endif
