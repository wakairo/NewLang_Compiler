#ifndef NEWLANG_SCALAR_COMPARISON_INTERNAL_H
#define NEWLANG_SCALAR_COMPARISON_INTERNAL_H

#include "newlang/checked.h"
#include "newlang/semantic.h"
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

typedef struct {
    const NLCheckedNodeView *left, *right;
} NLCheckedUsizeOperands;

static inline bool nl_checked_usize_operands(const NLCheckedFragment *f,
                                             NLCheckedNodeId id,
                                             const NLCheckedNodeView *node,
                                             NLTypeId usize,
                                             NLCheckedUsizeOperands *operands)
{
    const NLCheckedNodeId left = node->first_argument;
    operands->left = nl_checked_node_view(f, left);
    const NLCheckedNodeId right =
        operands->left ? operands->left->next_argument : 0;
    operands->right = nl_checked_node_view(f, right);
    return node->argument_count == 2 && operands->left && operands->right &&
           left < right && right < id && !operands->right->next_argument &&
           operands->left->type == usize && operands->right->type == usize;
}

/* The caller authenticates the packages and walks each operand in its own
 * lexical/loan context. The checked operator and result must agree in both
 * the node and the actual value package. */
static inline bool nl_checked_comparison_result(
    NLScalarComparison op, const NLCheckedNodeView *node,
    NLCheckedUsizeOperands operands, NLTypeId boolean,
    const NLSemanticValueView *left, const NLSemanticValueView *right,
    const NLSemanticValueView *result)
{
    const bool known = left->scalar_known && right->scalar_known;
    const size_t truth = known && nl_comparison_truth(op, left->scalar_value,
                                                      right->scalar_value);
    return op != NL_COMPARE_INVALID && node->type == boolean &&
           node->value_use == NL_VALUE_USE_NONE && node->has_scalar_result &&
           node->scalar_result.type == boolean &&
           node->scalar_result.known == known &&
           node->scalar_result.value == truth &&
           result->scalar_known == known && result->scalar_value == truth &&
           operands.left->span.start_byte == node->span.start_byte &&
           operands.right->span.end_byte == node->span.end_byte &&
           operands.left->span.end_byte <= node->name.start_byte &&
           node->name.end_byte <= operands.right->span.start_byte;
}

static inline bool nl_checked_usize_comparison_result(
    const NLSource *source, const NLCheckedNodeView *node,
    NLCheckedUsizeOperands operands, NLTypeId boolean,
    const NLSemanticValueView *left, const NLSemanticValueView *right,
    const NLSemanticValueView *result)
{
    return nl_checked_comparison_result(
        nl_checked_usize_comparison(source, node), node, operands, boolean,
        left, right, result);
}

#endif
