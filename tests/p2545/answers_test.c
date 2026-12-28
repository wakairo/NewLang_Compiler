/* The answers of the linear searches (#2545, #2554, #2567).
 * run.py also builds this from sources in which one check is left out, and it
 * has to find each of those. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* An allocation fails, or none does. */
static size_t allocations, fail_from;
static bool allowed(void)
{
    return !fail_from || ++allocations < fail_from;
}
#define malloc(size) (allowed() ? malloc(size) : NULL)
#define calloc(count, size) (allowed() ? calloc(count, size) : NULL)
#define realloc(p, size) (allowed() ? realloc(p, size) : NULL)
#include "linear_facts.c"
#undef malloc
#undef calloc
#undef realloc

enum {
    ATOMS = 32,
    FACTS = 40,
    KINDS = 3
};
typedef struct {
    int kind;
    bool rounds;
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

static bool ran_out; /* the last answer missed memory */

/* The answer of any way to it. */
static NLLinearAnswer ask(Question *q)
{
    for (size_t i = 0; i < q->count; ++i)
        q->facts[i].next = i + 1 < q->count ? &q->facts[i + 1] : NULL;
    const NLLinearFact *const facts = q->count ? q->facts : NULL;
    const NLLinearSearch how = {.maximum = maximum_of,
                                .atoms = q->maximum,
                                .rounds = q->rounds,
                                .failed = &ran_out};
    ran_out = false;
    return q->kind == 0   ? nl_linear_proves(facts, &q->goal, how)
           : q->kind == 1 ? nl_linear_agreed(facts, &q->goal, how)
                          : nl_linear_contradicts(facts, how);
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
    q->rounds = below(2);
    const size_t atoms = 4 + below(9), chain = 1 + below(4);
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
        Search search = {
            .facts = q.facts,
            .how = {maximum_of, q.maximum, q.rounds, NULL, NULL, &ran_out},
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
        .facts = q.facts,
        .how = {maximum_of, q.maximum, q.rounds, NULL, NULL, &ran_out}};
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

/* The short search alone, and then any way. */
static void check_answer(const char *what, Question *q, int kind, bool fits,
                         NLLinearAnswer answer)
{
    q->kind = kind;
    require(ask(q) == answer, what);
    NLLinearFact used[MAX_COMBINED_FACTS] = {0};
    Search search = {
        .facts = q->facts,
        .how = {maximum_of, q->maximum, q->rounds, NULL, NULL, &ran_out},
        .used = kind == 1 ? used : NULL};
    require(search_all(&search, kind == 2 ? NULL : &q->goal, 20000) ==
                (fits ? answer : NL_LINEAR_LIMIT),
            what);
}

static void check_proof(const char *what, Question *q, bool fits)
{
    check_answer(what, q, 0, fits, NL_LINEAR_YES);
    check_answer(what, q, 1, fits, NL_LINEAR_YES);
    q->kind = 2;
    require(ask(q) == NL_LINEAR_NO, what);
}

/* The last proof that the short search has, and the first one behind it, which
 * the exact decision has. */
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
        q.goal.constant = 1;
        q.kind = 0;
        require(ask(&q) == NL_LINEAR_NO, "one more than a proof has");
        /* The last one is less than the first one. */
        q.facts[q.count - 1].form = form(facts - 1, 1, 0, -1, 1);
        if (facts > 1) {
            check_answer("facts of a contradiction", &q, 2, fits,
                         NL_LINEAR_YES);
            q.facts[q.count - 1].form.constant = 0;
            require(ask(&q) == NL_LINEAR_NO, "facts of no contradiction");
        }
    }
    for (size_t others = 1; others <= NL_LINEAR_TERMS; ++others) {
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
}

static NLWide value_of(const NLLinearForm *f, const NLWide *x)
{
    NLWide sum = f->constant;
    for (size_t i = 0; i < f->count; ++i)
        sum += f->terms[i].factor * x[f->terms[i].atom];
    return sum;
}

/* Small questions, whose values can all be tried. */
static void make_small(Question *q, size_t *atoms)
{
    memset(q, 0, sizeof(*q));
    *atoms = 2 + below(4);
    q->count = 1 + below(12);
    for (size_t i = 0; i < ATOMS; ++i)
        q->maximum[i] = 1 + (NLWide)below(3);
    for (size_t i = 0; i <= q->count; ++i) {
        NLLinearForm *const f = i < q->count ? &q->facts[i].form : &q->goal;
        f->constant = (NLWide)below(7) - 3;
        for (size_t j = 0, n = 1 + below(4); j < n; ++j) {
            const NLLinearForm one = {.count = 1,
                                      .terms = {{below(*atoms), 1}}};
            const NLWide factor = (NLWide)below(7) - 3;
            require(!factor || nl_linear_add(f, &one, factor), "small form");
        }
        if (i < q->count)
            q->facts[i].unequal = !below(6);
    }
}

/* Whether some values make every fact true that is asked of, and the goal
 * wrong if there is one. */
static bool has_values(const Question *q, size_t atoms,
                       const NLLinearForm *goal, bool unequal)
{
    NLWide x[ATOMS] = {0};
    for (;;) {
        bool holds = true;
        for (size_t i = 0; holds && i < q->count; ++i) {
            const NLWide sum = value_of(&q->facts[i].form, x);
            holds = q->facts[i].unequal ? !unequal || sum : sum <= 0;
        }
        if (holds && (!goal || value_of(goal, x) > 0))
            return true;
        size_t i = 0;
        while (i < atoms && x[i] == q->maximum[i])
            x[i++] = 0;
        if (i == atoms)
            return false;
        ++x[i];
    }
}

/* A yes has no values against it. The exact decision also says no only if it
 * has seen such values, and it needs no other search. */
static void check_values(void)
{
    static Question q;
    size_t seen[KINDS][3] = {{0}}, decided[3] = {0};
    for (size_t round = 0; round < 12000; ++round) {
        size_t atoms;
        make_small(&q, &atoms);
        const bool wrong = has_values(&q, atoms, &q.goal, true);
        const bool some = has_values(&q, atoms, NULL, true);
        for (q.kind = 0; q.kind < KINDS; ++q.kind) {
            const NLLinearAnswer answer = ask(&q);
            require(answer != NL_LINEAR_YES || !(q.kind == 2 ? some : wrong),
                    "a proof of what is wrong");
            ++seen[q.kind][answer];
        }
        const Search search = {
            .facts = q.facts,
            .how = {maximum_of, q.maximum, q.rounds, NULL, NULL, &ran_out}};
        for (int kind = 0; kind < 3; kind += 2) {
            const NLLinearForm *const goal = kind ? NULL : &q.goal;
            const NLLinearAnswer answer = decide(&search, goal);
            ++decided[answer];
            if (answer != NL_LINEAR_LIMIT)
                require(has_values(&q, atoms, goal, false) ==
                            (answer == NL_LINEAR_NO),
                        "a decision against the values");
        }
    }
    for (int kind = 0; kind < KINDS; ++kind) {
        printf("values: kind %d: %zu no, %zu yes, %zu at a limit\n", kind,
               seen[kind][NL_LINEAR_NO], seen[kind][NL_LINEAR_YES],
               seen[kind][NL_LINEAR_LIMIT]);
        require(seen[kind][NL_LINEAR_NO] && seen[kind][NL_LINEAR_YES],
                "values: seen");
    }
    printf("values: decided %zu no, %zu yes, %zu at a limit\n",
           decided[NL_LINEAR_NO], decided[NL_LINEAR_YES],
           decided[NL_LINEAR_LIMIT]);
}

/* Questions of one inquiry, over the same atoms. Values that are kept from the
 * earlier ones answer only what has such values. */
static void check_kept(void)
{
    static Question q, all;
    size_t kept = 0, asked = 0;
    for (size_t round = 0; round < 600; ++round) {
        size_t atoms;
        make_small(&all, &atoms);
        NLLinearExamples examples = {0};
        for (size_t turn = 0; turn < 12; ++turn) {
            /* Some of the facts, and one of them again with another bound. */
            q = all;
            q.count = 0;
            for (size_t i = 0; i < all.count; ++i)
                if (below(4))
                    q.facts[q.count++] = all.facts[i];
            if (q.count) {
                q.facts[q.count] = q.facts[below(q.count)];
                q.facts[q.count++].form.constant += (NLWide)below(3) - 1;
            }
            q.goal.constant += (NLWide)below(3) - 1;
            for (size_t i = 0; i < q.count; ++i)
                q.facts[i].next = i + 1 < q.count ? &q.facts[i + 1] : NULL;
            const NLLinearFact *const facts = q.count ? q.facts : NULL;
            const NLLinearSearch how = {.maximum = maximum_of,
                                        .atoms = q.maximum,
                                        .rounds = true,
                                        .failed = &ran_out,
                                        .examples = &examples};
            for (int kind = 0; kind < KINDS; kind += 2) {
                const NLLinearForm *const goal = kind ? NULL : &q.goal;
                const Search search = {.facts = facts, .how = how};
                const bool seen = kept_example(&search, goal);
                const NLLinearAnswer answer =
                    kind ? nl_linear_contradicts(facts, how)
                         : nl_linear_proves(facts, goal, how);
                require(!seen || answer == NL_LINEAR_NO, "kept: not used");
                require(!seen || has_values(&q, atoms, goal, false),
                        "kept: other values");
                /* Without what another fact says, nothing is lost. */
                NLLinearFact *const distinct = distinct_facts(facts, &ran_out);
                const Search fewer = {.facts = distinct, .how = how};
                require(decide(&fewer, goal) + decide(&search, goal) !=
                            NL_LINEAR_NO + NL_LINEAR_YES,
                        "kept: a fact is missing");
                free(distinct);
                require(decide(&search, goal) != NL_LINEAR_NO ||
                            kept_example(&search, goal),
                        "kept: not for the same question");
                require(answer != NL_LINEAR_YES ||
                            !has_values(&q, atoms, goal, true),
                        "kept: a proof of what is wrong");
                kept += seen;
                ++asked;
            }
        }
        nl_linear_forget(&examples);
        require(!examples.kept[0].values, "kept: forgotten");
    }
    printf("kept: %zu of %zu answered by earlier values\n", kept, asked);
    require(kept && kept < asked, "kept: seen");
}

/* Facts that contradict each other prove anything, but nothing that agrees. */
static void check_agreed(void)
{
    static Question q;
    for (size_t facts = 2; facts < 20; ++facts) {
        memset(&q, 0, sizeof(q));
        for (size_t i = 0; i < ATOMS; ++i)
            q.maximum[i] = 100;
        /* x0 < x1 < ... < x0, and the goal is x0 + 5 <= x1 */
        for (size_t i = 0; i < facts; ++i)
            q.facts[q.count++].form = form(i, 1, (i + 1) % facts, -1, 1);
        q.goal = form(0, 1, 1, -1, 5);
        q.kind = 1;
        require(ask(&q) != NL_LINEAR_YES, "a proof from a contradiction");
        q.kind = 2;
        require(ask(&q) == NL_LINEAR_YES, "agreed: contradicts");
        /* The same with the goal among the facts. */
        q.facts[q.count++].form = q.goal;
        q.kind = 1;
        require(ask(&q) == NL_LINEAR_YES, "a proof beside a contradiction");
    }
}

/* What values_hold has to say of the values that the rows tell. */
static bool seen_values(const Tableau *t, const Question *q)
{
    NLWide x[ATOMS] = {0};
    for (size_t r = 0; r < t->rows; ++r) {
        const NLWide *const cells = &t->cells[r * (t->columns + 2)];
        if (t->row_names[r] < t->columns && cells[1] % cells[0])
            return false;
        if (t->row_names[r] < t->columns)
            x[t->atoms[t->row_names[r]]] = cells[1] / cells[0];
    }
    for (size_t i = 0; i < ATOMS; ++i)
        if (x[i] < 0 || x[i] > q->maximum[i])
            return false;
    for (size_t i = 0; i < q->count; ++i)
        if (!q->facts[i].unequal && value_of(&q->facts[i].form, x) > 0)
            return false;
    return value_of(&q->goal, x) > 0;
}

/* Every number of a proof counts, whoever wrote it down. */
static void check_rows(void)
{
    static Question q;
    size_t proofs = 0, changed = 0;
    for (size_t round = 0; round < 3000; ++round) {
        size_t atoms, row, used;
        make_small(&q, &atoms);
        for (size_t i = 0; i < q.count; ++i)
            q.facts[i].next = i + 1 < q.count ? &q.facts[i + 1] : NULL;
        const Search search = {
            .facts = q.facts,
            .how = {maximum_of, q.maximum, q.rounds, NULL, NULL, &ran_out}};
        Tableau t = {.failed = &ran_out};
        require(tableau_start(&t, &search, &q.goal), "rows: start");
        /* The row of a value below zero is no proof while a column can help. */
        const bool wrong = has_values(&q, atoms, &q.goal, false);
        for (size_t step = 0; step < 8; ++step) {
            for (size_t r = 0; r < t.rows; ++r)
                require(!wrong ||
                            !proof_holds(&t, &search, r, &q.goal, NULL, &used),
                        "rows: another row");
            const size_t r = below(t.rows), c = below(t.columns + !t.columns);
            if (t.columns && t.cells[r * (t.columns + 2) + 2 + c] > 0)
                require(exchange(&t, r, c), "rows: exchange");
        }
        const TableauAnswer solved = tableau_solve(&t, &row, NULL);
        for (size_t r = 0; solved == TABLEAU_VALUES && r < t.rows; ++r)
            for (int change = -1; change < 2; ++change) {
                NLWide *const value = &t.cells[r * (t.columns + 2) + 1];
                *value += change;
                require(values_hold(&t, &search, &q.goal) ==
                            seen_values(&t, &q),
                        "rows: values");
                *value -= change;
            }
        if (solved == TABLEAU_PROOF) {
            require(proof_holds(&t, &search, row, &q.goal, NULL, &used),
                    "rows: a proof");
            ++proofs;
            NLWide *const cells = &t.cells[row * (t.columns + 2)];
            for (size_t i = 0; i < t.columns + 2; ++i) {
                if (i == 1) /* the value, which nothing reads again */
                    continue;
                for (int sign = -1; sign < 2; sign += 2) {
                    cells[i] += sign;
                    /* Another proof is one only if the numbers say so. */
                    if (!proof_holds(&t, &search, row, &q.goal, NULL, &used))
                        ++changed;
                    else
                        require(!wrong, "rows: a wrong proof");
                    cells[i] -= sign;
                }
            }
        }
        /* A row of any numbers is a proof only of what has no values. */
        for (size_t r = 0; r < t.rows; ++r) {
            NLWide *const cells = &t.cells[r * (t.columns + 2)];
            for (size_t i = 0; i < t.columns + 2; ++i)
                cells[i] = i && below(3) ? 0 : i ? -(NLWide)below(3) : 1;
            require(!proof_holds(&t, &search, r, &q.goal, NULL, &used) ||
                        !wrong,
                    "rows: a proof of what is wrong");
        }
        tableau_free(&t);
    }
    printf("rows: %zu proofs, %zu changed ones refused\n", proofs, changed);
    require(proofs && changed, "rows: seen");
}

/* A decision tells which facts it used, and only values that it has seen. */
static void check_decisions(void)
{
    static Question q;
    memset(&q, 0, sizeof(q));
    for (size_t i = 0; i < ATOMS; ++i)
        q.maximum[i] = 100;
    /* 1 <= 2 * x0 + 2 * x1 <= 1 has values, but no integers */
    q.facts[0].form = form(0, 2, 1, 2, -1);
    q.facts[1].form = form(0, -2, 1, -2, 1);
    q.facts[0].next = &q.facts[1];
    const Search search = {
        .facts = q.facts,
        .how = {maximum_of, q.maximum, q.rounds, NULL, NULL, &ran_out}};
    require(decide(&search, NULL) == NL_LINEAR_LIMIT, "no integers");
    /* x0 <= x1 <= x2, and x0 <= x2 as the goal: both facts, but no other. */
    memset(q.facts, 0, sizeof(q.facts));
    q.facts[0].form = form(0, 1, 1, -1, 0);
    q.facts[1].form = form(1, 1, 2, -1, 0);
    q.facts[2].form = form(4, 1, 5, -1, 0);
    q.facts[0].next = &q.facts[1];
    q.facts[1].next = &q.facts[2];
    q.goal = form(0, 1, 2, -1, 0);
    Tableau t = {.failed = &ran_out};
    NLLinearFact used[3];
    size_t row = 0, count = 0;
    require(tableau_start(&t, &search, &q.goal) &&
                tableau_solve(&t, &row, NULL) == TABLEAU_PROOF &&
                proof_holds(&t, &search, row, &q.goal, used, &count) &&
                count == 2,
            "the facts of a decision");
    for (size_t i = 0; i < count; ++i)
        require(nl_linear_same(&used[i].form, &q.facts[0].form) ||
                    nl_linear_same(&used[i].form, &q.facts[1].form),
                "another fact of a decision");
    tableau_free(&t);
}

/* Without memory there is a limit, and never another answer. */
static void check_memory(void)
{
    static Question q;
    size_t failed = 0;
    for (size_t facts = 9; facts < 20; ++facts)
        for (int kind = 0; kind < KINDS; ++kind) {
            memset(&q, 0, sizeof(q));
            for (size_t i = 0; i < ATOMS; ++i)
                q.maximum[i] = 100;
            for (size_t i = 0; i < facts; ++i)
                q.facts[q.count++].form =
                    form(i, 1, (i + 1) % (facts + (kind < 2)), -1, kind == 2);
            q.goal = form(0, 1, facts, -1, 0);
            q.kind = kind;
            for (fail_from = 1; fail_from < 40; ++fail_from) {
                allocations = 0;
                const NLLinearAnswer answer = ask(&q);
                if (allocations < fail_from)
                    require(answer == NL_LINEAR_YES, "memory: enough");
                else
                    require(answer == NL_LINEAR_LIMIT, "memory: too little");
                require(ran_out == (allocations >= fail_from), "memory: told");
                failed += answer == NL_LINEAR_LIMIT;
            }
        }
    fail_from = 0;
    require(failed, "memory: seen");
}

int main(void)
{
    check_example();
    check_sizes();
    check_limits();
    check_values();
    check_kept();
    check_agreed();
    check_rows();
    check_decisions();
    check_memory();
    puts("PASS");
    return 0;
}
