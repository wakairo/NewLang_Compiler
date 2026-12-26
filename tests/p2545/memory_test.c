/* The memory of the linear searches never changes an answer (#2545).
 * run.py also builds this with parts of the input left out of the comparison,
 * and each of those has to fail. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t live, most, allocations, fail_from;
static bool allowed(void)
{
    return !fail_from || ++allocations < fail_from;
}
static void *test_malloc(size_t size)
{
    size_t *const p = allowed() ? malloc(size + 16) : NULL;
    if (!p)
        return NULL;
    *p = size;
    live += size;
    most = live > most ? live : most;
    return (char *)p + 16;
}
static void *test_calloc(size_t count, size_t size)
{
    void *const p = test_malloc(count * size);
    return p ? memset(p, 0, count * size) : NULL;
}
static void test_free(void *p)
{
    if (!p)
        return;
    size_t *const block = (size_t *)(void *)((char *)p - 16);
    live -= *block;
    free(block);
}
#define malloc test_malloc
#define calloc test_calloc
#define free test_free
#include "linear_facts.c"
#undef malloc
#undef calloc
#undef free

enum {
    ATOMS = 12,
    FACTS = 700,
    KINDS = 3
};
typedef struct {
    int kind;
    size_t count;
    NLLinearFact facts[FACTS];
    NLLinearForm goal;
    NLWide maximum[ATOMS];
} Question;

static uint64_t state = 1;
static size_t below(size_t limit)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return (size_t)(state >> 20) % limit;
}

static NLWide maximum_of(const void *atoms, size_t atom)
{
    return ((const NLWide *)atoms)[atom];
}

static bool ask(Question *q, NLLinearMemory *memory)
{
    for (size_t i = 0; i < q->count; ++i)
        q->facts[i].next = i + 1 < q->count ? &q->facts[i + 1] : NULL;
    const NLLinearFact *const facts = q->count ? q->facts : NULL;
    return q->kind == 0   ? nl_linear_proves(facts, &q->goal, maximum_of,
                                             q->maximum, memory)
           : q->kind == 1 ? nl_linear_agreed(facts, &q->goal, maximum_of,
                                             q->maximum, memory)
                          : nl_linear_contradicts(facts, maximum_of,
                                                  q->maximum, memory);
}

/* Whether the memory is used at all for this question. */
static bool is_long(Question *q)
{
    NLLinearMemory memory = {0};
    (void)ask(q, &memory);
    const bool result = memory.words;
    nl_linear_forget(&memory);
    return result;
}

static void require(bool holds, const char *what)
{
    if (holds)
        return;
    printf("FAIL %s\n", what);
    exit(1);
}

/* a*x + b*y + c <= 0 */
static NLLinearForm form(size_t x, NLWide a, size_t y, NLWide b, NLWide c)
{
    NLLinearForm out = {.constant = c};
    const NLLinearForm one = {.count = 1, .terms = {{x, a}}};
    const NLLinearForm two = {.count = 1, .terms = {{y, b}}};
    require((!a || nl_linear_add(&out, &one, 1)) &&
                (!b || nl_linear_add(&out, &two, 1)),
            "form");
    return out;
}

static NLWide small(void)
{
    static const int factors[] = {-2, -1, -1, 1, 1, 2};
    return factors[below(6)];
}

/* A chain that can answer the goal, among other facts. */
static void make(Question *q)
{
    memset(q, 0, sizeof(*q));
    q->kind = (int)below(KINDS);
    const size_t atoms = 4 + below(ATOMS - 3), chain = 1 + below(4);
    for (size_t i = 0; i < ATOMS; ++i)
        q->maximum[i] = (NLWide)1 << (below(4) ? 32 : 3 + below(4));
    q->count = chain + 4 + below(26);
    const size_t offset = below(2);
    for (size_t i = 0; i < q->count; ++i) {
        const size_t x = below(atoms);
        q->facts[i].form = form(x, small(), (x + 1 + below(atoms - 1)) % atoms,
                                small(), (NLWide)below(9) - 2);
        q->facts[i].unequal = !below(8);
    }
    for (size_t i = 0; i < chain; ++i) {
        NLLinearFact *const f = &q->facts[below(q->count)];
        f->form = form(i, 1, i + 1, -1, 1);
        f->unequal = false;
    }
    q->goal = form(0, 1, chain % atoms, -1, (NLWide)chain + (NLWide)offset);
}

enum {
    KIND,
    ORDER,
    GOAL,
    ATOM,
    FACTOR,
    CONSTANT,
    HIGH, /* only the upper half of a number changes */
    MAXIMUM,
    LESS,
    UNEQUAL,
    PARTS
};
static const char *const names[PARTS] = {
    "kind", "order",   "goal", "atom",    "factor", "constant",
    "high", "maximum", "less", "unequal",
};

/* The same question but for one part. */
static void change(Question *q, int part)
{
    NLLinearFact *const f = &q->facts[below(q->count)];
    NLLinearForm *const g = &f->form;
    const size_t t = g->count ? below(g->count) : 0;
    switch (part) {
    case KIND:
        q->kind = (q->kind + 1 + (int)below(KINDS - 1)) % KINDS;
        break;
    case ORDER: {
        for (size_t i = 0, n = 1 + below(q->count); i < n; ++i) {
            NLLinearFact *const other = &q->facts[below(q->count)];
            const NLLinearFact swap = *other;
            *other = *f;
            *f = swap;
        }
        break;
    }
    case GOAL:
        q->goal.constant += below(2) ? 1 : -1;
        break;
    case ATOM:
        if (g->count == 1 || (t && g->terms[t].atom > g->terms[0].atom + 1))
            g->terms[t].atom -= g->terms[t].atom > 0;
        else if (t + 1 == g->count && g->terms[t].atom + 1 < ATOMS)
            ++g->terms[t].atom;
        break;
    case FACTOR:
        if (g->count)
            g->terms[t].factor = -g->terms[t].factor;
        break;
    case CONSTANT:
        g->constant += below(2) ? 1 : -1;
        break;
    case HIGH: {
        const NLWide high = ((NLWide)1 << 64) * (below(2) ? 1 : -1);
        if (below(2))
            q->goal.constant += high;
        else
            g->constant += high;
        break;
    }
    case MAXIMUM:
        q->maximum[below(ATOMS)] = (NLWide)1 << below(33);
        break;
    case LESS:
        *f = q->facts[--q->count];
        break;
    default:
        f->unequal = !f->unequal;
    }
}

/* The words are the same as those of another list if nobody writes where a form
 * ends. Many facts of the asked value keep both searches long. */
static void check_ends(void)
{
    static Question a, b;
    memset(&a, 0, sizeof(a));
    a.goal = form(0, 1, 0, 0, 0);
    for (size_t i = 0; i < ATOMS; ++i)
        a.maximum[i] = 10;
    a.maximum[5] = 1;
    a.count = 302;
    for (size_t i = 0; i < 300; ++i)
        a.facts[i].form = form(0, 1, 1 + i % 4, -1, 0);
    b = a;
    a.facts[300].form = form(5, 1, 0, 0, 10);
    b.facts[300].form.constant = ((NLWide)1 << 64) + 5;
    b.facts[301].form = form(0, 1, 0, 0, 0);
    NLLinearMemory memory = {0};
    require(!ask(&a, NULL) && ask(&b, NULL), "ends: answers");
    require(!ask(&a, &memory) && memory.words && ask(&b, &memory), "ends");
    nl_linear_forget(&memory);
}

/* Many different questions stay within the limits of the memory. */
static void check_bounds(void)
{
    static Question q;
    NLLinearMemory memory = {0};
    size_t full = 0;
    live = most = 0;
    for (size_t i = 0; i < 1500; ++i) {
        memset(&q, 0, sizeof(q));
        q.goal = form(0, 1, 0, 0, -(NLWide)i);
        for (size_t j = 0; j < ATOMS; ++j)
            q.maximum[j] = (NLWide)1 << 32;
        q.count = FACTS;
        for (size_t j = 0; j < FACTS; ++j)
            q.facts[j].form = form(0, 1, 1 + j % 11, -1, 0);
        q.facts[FACTS - 1].form = form(0, 1, 0, 0, i % 2 ? -(NLWide)i : 0);
        const size_t before = memory.words;
        const bool answer = ask(&q, NULL);
        require(answer && ask(&q, &memory) == answer, "bounds: answer");
        full += memory.words == before;
        require(memory.words <= MEMORY_WORDS, "bounds: words");
    }
    printf("bounds: at most %zu KiB, %zu questions after which its size was the same\n", most >> 10,
           full);
    require(full && most <= 8 * MEMORY_WORDS + 2 * 64 * 1024 + 80 * 1024,
            "bounds: size");
    nl_linear_forget(&memory);
    require(!live, "bounds: everything is freed");
}

int main(void)
{
    static Question base, other;
    size_t decided[PARTS] = {0}, proofs[KINDS] = {0};
    check_ends();
    check_bounds();
    for (size_t round = 0; round < 4000; ++round) {
        make(&base);
        if (!is_long(&base))
            continue;
        const bool first = ask(&base, NULL);
        proofs[base.kind] += first;
        /* The memory fails at one of its allocations, or never. */
        NLLinearMemory memory = {0};
        allocations = 0;
        fail_from = below(4) ? 0 : 1 + below(6);
        require(ask(&base, &memory) == first, "first answer");
        require(ask(&base, &memory) == first, "remembered answer");
        for (int part = 0; part < PARTS; ++part) {
            other = base;
            change(&other, part);
            const bool answer = ask(&other, NULL);
            if (ask(&other, &memory) != answer)
                require(false, names[part]);
            if (ask(&base, &memory) != first)
                require(false, "the question before the change");
            if (answer != first && !fail_from) {
                fail_from = 0;
                decided[part] += is_long(&other);
            }
        }
        nl_linear_forget(&memory);
        fail_from = 0;
        require(!live, "everything is freed");
    }
    printf("long proofs: %zu %zu %zu\n", proofs[0], proofs[1], proofs[2]);
    for (int part = 0; part < PARTS; ++part) {
        printf("%s: %zu long questions with another answer\n", names[part],
               decided[part]);
        require(decided[part], names[part]);
    }
    puts("PASS");
    return 0;
}
