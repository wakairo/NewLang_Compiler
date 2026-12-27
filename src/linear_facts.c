#include "linear_facts.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* A proof combines the goal with at most this many facts. The number of
 * attempted combinations bounds the whole search. A search that would have
 * needed more of either has no answer. */
enum {
    MAX_COMBINED_FACTS = 8,
    MAX_COMBINATIONS = 20000,
    /* A search that ends before this many is not worth remembering. */
    SHORT_COMBINATIONS = 256,
    MEMORY_ANSWERS = 1024,
    MEMORY_WORDS = 1 << 20, /* of 8 bytes */
    EXAMPLE_VALUES = 256,
    EXAMPLE_ROUNDS = 64,
    MAX_EXCHANGES = 2000
};

typedef struct {
    const NLLinearFact *facts;
    NLLinearMaximum maximum;
    const void *atoms;
    size_t combinations, limit;
    bool cut;           /* something was not tried because of a limit */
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

/* Values for all atoms of some forms. */
typedef struct {
    size_t count;
    struct {
        size_t atom;
        NLWide value, maximum;
    } values[EXAMPLE_VALUES];
} Example;

static NLWide *example_value(Example *example, const Search *search,
                             size_t atom, NLWide *maximum)
{
    size_t i = 0;
    while (i < example->count && example->values[i].atom != atom)
        ++i;
    if (i == EXAMPLE_VALUES)
        return NULL;
    if (i == example->count) {
        example->values[i].atom = atom;
        example->values[i].value = 0;
        example->values[i].maximum = search->maximum(search->atoms, atom);
        ++example->count;
    }
    *maximum = example->values[i].maximum;
    return &example->values[i].value;
}

/* Changes the values until the form is at most zero. A larger value of what it
 * takes away comes first, because every value starts as zero. Each round starts
 * with another atom, so that two forms cannot undo each other for ever. */
static bool example_repair(Example *example, const Search *search,
                           const NLLinearForm *form, size_t round,
                           bool *changed)
{
    NLWide sum = form->constant, maximum = 0;
    for (size_t i = 0; i < form->count; ++i) {
        const NLWide *const value =
            example_value(example, search, form->terms[i].atom, &maximum);
        if (!value || !add_product(&sum, *value, form->terms[i].factor))
            return false;
    }
    for (int raise = 1; raise >= 0 && sum > 0; --raise)
        for (size_t n = 0; n < form->count && sum > 0; ++n) {
            const size_t i = (n + round) % form->count;
            const NLWide factor = form->terms[i].factor;
            NLWide *const value =
                example_value(example, search, form->terms[i].atom, &maximum);
            const NLWide size = factor < 0 ? -factor : factor;
            const NLWide room = raise ? maximum - *value : *value;
            if ((factor < 0) != raise || !room)
                continue;
            const NLWide needed = sum / size + (sum % size > 0);
            const NLWide step = needed < room ? needed : room;
            *value += raise ? step : -step;
            sum -= step * size;
            *changed = true;
        }
    return sum <= 0;
}

/* Changes one value if the form is zero. */
static bool example_part(Example *example, const Search *search,
                         const NLLinearForm *form, size_t round, bool *changed)
{
    NLWide sum = form->constant, maximum = 0, *value = NULL;
    for (size_t n = 0; n < form->count; ++n) {
        const size_t i = (n + round) % form->count;
        value = example_value(example, search, form->terms[i].atom, &maximum);
        if (!value || !add_product(&sum, *value, form->terms[i].factor))
            return false;
    }
    if (sum)
        return true;
    if (!value || !maximum)
        return false;
    *value += *value < maximum ? 1 : -1;
    *changed = true;
    return true;
}

/* The value of the form, unless it has none here. */
static bool example_sum(const Example *example, const NLLinearForm *form,
                        NLWide *sum)
{
    *sum = form->constant;
    for (size_t i = 0; i < form->count; ++i) {
        size_t v = 0;
        while (v < example->count &&
               example->values[v].atom != form->terms[i].atom)
            ++v;
        if (v == example->count ||
            !add_product(sum, example->values[v].value, form->terms[i].factor))
            return false;
    }
    return true;
}

/* Reads every fact again, however the values were found. */
static bool example_holds(const Example *example, const Search *search,
                          const NLLinearForm *wrong)
{
    NLWide sum;
    for (size_t i = 0; i < example->count; ++i)
        if (example->values[i].value < 0 ||
            example->values[i].value >
                search->maximum(search->atoms, example->values[i].atom))
            return false;
    for (const NLLinearFact *f = search->facts; f; f = f->next)
        if (!example_sum(example, &f->form, &sum) ||
            (f->unequal ? !sum : sum > 0))
            return false;
    return !wrong || (example_sum(example, wrong, &sum) && sum <= 0);
}

/* Whether some values of the types make every fact true, and the goal wrong if
 * there is one. They show that there is no proof. That none were found shows
 * nothing. */
static bool has_example(const Search *search, const NLLinearForm *goal)
{
    Example example;
    example.count = 0;
    NLLinearForm wrong = {.constant = 1};
    if (goal && !nl_linear_add(&wrong, goal, -1))
        return false;
    bool changed = true;
    for (size_t round = 0; changed && round < EXAMPLE_ROUNDS; ++round) {
        changed = false;
        if (goal && !example_repair(&example, search, &wrong, round, &changed))
            return false;
        for (const NLLinearFact *f = search->facts; f; f = f->next)
            if (!(f->unequal ? example_part : example_repair)(
                    &example, search, &f->form, round, &changed))
                return false;
    }
    return example_holds(&example, search, goal ? &wrong : NULL);
}

static bool at_most_zero(Search *, const NLLinearForm *goal, size_t depth);

/* A deeper search tries everything again, so only its limits count. */
static void search_deeper(Search *search)
{
    if (search->combinations < search->limit)
        search->cut = false;
}

static bool contradicts(Search *search)
{
    for (size_t depth = 0; depth < MAX_COMBINED_FACTS; ++depth) {
        search_deeper(search);
        for (const NLLinearFact *f = search->facts; f; f = f->next) {
            /* One is at most this form, because the fact is not positive. */
            NLLinearForm rest = {.constant = 1};
            if (f->unequal)
                continue;
            if (!nl_linear_add(&rest, &f->form, -1))
                search->cut = true;
            else if (at_most_zero(search, &rest, depth))
                return true;
        }
    }
    return false;
}

/* Both searches share one limit. */
static bool used_facts_agree(Search *search)
{
    Search used = *search;
    used.facts = NULL;
    used.used = NULL;
    used.cut = false;
    for (size_t i = 0; i < search->used_count; ++i) {
        search->used[i].next = used.facts;
        used.facts = &search->used[i];
    }
    const bool agree =
        has_example(&used, NULL) || (!contradicts(&used) && !used.cut);
    search->combinations = used.combinations;
    search->cut |= used.cut;
    return agree;
}

/* With fact <= 0, the goal is at most zero if the remaining sum is. */
static bool combine(Search *search, const NLLinearForm *goal,
                    const NLLinearForm *fact, size_t atom, size_t depth)
{
    if (search->combinations == search->limit) {
        search->cut = true;
        return false;
    }
    ++search->combinations;
    const NLWide needed = factor_of(goal, atom);
    const NLWide given = factor_of(fact, atom);
    if (!given || (given > 0) != (needed > 0))
        return false;
    NLLinearForm rest = {0};
    if (!nl_linear_add(&rest, goal, given < 0 ? -given : given) ||
        !nl_linear_add(&rest, fact, needed < 0 ? needed : -needed)) {
        search->cut = true;
        return false;
    }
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
    if (!depth) {
        search->cut |= goal->count > 0;
        return false;
    }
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
    for (size_t depth = 0; depth <= MAX_COMBINED_FACTS; ++depth) {
        search_deeper(search);
        if (at_most_zero(search, goal, depth))
            return true;
    }
    return false;
}

struct NLLinearKnown {
    uint64_t *input; /* null in an empty place */
    size_t words;
    NLLinearAnswer answer;
};

void nl_linear_forget(NLLinearMemory *memory)
{
    for (size_t i = 0; memory->answers && i < MEMORY_ANSWERS; ++i)
        free(memory->answers[i].input);
    free(memory->answers);
    *memory = (NLLinearMemory){0};
}

/* Appends to the input, or only counts its words without one. */
static void write_word(uint64_t *input, size_t *words, uint64_t word)
{
    if (input)
        input[*words] = word;
    ++*words;
}

static void write_wide(uint64_t *input, size_t *words, NLWide value)
{
    write_word(input, words, (uint64_t)value);
    write_word(input, words, (uint64_t)(value >> 64));
}

static void write_form(uint64_t *input, size_t *words, const Search *search,
                       const NLLinearForm *form)
{
    write_word(input, words, form->count);
    for (size_t i = 0; i < form->count; ++i) {
        const size_t atom = form->terms[i].atom;
        write_word(input, words, atom);
        write_wide(input, words, form->terms[i].factor);
        write_wide(input, words, search->maximum(search->atoms, atom));
    }
    write_wide(input, words, form->constant);
}

/* Everything that the answer depends on. No search reads an unequal fact. The
 * limits are constants, and an atom outside the forms never comes up. */
static size_t write_input(uint64_t *input, const Search *search,
                          const NLLinearForm *goal)
{
    size_t words = 0;
    write_word(input, &words, !goal ? 0 : search->used ? 1 : 2);
    if (goal)
        write_form(input, &words, search, goal);
    for (const NLLinearFact *f = search->facts; f; f = f->next)
        if (!f->unequal)
            write_form(input, &words, search, &f->form);
    return words;
}

/* This only chooses the place. */
static size_t place_of(const uint64_t *input, size_t words)
{
    uint64_t hash = 0;
    for (size_t i = 0; i < words; ++i) {
        hash = (hash ^ input[i]) * UINT64_C(0x9E3779B97F4A7C15);
        hash ^= hash >> 32;
    }
    return hash % MEMORY_ANSWERS;
}

/* Without a goal, whether the facts contradict each other. */
static NLLinearAnswer search_all(Search *search, const NLLinearForm *goal,
                                 size_t limit)
{
    search->limit = limit;
    search->combinations = 0;
    search->cut = false;
    if (goal ? proves(search, goal) : contradicts(search))
        return NL_LINEAR_YES;
    return search->cut ? NL_LINEAR_LIMIT : NL_LINEAR_NO;
}

/* An exact decision for values that need not be integers. Every fact, every
 * type and the wrong goal become a quantity that is not negative, and so is
 * every atom. A row says what a positive multiple of its own quantity is, as a
 * sum of the quantities that name the columns. Those are zero in the values
 * under trial. A row whose value is negative then needs a larger column. If no
 * column can help, the row is the proof: it writes a negative number as a sum
 * of quantities that are not negative. The first row and the first column that
 * qualify keep the walk from coming back (Bland). */
typedef struct {
    const NLLinearFact **facts;
    size_t *atoms;
    size_t fact_count, atom_count, rows, columns;
    size_t *row_names, *column_names; /* atoms first, then the rows */
    NLWide *cells; /* a row: multiple, constant, then one factor a column */
} Tableau;

static void tableau_free(Tableau *t)
{
    free(t->facts);
    free(t->atoms);
    free(t->row_names);
    free(t->cells);
}

static bool add_atoms(Tableau *t, const NLLinearForm *form, size_t *capacity)
{
    for (size_t i = 0; i < form->count; ++i) {
        size_t low = 0, high = t->atom_count;
        while (low < high) {
            const size_t middle = low + (high - low) / 2;
            if (t->atoms[middle] < form->terms[i].atom)
                low = middle + 1;
            else
                high = middle;
        }
        if (low < t->atom_count && t->atoms[low] == form->terms[i].atom)
            continue;
        if (t->atom_count == *capacity) {
            const size_t more = *capacity ? *capacity * 2 : 32;
            size_t *const atoms = realloc(t->atoms, more * sizeof(*atoms));
            if (!atoms)
                return false;
            t->atoms = atoms;
            *capacity = more;
        }
        memmove(&t->atoms[low + 1], &t->atoms[low],
                (t->atom_count - low) * sizeof(*t->atoms));
        t->atoms[low] = form->terms[i].atom;
        ++t->atom_count;
    }
    return true;
}

static size_t column_of(const Tableau *t, size_t atom)
{
    size_t low = 0, high = t->atom_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (t->atoms[middle] < atom)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static void set_row(Tableau *t, size_t row, const NLLinearForm *form,
                    NLWide sign, NLWide constant)
{
    NLWide *const cells = &t->cells[row * (t->columns + 2)];
    cells[0] = 1;
    cells[1] = sign * form->constant + constant;
    for (size_t i = 0; i < form->count; ++i)
        cells[2 + column_of(t, form->terms[i].atom)] =
            sign * form->terms[i].factor;
}

static NLWide common_factor(NLWide a, NLWide b)
{
    a = a < 0 ? -a : a;
    b = b < 0 ? -b : b;
    while (b) {
        const NLWide rest = a % b;
        a = b;
        b = rest;
    }
    return a;
}

static void divide_row(NLWide *cells, size_t count)
{
    NLWide common = 0;
    for (size_t i = 0; i < count && common != 1; ++i)
        if (cells[i])
            common = common_factor(cells[i], common);
    if (common > 1)
        for (size_t i = 0; i < count; ++i)
            cells[i] /= common;
}

/* The row and the column exchange their quantities. */
static bool exchange(Tableau *t, size_t row, size_t column)
{
    const size_t width = t->columns + 2, at = column + 2;
    NLWide *const pivot = &t->cells[row * width];
    const NLWide factor = pivot[at]; /* positive */
    /* multiple * own = rest + factor * other, so
     * factor * other = multiple * own - rest. */
    for (size_t i = 1; i < width; ++i)
        pivot[i] = -pivot[i];
    pivot[at] = pivot[0];
    pivot[0] = factor;
    for (size_t r = 0; r < t->rows; ++r) {
        NLWide *const cells = &t->cells[r * width];
        const NLWide other = cells[at];
        if (r == row || !other)
            continue;
        const NLWide common = common_factor(other, factor);
        const NLWide scale = factor / common, times = other / common;
        cells[at] = 0;
        for (size_t i = 0; i < width; ++i) {
            NLWide sum = 0;
            if ((cells[i] && !add_product(&sum, cells[i], scale)) ||
                (i && pivot[i] && !add_product(&sum, pivot[i], times)))
                return false;
            cells[i] = sum;
        }
        divide_row(cells, width);
    }
    const size_t name = t->row_names[row];
    t->row_names[row] = t->column_names[column];
    t->column_names[column] = name;
    return true;
}

typedef enum {
    TABLEAU_UNKNOWN,
    TABLEAU_VALUES,
    TABLEAU_PROOF
} TableauAnswer;

static bool tableau_start(Tableau *t, const Search *search,
                          const NLLinearForm *goal)
{
    size_t capacity = 0, count = 0;
    for (const NLLinearFact *f = search->facts; f; f = f->next)
        count += !f->unequal;
    t->facts = malloc((count + 1) * sizeof(*t->facts));
    if (!t->facts || (goal && !add_atoms(t, goal, &capacity)))
        return false;
    for (const NLLinearFact *f = search->facts; f; f = f->next)
        if (!f->unequal) {
            t->facts[t->fact_count++] = f;
            if (!add_atoms(t, &f->form, &capacity))
                return false;
        }
    t->columns = t->atom_count;
    t->rows = t->fact_count + t->atom_count + (goal != NULL);
    t->row_names = malloc((t->rows + t->columns) * sizeof(*t->row_names));
    t->cells = calloc(t->rows * (t->columns + 2) + 1, sizeof(*t->cells));
    if (!t->row_names || !t->cells)
        return false;
    t->column_names = t->row_names + t->rows;
    for (size_t i = 0; i < t->columns; ++i)
        t->column_names[i] = i;
    for (size_t i = 0; i < t->rows; ++i)
        t->row_names[i] = t->columns + i;
    for (size_t i = 0; i < t->fact_count; ++i)
        set_row(t, i, &t->facts[i]->form, -1, 0);
    for (size_t i = 0; i < t->atom_count; ++i) {
        const NLLinearForm self = {.count = 1, .terms = {{t->atoms[i], 1}}};
        set_row(t, t->fact_count + i, &self, -1,
                search->maximum(search->atoms, t->atoms[i]));
    }
    if (goal)
        set_row(t, t->rows - 1, goal, 1, -1);
    return true;
}

static TableauAnswer tableau_solve(Tableau *t, size_t *proof)
{
    const size_t width = t->columns + 2;
    for (size_t steps = 0; steps < MAX_EXCHANGES; ++steps) {
        size_t row = t->rows, column = t->columns;
        for (size_t r = 0; r < t->rows; ++r)
            if (t->cells[r * width + 1] < 0 &&
                (row == t->rows || t->row_names[r] < t->row_names[row]))
                row = r;
        if (row == t->rows)
            return TABLEAU_VALUES;
        for (size_t c = 0; c < t->columns; ++c)
            if (t->cells[row * width + 2 + c] > 0 &&
                (column == t->columns ||
                 t->column_names[c] < t->column_names[column]))
                column = c;
        if (column == t->columns) {
            *proof = row;
            return TABLEAU_PROOF;
        }
        if (!exchange(t, row, column))
            return TABLEAU_UNKNOWN;
    }
    return TABLEAU_UNKNOWN;
}

/* Reads the original forms again, however the row was found. The quantities
 * times their factors have to leave a negative number and no atom. */
static bool proof_holds(const Tableau *t, const Search *search, size_t row,
                        const NLLinearForm *goal, NLLinearFact *used,
                        size_t *used_count)
{
    const NLWide *const cells = &t->cells[row * (t->columns + 2)];
    NLWide *const sum = calloc(t->atom_count + 1, sizeof(*sum));
    bool holds = sum != NULL;
    *used_count = 0;
    for (size_t i = 0; holds && i <= t->columns; ++i) {
        const size_t name = i ? t->column_names[i - 1] : t->row_names[row];
        const NLWide factor = i ? -cells[1 + i] : cells[0];
        holds = factor >= 0;
        if (!holds || !factor)
            continue;
        if (name < t->columns) {
            holds = add_product(&sum[name], factor, 1);
            continue;
        }
        const size_t at = name - t->columns;
        if (at >= t->fact_count && at < t->fact_count + t->atom_count) {
            const size_t atom = at - t->fact_count;
            holds = add_product(&sum[atom], factor, -1) &&
                    add_product(&sum[t->atom_count],
                                search->maximum(search->atoms, t->atoms[atom]),
                                factor);
            continue;
        }
        const bool wrong = at >= t->fact_count;
        const NLLinearForm *const form = wrong ? goal : &t->facts[at]->form;
        const NLWide times = wrong ? factor : -factor;
        holds = form && add_product(&sum[t->atom_count], form->constant, times);
        if (holds && wrong)
            holds = add_product(&sum[t->atom_count], factor, -1);
        for (size_t j = 0; holds && j < form->count; ++j)
            holds = add_product(&sum[column_of(t, form->terms[j].atom)],
                                form->terms[j].factor, times);
        if (holds && !wrong && used)
            used[(*used_count)++] = (NLLinearFact){.form = *form};
    }
    for (size_t i = 0; holds && i < t->atom_count; ++i)
        holds = !sum[i];
    holds = holds && sum[t->atom_count] < 0;
    free(sum);
    return holds;
}

/* Integers of the types that make every fact true that a proof can use, and
 * the goal wrong. */
static bool values_hold(const Tableau *t, const Search *search,
                        const NLLinearForm *goal)
{
    const size_t width = t->columns + 2;
    NLWide *const values = calloc(t->atom_count + 1, sizeof(*values));
    bool holds = values != NULL;
    for (size_t r = 0; holds && r < t->rows; ++r) {
        const NLWide *const cells = &t->cells[r * width];
        if (t->row_names[r] >= t->columns)
            continue;
        holds = cells[1] % cells[0] == 0;
        values[t->row_names[r]] = cells[1] / cells[0];
    }
    for (size_t i = 0; holds && i < t->atom_count; ++i)
        holds = values[i] >= 0 &&
                values[i] <= search->maximum(search->atoms, t->atoms[i]);
    for (size_t i = 0; holds && i < t->fact_count + (goal != NULL); ++i) {
        const NLLinearForm *const form =
            i < t->fact_count ? &t->facts[i]->form : goal;
        NLWide sum = form->constant;
        for (size_t j = 0; holds && j < form->count; ++j)
            holds = add_product(&sum, values[column_of(t, form->terms[j].atom)],
                                form->terms[j].factor);
        holds = holds && (i < t->fact_count ? sum <= 0 : sum > 0);
    }
    free(values);
    return holds;
}

static NLLinearAnswer decide(const Search *search, const NLLinearForm *goal)
{
    Tableau t = {0};
    size_t row = 0, used_count = 0;
    NLLinearAnswer answer = NL_LINEAR_LIMIT;
    if (!tableau_start(&t, search, goal))
        goto done;
    const TableauAnswer found = tableau_solve(&t, &row);
    if (found == TABLEAU_VALUES && values_hold(&t, search, goal))
        answer = NL_LINEAR_NO;
    if (found == TABLEAU_PROOF) {
        NLLinearFact *const used =
            search->used ? malloc((t.fact_count + 1) * sizeof(*used)) : NULL;
        if ((!search->used || used) &&
            proof_holds(&t, search, row, goal, used, &used_count)) {
            answer = NL_LINEAR_YES;
            if (search->used) {
                Search agree = *search;
                agree.facts = NULL;
                agree.used = NULL;
                for (size_t i = 0; i < used_count; ++i) {
                    used[i].next = agree.facts;
                    agree.facts = &used[i];
                }
                if (decide(&agree, NULL) != NL_LINEAR_NO)
                    answer = NL_LINEAR_LIMIT;
            }
        }
        free(used);
    }
done:
    tableau_free(&t);
    return answer;
}

static NLLinearAnswer search_once(Search *search, const NLLinearForm *goal,
                                  NLLinearMemory *memory)
{
    /* A yes or no from a small limit is the same as from a large one. */
    const NLLinearAnswer early = search_all(search, goal, SHORT_COMBINATIONS);
    if (early != NL_LINEAR_LIMIT)
        return early;
    if (has_example(search, goal))
        return NL_LINEAR_NO;
    const NLLinearAnswer decided = decide(search, goal);
    if (decided != NL_LINEAR_LIMIT)
        return decided;
    if (!memory)
        return search_all(search, goal, MAX_COMBINATIONS);
    if (!memory->answers)
        memory->answers = calloc(MEMORY_ANSWERS, sizeof(*memory->answers));
    const size_t words = write_input(NULL, search, goal);
    uint64_t *const input = memory->answers && words <= MEMORY_WORDS
                                ? malloc(words * sizeof(*input))
                                : NULL;
    if (!input)
        return search_all(search, goal, MAX_COMBINATIONS);
    write_input(input, search, goal);
    struct NLLinearKnown *const known =
        &memory->answers[place_of(input, words)];
    if (known->input && known->words == words &&
        !memcmp(known->input, input, words * sizeof(*input))) {
        free(input);
        return known->answer;
    }
    const NLLinearAnswer answer = search_all(search, goal, MAX_COMBINATIONS);
    memory->words -= known->words;
    free(known->input);
    *known = (struct NLLinearKnown){0};
    if (words > MEMORY_WORDS - memory->words) {
        free(input);
        return answer;
    }
    memory->words += words;
    *known = (struct NLLinearKnown){input, words, answer};
    return answer;
}

NLLinearAnswer nl_linear_proves(const NLLinearFact *facts,
                                const NLLinearForm *goal,
                                NLLinearMaximum maximum, const void *atoms,
                                NLLinearMemory *memory)
{
    Search search = {.facts = facts, .maximum = maximum, .atoms = atoms};
    return search_once(&search, goal, memory);
}

NLLinearAnswer nl_linear_agreed(const NLLinearFact *facts,
                                const NLLinearForm *goal,
                                NLLinearMaximum maximum, const void *atoms,
                                NLLinearMemory *memory)
{
    NLLinearFact used[MAX_COMBINED_FACTS] = {0};
    Search search = {
        .facts = facts, .maximum = maximum, .atoms = atoms, .used = used};
    return search_once(&search, goal, memory);
}

NLLinearAnswer nl_linear_contradicts(const NLLinearFact *facts,
                                     NLLinearMaximum maximum, const void *atoms,
                                     NLLinearMemory *memory)
{
    Search search = {.facts = facts, .maximum = maximum, .atoms = atoms};
    return search_once(&search, NULL, memory);
}
