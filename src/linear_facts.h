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

/* The form is at most zero, or it is not zero. A list is immutable. Most facts
 * are in many lists, and a form is large, so they share it. */
typedef struct NLLinearFact {
    const struct NLLinearFact *next;
    const NLLinearForm *form;
    bool unequal;
} NLLinearFact;

/* False when the result has too many terms or leaves the wide range. */
bool nl_linear_add(NLLinearForm *sum, const NLLinearForm *form, NLWide factor);

/* What is left to show that the goal is at most zero, once the fact says what
 * it does of this atom. False when the fact bounds it the other way, or when
 * the rest leaves the wide range, which also sets the flag. */
bool nl_linear_without(const NLLinearForm *goal, const NLLinearForm *fact,
                       size_t atom, NLLinearForm *rest, bool *cut);

/* An upper bound of the type of each atom. */
typedef NLWide (*NLLinearMaximum)(const void *atoms, size_t atom);

/* A search ends with a proof, or after it tried everything that it can combine,
 * or at the limit of its work. The limit says nothing about the question. So a
 * caller that needs to know that there is no proof has to compare with NO. */
typedef enum {
    NL_LINEAR_NO,
    NL_LINEAR_YES,
    NL_LINEAR_LIMIT
} NLLinearAnswer;

/* Values that made some facts true, and maybe a goal wrong. The next question
 * of one inquiry mostly has nearly the same facts, so they often answer it too.
 * Starts as zero, and holds for one table of atoms. */
enum {
    NL_LINEAR_EXAMPLES = 16
};
typedef struct {
    size_t next;
    struct {
        size_t count; /* the atoms after these have the value zero */
        NLWide *values;
    } kept[NL_LINEAR_EXAMPLES];
} NLLinearExamples;
void nl_linear_forget(NLLinearExamples *);

/* How to search. */
typedef struct {
    NLLinearMaximum maximum;
    const void *atoms;
    /* Each time that facts are combined, use that the goal is an integer. */
    bool rounds;
    size_t *work; /* NULL, or the steps so far */
    size_t *room; /* NULL, or how many facts may still be looked at */
    bool *failed; /* set where memory ran out, which answers LIMIT */
    NLLinearExamples *examples; /* NULL, or those of this inquiry */
} NLLinearSearch;

/* A yes is a proof from the facts, whatever way it was found. */
NLLinearAnswer nl_linear_proves(const NLLinearFact *facts,
                                const NLLinearForm *goal, NLLinearSearch);
/* The same from facts that do not contradict each other. The list may hold
 * others that do, in any order. */
NLLinearAnswer nl_linear_agreed(const NLLinearFact *facts,
                                const NLLinearForm *goal, NLLinearSearch);
NLLinearAnswer nl_linear_contradicts(const NLLinearFact *facts, NLLinearSearch);
bool nl_linear_same(const NLLinearForm *a, const NLLinearForm *b);

#endif
