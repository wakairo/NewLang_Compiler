#ifndef NEWLANG_TEST_ORDINARY_READING_H
#define NEWLANG_TEST_ORDINARY_READING_H
#include "../../src/semantic_internal.h"
#include "../../src/syntax_internal.h"
/* The second reading of a unit by the compiler, which has no specialized route.
 * Every call walks its body, so the evidence of each is there to look at. Asked
 * for before the unit is registered. */
static inline void ordinary_reading(NLSemanticContext *context,
                                    NLSyntaxTree *unit)
{
    nl_syntax_ordinary_links(unit);
    context->ordinary_only = true;
    context->with_bodies = true;
}
#endif
