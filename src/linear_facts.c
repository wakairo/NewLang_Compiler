#include "linear_facts.h"

#include <string.h>

/* A proof combines the goal with at most this many facts. The number of
 * attempted combinations bounds the whole search. */
enum {
    MAX_COMBINED_FACTS = 8,
    MAX_COMBINATIONS = 20000
};

typedef struct {
    const NLLinearFact *facts;
    NLLinearMaximum maximum;
    const void *atoms;
    size_t combinations;
    NLLinearFact *used; /* null, or the facts of the proof under way */
    size_t used_count;
} Search;

bool nl_linear_same(const NLLinearForm *a, const NLLinearForm *b)
{
    if (a->count != b->count || a->constant != b->constant)
        return false;
    for (size_t i = 0; i < a->count; ++i)
        if (a->terms[i].atom != b->terms[i].atom ||
            a->terms[i].factor != b->terms[i].factor)
            return false;
    return true;
}

static bool add_product(NLWide *sum, NLWide value, NLWide factor)
{
    const NLWide limit = (NLWide)1 << 120; /* every sign can be reversed */
    NLWide product;
    return !__builtin_mul_overflow(value, factor, &product) &&
           !__builtin_add_overflow(*sum, product, sum) && *sum < limit &&
           *sum > -limit;
}

bool nl_linear_add(NLLinearForm *sum, const NLLinearForm *form, NLWide factor)
{
    NLLinearForm result = {.constant = sum->constant};
    if (!add_product(&result.constant, form->constant, factor))
        return false;
    for (size_t i = 0, j = 0; i < sum->count || j < form->count;) {
        const bool left =
            j == form->count ||
            (i < sum->count && sum->terms[i].atom <= form->terms[j].atom);
        const bool right =
            i == sum->count ||
            (j < form->count && form->terms[j].atom <= sum->terms[i].atom);
        const size_t atom = left ? sum->terms[i].atom : form->terms[j].atom;
        NLWide value = left ? sum->terms[i++].factor : 0;
        if (right && !add_product(&value, form->terms[j++].factor, factor))
            return false;
        if (!value)
            continue;
        if (result.count == NL_LINEAR_TERMS)
            return false;
        result.terms[result.count].atom = atom;
        result.terms[result.count++].factor = value;
    }
    *sum = result;
    return true;
}

static NLWide factor_of(const NLLinearForm *form, size_t atom)
{
    for (size_t i = 0; i < form->count; ++i)
        if (form->terms[i].atom == atom)
            return form->terms[i].factor;
    return 0;
}

/* The terms are integers, so a common factor also rounds the constant. */
static void reduce(NLLinearForm *form)
{
    NLWide common = 0;
    for (size_t i = 0; i < form->count; ++i) {
        NLWide value = form->terms[i].factor;
        value = value < 0 ? -value : value;
        while (value) {
            const NLWide rest = common % value;
            common = value;
            value = rest;
        }
    }
    if (common < 2)
        return;
    for (size_t i = 0; i < form->count; ++i)
        form->terms[i].factor /= common;
    const NLWide quotient = form->constant / common;
    form->constant = quotient + (form->constant % common > 0);
}

static bool at_most_zero(Search *, const NLLinearForm *goal, size_t depth);

static bool contradicts(Search *search)
{
    for (size_t depth = 0; depth < MAX_COMBINED_FACTS; ++depth)
        for (const NLLinearFact *f = search->facts; f; f = f->next) {
            /* One is at most this form, because the fact is not positive. */
            NLLinearForm rest = {.constant = 1};
            if (!f->unequal && nl_linear_add(&rest, &f->form, -1) &&
                at_most_zero(search, &rest, depth))
                return true;
        }
    return false;
}

/* Both searches share one limit. */
static bool used_facts_agree(Search *search)
{
    Search used = *search;
    used.facts = NULL;
    used.used = NULL;
    for (size_t i = 0; i < search->used_count; ++i) {
        search->used[i].next = used.facts;
        used.facts = &search->used[i];
    }
    const bool agree = !contradicts(&used);
    search->combinations = used.combinations;
    return agree;
}

/* With fact <= 0, the goal is at most zero if the remaining sum is. */
static bool combine(Search *search, const NLLinearForm *goal,
                    const NLLinearForm *fact, size_t atom, size_t depth)
{
    if (search->combinations == MAX_COMBINATIONS)
        return false;
    ++search->combinations;
    const NLWide needed = factor_of(goal, atom);
    const NLWide given = factor_of(fact, atom);
    if (!given || (given > 0) != (needed > 0))
        return false;
    NLLinearForm rest = {0};
    if (!nl_linear_add(&rest, goal, given < 0 ? -given : given) ||
        !nl_linear_add(&rest, fact, needed < 0 ? needed : -needed))
        return false;
    reduce(&rest);
    if (search->used)
        search->used[search->used_count++].form = *fact;
    const bool found = at_most_zero(search, &rest, depth - 1);
    if (search->used)
        --search->used_count;
    return found;
}

static bool at_most_zero(Search *search, const NLLinearForm *goal, size_t depth)
{
    size_t positive = 0;
    while (positive < goal->count && goal->terms[positive].factor < 0)
        ++positive;
    if (positive == goal->count && goal->constant <= 0)
        return !search->used || used_facts_agree(search);
    if (!depth)
        return false;
    /* Each atom with a positive factor needs an upper bound. Without one, a
     * lower bound of another atom can still outweigh the constant. */
    const size_t first = positive < goal->count ? positive : 0;
    const size_t last = positive < goal->count ? positive + 1 : goal->count;
    for (size_t i = first; i < last; ++i) {
        const size_t atom = goal->terms[i].atom;
        for (const NLLinearFact *f = search->facts; f; f = f->next)
            if (!f->unequal && factor_of(&f->form, atom) &&
                combine(search, goal, &f->form, atom, depth))
                return true;
        if (goal->terms[i].factor > 0) {
            NLLinearForm type = {
                .count = 1, .constant = -search->maximum(search->atoms, atom)};
            type.terms[0].atom = atom;
            type.terms[0].factor = 1;
            if (combine(search, goal, &type, atom, depth))
                return true;
        }
    }
    return false;
}

/* Short proofs first, so an unrelated fact does not use up the search. */
static bool proves(Search *search, const NLLinearForm *goal)
{
    for (size_t depth = 0; depth <= MAX_COMBINED_FACTS; ++depth)
        if (at_most_zero(search, goal, depth))
            return true;
    return false;
}

bool nl_linear_proves(const NLLinearFact *facts, const NLLinearForm *goal,
                      NLLinearMaximum maximum, const void *atoms)
{
    Search search = {.facts = facts, .maximum = maximum, .atoms = atoms};
    return proves(&search, goal);
}

bool nl_linear_agreed(const NLLinearFact *facts, const NLLinearForm *goal,
                      NLLinearMaximum maximum, const void *atoms)
{
    NLLinearFact used[MAX_COMBINED_FACTS] = {0};
    Search search = {
        .facts = facts, .maximum = maximum, .atoms = atoms, .used = used};
    return proves(&search, goal);
}

bool nl_linear_contradicts(const NLLinearFact *facts, NLLinearMaximum maximum,
                           const void *atoms)
{
    Search search = {.facts = facts, .maximum = maximum, .atoms = atoms};
    return contradicts(&search);
}
