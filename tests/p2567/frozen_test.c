/* A copy of what arrays held keeps the parts that it has in common with other
 * copies once, and still tells every difference. */
#include "../../src/copy_body_internal.h"
#include "../support/copy_state.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                               \
    do {                                                                       \
        if (!(x)) {                                                            \
            fprintf(stderr, "%d: %s\n", __LINE__, #x);                         \
            return 1;                                                          \
        }                                                                      \
    } while (0)

static size_t left = SIZE_MAX, live;
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
void __real_free(void *);
static bool fails(void)
{
    return left != SIZE_MAX && !left--;
}
void *__wrap_malloc(size_t size)
{
    void *const p = fails() ? NULL : __real_malloc(size);
    live += p != NULL;
    return p;
}
void *__wrap_calloc(size_t count, size_t size)
{
    void *const p = fails() ? NULL : __real_calloc(count, size);
    live += p != NULL;
    return p;
}
void *__wrap_realloc(void *old, size_t size)
{
    void *const p = fails() ? NULL : __real_realloc(old, size);
    live += p && !old;
    return p;
}
void __wrap_free(void *p)
{
    live -= p != NULL;
    __real_free(p);
}

enum {
    COUNT = 300
};
typedef struct {
    uint64_t words[4];
} Entry;

static bool matches(const NLFrozenCopy *copy, const Entry *entries,
                    size_t count)
{
    NLFrozenReader reader = {.copy = copy};
    /* The reader needs no knowledge of how the copy is divided. */
    for (size_t i = 0; i < count; ++i)
        if (!nl_frozen_match(&reader, &entries[i], 7) ||
            !nl_frozen_match(&reader, (const char *)&entries[i] + 7,
                             sizeof(Entry) - 7))
            return false;
    return nl_frozen_at_end(&reader);
}

static int parts(void)
{
    static Entry entries[COUNT];
    for (size_t i = 0; i < COUNT; ++i)
        entries[i] = (Entry){{i, i * i, 0, ~(uint64_t)i}};
    NLFrozenParts *shared = NULL;
    NLFrozenCopy one, two, longer;
    CHECK(nl_frozen_parts_create(&shared) == NL_CHECK_OK &&
          nl_frozen_begin(&one, shared) == NL_CHECK_OK &&
          nl_frozen_begin(&two, shared) == NL_CHECK_OK &&
          nl_frozen_begin(&longer, shared) == NL_CHECK_OK);
    nl_frozen_parts_release(shared); /* the copies keep it */
    CHECK(nl_frozen_add(&one, entries, COUNT, sizeof(*entries)) == NL_CHECK_OK);
    const size_t before = live;
    CHECK(nl_frozen_add(&two, entries, COUNT, sizeof(*entries)) == NL_CHECK_OK);
    CHECK(live == before + 1 && one.count == two.count && one.count > 2);
    /* Only the part with the entry that differs is new. */
    entries[COUNT / 2].words[2] = 1;
    CHECK(nl_frozen_add(&longer, entries, COUNT, sizeof(*entries)) ==
          NL_CHECK_OK);
    CHECK(live == before + 3);
    CHECK(matches(&longer, entries, COUNT) && !matches(&one, entries, COUNT) &&
          !matches(&longer, entries, COUNT - 1));
    entries[COUNT / 2].words[2] = 0;
    CHECK(matches(&one, entries, COUNT) && matches(&two, entries, COUNT) &&
          !matches(&longer, entries, COUNT));
    /* Each byte counts, and a copy ends without harm to the others. */
    nl_frozen_release(&one);
    for (size_t i = 0; i < sizeof(entries); ++i) {
        unsigned char *const byte = (unsigned char *)entries + i;
        *byte ^= 1;
        CHECK(!matches(&two, entries, COUNT));
        *byte ^= 1;
    }
    uint64_t words[4];
    NLFrozenReader reader = {.copy = &two};
    for (size_t i = 0; i < COUNT; ++i)
        CHECK(nl_frozen_read(&reader, words, sizeof(words)) &&
              !memcmp(words, &entries[i], sizeof(words)));
    CHECK(!nl_frozen_read(&reader, words, 1));
    nl_frozen_release(&two);
    nl_frozen_release(&longer);
    CHECK(!live);
    return 0;
}

/* An anchor of a world, with each allocation refused once. */
static int anchor(void)
{
    NLSemanticContext *c = NULL;
    CHECK(nl_semantic_create(&c) == NL_CHECK_OK);
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_U8);
    for (size_t i = 0; i < 40; ++i) {
        NLValueId value;
        CHECK(nl_sem_new_value(c, (NLSemanticValueView){.type = type},
                               &value) == NL_CHECK_OK);
    }
    const size_t before = live;
    NLCheckStatus status = NL_CHECK_OUT_OF_MEMORY;
    size_t failed = 0;
    NLCopyCallAnchor a;
    for (; status != NL_CHECK_OK; ++failed) {
        a = (NLCopyCallAnchor){0};
        CHECK(!nl_copy_state_matches(c, &a));
        left = failed;
        status = nl_copy_state_anchor(c, &a);
        left = SIZE_MAX;
        CHECK(status == NL_CHECK_OK || status == NL_CHECK_OUT_OF_MEMORY);
        if (status != NL_CHECK_OK) {
            nl_copy_state_destroy(&a);
            /* The table of the parts stays with the world. */
            CHECK(live <= before + 1);
        }
    }
    CHECK(failed > 3 && nl_copy_state_matches(c, &a));
    for (size_t i = 0; i < c->value_count; ++i) {
        c->values[i].scalar_known = true;
        CHECK(!nl_copy_state_matches(c, &a));
        c->values[i].scalar_known = false;
    }
    CHECK(nl_copy_state_matches(c, &a));
    nl_semantic_destroy(c);
    nl_copy_state_destroy(&a);
    CHECK(!live);
    return 0;
}

int main(void)
{
    if (parts() || anchor())
        return 1;
    puts("copies share their parts and tell every difference");
    return 0;
}
