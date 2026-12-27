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
static void *test_realloc(void *p, size_t size)
{
    void *const next = test_malloc(size);
    if (next && p) {
        const size_t old = *(size_t *)(void *)((char *)p - 16);
        memcpy(next, p, old < size ? old : size);
        test_free(p);
    }
    return next;
}
#define malloc test_malloc
#define calloc test_calloc
#define realloc test_realloc
#define free test_free
#include "linear_facts.c"
#undef malloc
#undef calloc
#undef realloc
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

static NLLinearAnswer ask(Question *q, NLLinearMemory *memory)
{
    for (size_t i = 0; i < q->count; ++i)
        q->facts[i].next = i + 1 < q->count ? &q->facts[i + 1] : NULL;
    const NLLinearFact *const facts = q->count ? q->facts : NULL;
    return q->kind == 0 ? nl_linear_proves(facts, &q->goal, maximum_of,
                                           q->maximum, memory)
           : q->kind == 1
               ? nl_linear_agreed(facts, &q->goal, maximum_of, q->maximum,
                                  memory)
               : nl_linear_contradicts(facts, maximum_of, q->maximum, memory);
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
        const size_t x = below(atoms), y = (x + 1 + below(atoms - 1)) % atoms;
        const NLWide a = small(), b = small();
        q->facts[i].form = form(x, a, y, b, (NLWide)below(9) - 2);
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
    "kind",     "order", "goal",    "atom", "factor",
    "constant", "high",  "maximum", "less", "unequal",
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
    require(ask(&a, NULL) != NL_LINEAR_YES && ask(&b, NULL) == NL_LINEAR_YES,
            "ends: answers");
    require(ask(&a, &memory) != NL_LINEAR_YES && memory.words &&
                ask(&b, &memory) == NL_LINEAR_YES,
            "ends");
    nl_linear_forget(&memory);
}

/* Only the bound of a type tells two questions apart. A contradiction that
 * needs too many facts keeps an example from answering the first one. */
static void check_maximum(void)
{
    static Question a, b;
    memset(&a, 0, sizeof(a));
    a.goal = form(0, 1, 0, 0, -5);
    for (size_t i = 0; i < ATOMS; ++i)
        a.maximum[i] = 10;
    a.count = 300;
    for (size_t i = 0; i < 300; ++i)
        a.facts[i].form = form(0, 1, 1 + i % 4, -1, 0);
    for (size_t i = 0; i <= MAX_COMBINED_FACTS; ++i)
        a.facts[a.count++].form =
            form(1 + i, 1, 1 + (i + 1) % (MAX_COMBINED_FACTS + 1), -1, !i);
    b = a;
    b.maximum[0] = 5;
    NLLinearMemory memory = {0};
    require(ask(&a, NULL) != NL_LINEAR_YES && ask(&b, NULL) == NL_LINEAR_YES,
            "maximum: answers");
    require(ask(&a, &memory) != NL_LINEAR_YES && memory.words &&
                ask(&b, &memory) == NL_LINEAR_YES,
            "maximum");
    nl_linear_forget(&memory);
}

/* A proof that comes first is found, but the same one behind many other facts
 * is not. */
static void check_order(void)
{
    static Question a, b;
    memset(&a, 0, sizeof(a));
    for (size_t i = 0; i < ATOMS; ++i)
        a.maximum[i] = (NLWide)1 << 32;
    a.goal = form(0, 1, 4, -1, 4);
    for (size_t i = 0; i < 4; ++i)
        a.facts[a.count++].form = form(i, 1, i + 1, -1, 1);
    for (size_t x = 0; x < ATOMS; ++x)
        for (size_t y = 0; y < ATOMS; ++y)
            if (x != y)
                a.facts[a.count++].form = form(x, 1, y, -1, 0);
    b = a;
    for (size_t i = 0; i < a.count; ++i)
        b.facts[i].form = a.facts[a.count - 1 - i].form;
    NLLinearMemory memory = {0};
    require(ask(&a, NULL) == NL_LINEAR_YES && ask(&b, NULL) == NL_LINEAR_LIMIT,
            "order: answers");
    require(ask(&a, &memory) == NL_LINEAR_YES && memory.words &&
                ask(&b, &memory) == NL_LINEAR_LIMIT,
            "order");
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
        const NLLinearAnswer answer = ask(&q, NULL);
        require(answer == NL_LINEAR_YES && ask(&q, &memory) == answer,
                "bounds: answer");
        full += memory.words == before;
        require(memory.words <= MEMORY_WORDS, "bounds: words");
    }
    printf("bounds: at most %zu KiB, %zu questions after which its size was "
           "the same\n",
           most >> 10, full);
    require(full && most <= 8 * MEMORY_WORDS + 2 * 64 * 1024 + 80 * 1024,
            "bounds: size");
    nl_linear_forget(&memory);
    require(!live, "bounds: everything is freed");
}

/* With any limit, a search gives the answer of a search without one, or none.
 * It has an answer from exactly the work that it needs. */
static void check_limits(void)
{
    enum {
        ENOUGH = 60000
    };
    static Question q;
    size_t exact[3][2] = {{0}}, examples = 0;
    for (size_t round = 0; round < 2500; ++round) {
        make(&q);
        for (size_t i = 0; i < q.count; ++i)
            q.facts[i].next = i + 1 < q.count ? &q.facts[i + 1] : NULL;
        NLLinearFact used[MAX_COMBINED_FACTS] = {0};
        Search search = {.facts = q.facts,
                         .maximum = maximum_of,
                         .atoms = q.maximum,
                         .used = q.kind == 1 ? used : NULL};
        const NLLinearForm *const goal = q.kind == 2 ? NULL : &q.goal;
        const NLLinearAnswer answer = search_all(&search, goal, ENOUGH);
        const size_t needed = search.combinations;
        const bool example = has_example(&search, goal);
        require(!example || answer != NL_LINEAR_YES, "an example of a proof");
        examples += example;
        if (answer == NL_LINEAR_LIMIT)
            continue;
        const bool cut = search.cut;
        for (size_t i = 0; i < 6; ++i) {
            const size_t limit = i < 3    ? needed + i - (needed > 0)
                                 : needed ? below(needed)
                                          : 0;
            const NLLinearAnswer small = search_all(&search, goal, limit);
            require(small == answer ||
                        (small == NL_LINEAR_LIMIT && limit < needed),
                    "an answer at a limit");
            /* One less is not enough, unless the proof needs no more work. */
            require(limit + 1 != needed || small == NL_LINEAR_LIMIT ||
                        answer == NL_LINEAR_YES,
                    "a no without all of the work");
            if (!cut && limit + 1 == needed && small == NL_LINEAR_LIMIT)
                ++exact[q.kind][answer == NL_LINEAR_YES];
        }
    }
    printf("limits: %zu examples\n", examples);
    require(examples, "limits: examples");
    for (int kind = 0; kind < KINDS; ++kind) {
        printf("limits: kind %d: %zu without a proof, %zu with one\n", kind,
               exact[kind][0], exact[kind][1]);
        require(exact[kind][0] && exact[kind][1], "limits: seen");
    }
}

/* An example counts only if its values are of their types, every fact is true
 * and the goal is wrong. */
static void check_example(void)
{
    static Question q;
    memset(&q, 0, sizeof(q));
    for (size_t i = 0; i < ATOMS; ++i)
        q.maximum[i] = 10;
    /* x0 <= x1, x1 is not 5, and the goal is x1 <= 3 */
    q.facts[0].form = form(0, 1, 1, -1, 0);
    q.facts[1].form = form(1, 1, 0, 0, -5);
    q.facts[1].unequal = true;
    q.facts[0].next = &q.facts[1];
    const Search search = {
        .facts = q.facts, .maximum = maximum_of, .atoms = q.maximum};
    const NLLinearForm wrong = form(1, -1, 0, 0, 4);
    for (int x = -2; x < 13; ++x)
        for (int y = -2; y < 13; ++y) {
            const Example example = {
                .count = 2,
                .values = {{.atom = 0, .value = x}, {.atom = 1, .value = y}}};
            const bool holds =
                x >= 0 && y >= 0 && x <= 10 && y <= 10 && x <= y && y != 5;
            require(example_holds(&example, &search, NULL) == holds,
                    "an example of the facts");
            require(example_holds(&example, &search, &wrong) ==
                        (holds && y > 3),
                    "an example of a wrong goal");
        }
    const Example part = {.count = 1, .values = {{.atom = 1, .value = 4}}};
    require(!example_holds(&part, &search, &wrong), "a part of an example");
    const Example large = {
        .count = 2,
        .values = {{.atom = 0, .value = 10}, {.atom = 1, .value = 10}}};
    q.facts[0].form = form(0, (NLWide)1 << 118, 1, -((NLWide)1 << 119), 0);
    require(!example_holds(&large, &search, NULL), "a sum without a value");
    require(has_example(&search, NULL), "an example after all");
}

static void check_answer(const char *what, Question *q, int kind,
                         NLLinearAnswer answer)
{
    NLLinearMemory memory = {0};
    q->kind = kind;
    require(ask(q, &memory) == answer && ask(q, NULL) == answer, what);
    nl_linear_forget(&memory);
}

static void check_proof(const char *what, Question *q, bool fits)
{
    const NLLinearAnswer answer = fits ? NL_LINEAR_YES : NL_LINEAR_LIMIT;
    check_answer(what, q, 0, answer);
    check_answer(what, q, 1, answer);
    check_answer(what, q, 2, NL_LINEAR_NO);
}

/* The last proof within each limit, and the first one behind it. */
static void check_sizes(void)
{
    static Question q;
    for (size_t facts = 1; facts < ATOMS; ++facts) {
        /* x0 <= x1 <= ... */
        memset(&q, 0, sizeof(q));
        for (size_t i = 0; i < ATOMS; ++i)
            q.maximum[i] = (NLWide)1 << 32;
        for (size_t i = 0; i < facts; ++i)
            q.facts[q.count++].form = form(i, 1, i + 1, -1, 0);
        q.goal = form(0, 1, facts, -1, 0);
        const bool fits = facts <= MAX_COMBINED_FACTS;
        check_proof("facts of a proof", &q, fits);
        /* The last one is less than the first one. */
        q.facts[q.count - 1].form = form(facts - 1, 1, 0, -1, 1);
        if (facts > 1)
            check_answer("facts of a contradiction", &q, 2,
                         fits ? NL_LINEAR_YES : NL_LINEAR_LIMIT);
    }
    for (size_t others = 1; others < 9; ++others) {
        /* x0 <= x1 + x2 <= x3 <= x3 + x4 + ... */
        memset(&q, 0, sizeof(q));
        for (size_t i = 0; i < ATOMS; ++i)
            q.maximum[i] = (NLWide)1 << 32;
        q.goal = form(0, 1, 3, -1, 0);
        for (size_t i = 1; i < others; ++i) {
            const NLLinearForm other = form(3 + i, -1, 0, 0, 0);
            require(q.goal.count == NL_LINEAR_TERMS ||
                        nl_linear_add(&q.goal, &other, 1),
                    "terms");
        }
        const NLLinearForm second = form(2, 1, 0, 0, 0);
        q.facts[0].form = form(0, 1, 1, -1, 0);
        q.facts[1].form = form(1, 1, 3, -1, 0);
        require(nl_linear_add(&q.facts[0].form, &second, -1) &&
                    nl_linear_add(&q.facts[1].form, &second, 1),
                "terms");
        q.count = 2;
        if (q.goal.count == others + 1)
            check_proof("terms", &q, others + 2 <= NL_LINEAR_TERMS);
    }
    for (int bits = 50; bits < 70; ++bits) {
        memset(&q, 0, sizeof(q));
        q.maximum[0] = q.maximum[1] = (NLWide)1 << 32;
        const NLWide factor = (NLWide)1 << bits;
        q.goal = q.facts[0].form = form(0, factor, 1, -factor, 0);
        q.count = 1;
        check_proof("digits", &q, 2 * bits < 120);
    }
}

int main(void)
{
    static Question base, other;
    size_t decided[PARTS] = {0}, proofs[KINDS] = {0};
    check_ends();
    check_maximum();
    check_order();
    check_example();
    check_sizes();
    check_limits();
    check_bounds();
    for (size_t round = 0; round < 4000; ++round) {
        make(&base);
        if (!is_long(&base))
            continue;
        const NLLinearAnswer first = ask(&base, NULL);
        proofs[base.kind] += first == NL_LINEAR_YES;
        /* The memory fails at one of its allocations, or never. */
        NLLinearMemory memory = {0};
        allocations = 0;
        fail_from = below(4) ? 0 : 1 + below(6);
        require(ask(&base, &memory) == first, "first answer");
        require(ask(&base, &memory) == first, "remembered answer");
        for (int part = 0; part < PARTS; ++part) {
            other = base;
            change(&other, part);
            const NLLinearAnswer answer = ask(&other, NULL);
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
        require(decided[part] || part == ORDER || part == MAXIMUM, names[part]);
    }
    puts("PASS");
    return 0;
}
