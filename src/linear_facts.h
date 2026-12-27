#ifndef NEWLANG_LINEAR_FACTS_H
#define NEWLANG_LINEAR_FACTS_H

#include <stdbool.h>
#include <stddef.h>

/* Exact integers wider than any source quantity. A calculation that leaves
 * this range proves nothing. */
__extension__ typedef __int128 NLWide;

/* The sum of its terms and the constant. An atom stands for one evaluated,
 * nonnegative integer. A value with more terms than one value may have stands
 * for itself, and a fact of the operation defines it. So a comparison or a
 * question with three values always has a form. */
enum {
    NL_LINEAR_VALUE_TERMS = 8,
    NL_LINEAR_TERMS = 3 * NL_LINEAR_VALUE_TERMS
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

/* Answers of long searches, for others with the same input: the same facts in
 * the same order, the same goal and the same type bounds. Every value of the
 * input is compared, so an answer never becomes stale. It starts as zeros and
 * is bounded. Without it, or when it has no room, a search only takes longer.
 */
typedef struct NLLinearMemory {
    struct NLLinearKnown *answers;
    size_t words; /* of all the inputs in it */
} NLLinearMemory;
void nl_linear_forget(NLLinearMemory *);

/* A search ends with a proof, or after it tried everything that it can combine,
 * or at the limit of its work. The limit says nothing about the question. So a
 * caller that needs to know that there is no proof has to compare with NO. */
typedef enum {
    NL_LINEAR_NO,
    NL_LINEAR_YES,
    NL_LINEAR_LIMIT
} NLLinearAnswer;

/* Facts and goal are combined without a general solver. The memory can be
 * null. */
NLLinearAnswer nl_linear_proves(const NLLinearFact *facts,
                                const NLLinearForm *goal,
                                NLLinearMaximum maximum, const void *atoms,
                                NLLinearMemory *);
/* The same from facts that do not contradict each other. The list may hold
 * others that do, in any order. */
NLLinearAnswer nl_linear_agreed(const NLLinearFact *facts,
                                const NLLinearForm *goal,
                                NLLinearMaximum maximum, const void *atoms,
                                NLLinearMemory *);
NLLinearAnswer nl_linear_contradicts(const NLLinearFact *facts,
                                     NLLinearMaximum maximum, const void *atoms,
                                     NLLinearMemory *);
bool nl_linear_same(const NLLinearForm *a, const NLLinearForm *b);

#endif
