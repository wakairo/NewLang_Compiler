#ifndef NEWLANG_LINEAR_FACTS_H
#define NEWLANG_LINEAR_FACTS_H

#include <stdbool.h>
#include <stddef.h>

/* Exact integers wider than any source quantity. A calculation that leaves
 * this range proves nothing. */
__extension__ typedef __int128 NLWide;

/* The sum of its terms and the constant. An atom stands for one evaluated,
 * nonnegative integer. */
enum {
    NL_LINEAR_TERMS = 8
};
typedef struct {
    size_t count;
    struct {
        size_t atom;
        NLWide factor;
    } terms[NL_LINEAR_TERMS]; /* ascending atoms, nonzero factors */
    NLWide constant;
} NLLinearForm;

/* The form is at most zero, or it is not zero. A list is immutable. */
typedef struct NLLinearFact {
    const struct NLLinearFact *next;
    NLLinearForm form;
    bool unequal;
} NLLinearFact;

/* False when the result has too many terms or leaves the wide range. */
bool nl_linear_add(NLLinearForm *sum, const NLLinearForm *form, NLWide factor);

/* An upper bound of the type of each atom. */
typedef NLWide (*NLLinearMaximum)(const void *atoms, size_t atom);

/* Facts and goal are combined without a general solver. A search that
 * reaches its limit proves nothing. */
bool nl_linear_proves(const NLLinearFact *facts, const NLLinearForm *goal,
                      NLLinearMaximum maximum, const void *atoms);
/* The same from facts that do not contradict each other. The list may hold
 * others that do, in any order. */
bool nl_linear_agreed(const NLLinearFact *facts, const NLLinearForm *goal,
                      NLLinearMaximum maximum, const void *atoms);
bool nl_linear_contradicts(const NLLinearFact *facts, NLLinearMaximum maximum,
                           const void *atoms);
bool nl_linear_same(const NLLinearForm *a, const NLLinearForm *b);

#endif
