#ifndef NEWLANG_DIVISION_USIZE_INTERNAL_H
#define NEWLANG_DIVISION_USIZE_INTERNAL_H
#include "integer_guard_internal.h"

/* A body with more calls is not one of the small quantity programs. It takes
 * the general route. */
enum {
    NL_QUANTITY_MAX_BODY_CALLS = 128,
    NL_QUANTITY_MAX_ARGUMENTS = 2
};

/* Known multiplication shares the existing usize arithmetic receipt. */
bool nl_usize_product_fits(size_t lhs, size_t rhs);
bool nl_usize_division_operands(const NLCheckedFragment *,
                                const NLSemanticContext *, const NLSyntaxNode *,
                                NLCheckedNodeId, NLCheckedNodeId);
bool nl_ordinary_division_operands(const NLCheckedFragment *,
                                   const NLSemanticContext *,
                                   const NLSyntaxNode *, NLCheckedNodeId,
                                   NLCheckedNodeId);
NLCheckStatus nl_ordinary_division_capture(NLCheckedFragment *, NLCheckedNodeId,
                                           const NLSyntaxNode *,
                                           const NLSemanticContext *,
                                           const NLIntegerGuard *);
bool nl_usize_remainder_operands(const NLCheckedFragment *,
                                 const NLSemanticContext *,
                                 const NLSyntaxNode *, NLCheckedNodeId,
                                 NLCheckedNodeId);
const NLFunctionEntry *nl_quantity_usize_function(const NLSemanticContext *,
                                                  size_t function,
                                                  size_t parameters);
#endif
