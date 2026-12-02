#ifndef NEWLANG_SCALAR_COMPARISON_INTERNAL_H
#define NEWLANG_SCALAR_COMPARISON_INTERNAL_H

#include "newlang/checked.h"
#include <string.h>

typedef enum {
    NL_COMPARE_INVALID,
    NL_COMPARE_EQUAL,
    NL_COMPARE_UNEQUAL,
    NL_COMPARE_LESS,
    NL_COMPARE_LESS_EQUAL,
    NL_COMPARE_GREATER,
    NL_COMPARE_GREATER_EQUAL
} NLScalarComparison;

static inline const char *nl_comparison_spelling(NLScalarComparison op)
{
    switch (op) {
    case NL_COMPARE_EQUAL:
        return "==";
    case NL_COMPARE_UNEQUAL:
        return "!=";
    case NL_COMPARE_LESS:
        return "<";
    case NL_COMPARE_LESS_EQUAL:
        return "<=";
    case NL_COMPARE_GREATER:
        return ">";
    case NL_COMPARE_GREATER_EQUAL:
        return ">=";
    default:
        return NULL;
    }
}

static inline NLScalarComparison nl_comparison_read(const NLSource *source,
                                                    NLSourceSpan span)
{
    NLSourceView view;
    if (!nl_source_view(source, span, &view))
        return NL_COMPARE_INVALID;
    for (NLScalarComparison op = NL_COMPARE_EQUAL;
         op <= NL_COMPARE_GREATER_EQUAL; ++op) {
        const char *spelling = nl_comparison_spelling(op);
        if (view.length == strlen(spelling) &&
            !memcmp(view.bytes, spelling, view.length))
            return op;
    }
    return NL_COMPARE_INVALID;
}

static inline bool nl_comparison_truth(NLScalarComparison op, size_t lhs,
                                       size_t rhs)
{
    switch (op) {
    case NL_COMPARE_EQUAL:
        return lhs == rhs;
    case NL_COMPARE_UNEQUAL:
        return lhs != rhs;
    case NL_COMPARE_LESS:
        return lhs < rhs;
    case NL_COMPARE_LESS_EQUAL:
        return lhs <= rhs;
    case NL_COMPARE_GREATER:
        return lhs > rhs;
    case NL_COMPARE_GREATER_EQUAL:
        return lhs >= rhs;
    default:
        return false;
    }
}

static inline bool nl_checked_usize_comparison_kind(NLCheckedKind kind)
{
    return kind == NL_CHECKED_USIZE_EQUALITY ||
           kind == NL_CHECKED_USIZE_LESS_THAN ||
           kind == NL_CHECKED_USIZE_COMPARISON;
}

/* Legacy checked kinds still authenticate their specific operator. */
static inline NLScalarComparison
nl_checked_usize_comparison(const NLSource *source,
                            const NLCheckedNodeView *node)
{
    const NLScalarComparison op = nl_comparison_read(source, node->name);
    if ((node->kind == NL_CHECKED_USIZE_EQUALITY && op == NL_COMPARE_EQUAL) ||
        (node->kind == NL_CHECKED_USIZE_LESS_THAN && op == NL_COMPARE_LESS) ||
        (node->kind == NL_CHECKED_USIZE_COMPARISON &&
         (op == NL_COMPARE_UNEQUAL || op == NL_COMPARE_LESS_EQUAL ||
          op == NL_COMPARE_GREATER || op == NL_COMPARE_GREATER_EQUAL)))
        return op;
    return NL_COMPARE_INVALID;
}

#endif
