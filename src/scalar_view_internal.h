#ifndef NEWLANG_SCALAR_VIEW_INTERNAL_H
#define NEWLANG_SCALAR_VIEW_INTERNAL_H

#include "semantic_internal.h"
#include <stdio.h>
#include <string.h>

/* Read-only scalar/source consistency; no issuer, ownership or runtime state.
 */
static bool copy_if_plain(NLSemanticValueView v, NLTypeId type)
{
    return v.type == type && v.dependencies == NL_DEPENDENCY_FREE &&
           v.value_dependency_count == 0 && v.reference_count == 0 &&
           v.reference.place == 0 && v.reference.scope == 0 &&
           v.reference.incarnation == 0 &&
           v.reference.provenance == NL_PROVENANCE_UNKNOWN &&
           !v.reference.readable && !v.reference.writable &&
           v.reference.occurrence_dependency == 0 && v.domain == 0 &&
           v.slot_place == 0 && v.allocation_region == 0 &&
           v.occupancy.region == 0 && v.field_count == 0 &&
           v.aggregate_owner == 0 && v.sum_owner == 0 && v.sum_payload == 0 &&
           v.variant == 0;
}
static bool copy_if_gap(const NLSource *source, size_t start, size_t end,
                        const char *expected)
{
    NLSourceView bytes;
    if (!nl_source_view(source, (NLSourceSpan){start, end}, &bytes))
        return false;
    for (size_t i = 0; i < bytes.length; ++i) {
        const unsigned char ch = bytes.bytes[i];
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r')
            continue;
        if (*expected == 0 || ch != (unsigned char)*expected++)
            return false;
    }
    return *expected == 0;
}
static bool copy_if_literal_value_at(const NLSemanticContext *context,
                                     const NLCheckedNodeView *v,
                                     NLCheckedKind kind, size_t limit)
{
    NLSemanticValueView value;
    return v != NULL && v->kind == kind && v->result_count == 1 &&
           v->has_scalar_result && v->scalar_result.known &&
           v->scalar_result.type == v->type &&
           v->scalar_result.value <= limit &&
           nl_semantic_value_view(context, v->results[0].value, &value) &&
           copy_if_plain(value, v->type) && value.scalar_known &&
           value.scalar_value == v->scalar_result.value;
}
static bool copy_if_decimal_matches(NLSourceView text, size_t limit,
                                    size_t expected)
{
    size_t number = 0;
    if (text.length == 0)
        return false;
    for (size_t i = 0; i < text.length; ++i) {
        const unsigned char ch = text.bytes[i];
        if (ch < '0' || ch > '9')
            return false;
        const size_t digit = ch - '0';
        if (digit > limit || number > (limit - digit) / 10)
            return false;
        number = number * 10 + digit;
    }
    return number == expected;
}
static bool copy_if_literal_at(const NLCheckedFragment *f,
                               const NLSemanticContext *context,
                               const NLCheckedNodeView *v)
{
    NLSourceView text;
    if (!copy_if_literal_value_at(context, v, NL_CHECKED_U8_LITERAL, 255) ||
        !nl_source_view(nl_checked_source(f), v->span, &text) ||
        text.length < 5 || text.bytes[0] != 'u' ||
        text.bytes[text.length - 1] != ')')
        return false;
    const char *prefix = "u8(";
    size_t i = 0;
    while (i < text.length && *prefix != 0) {
        unsigned char ch = text.bytes[i++];
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r')
            continue;
        if (ch != (unsigned char)*prefix++)
            return false;
    }
    if (*prefix != 0)
        return false;
    const size_t first = i;
    while (i < text.length && text.bytes[i] >= '0' && text.bytes[i] <= '9')
        ++i;
    return copy_if_decimal_matches(
               (NLSourceView){text.bytes + first, i - first}, 255,
               v->scalar_result.value) &&
           copy_if_gap(nl_checked_source(f), v->span.start_byte + i,
                       v->span.end_byte, ")");
}
static bool copy_if_literal(const NLCheckedFragment *f,
                            const NLCheckedNodeView *v)
{
    return copy_if_literal_at(f, nl_checked_context(f), v);
}
static bool copy_if_arm_origin(const NLCheckedFragment *parent,
                               NLCheckedNodeId id, size_t index,
                               const NLCheckedFragment *arm)
{
    if (parent == NULL || arm == NULL || arm->context == NULL ||
        arm->if_parent != parent || arm->if_parent_node != id ||
        arm->if_arm_index != index || arm->source != parent->source)
        return false;
    size_t found = 0;
    for (size_t i = 0; i < parent->arm_count; ++i) {
        const NLCheckedArm *issued = &parent->arms[i];
        if (issued->match == id && found++ == index)
            return issued->artifact == arm &&
                   issued->context_origin == arm->context;
    }
    return false;
}

typedef struct {
    const NLCheckedFragment *fragment;
    const NLCheckedNodeView *root;
    const NLCheckedNodeView *block;
} NLCheckedIfArmParts;

typedef struct {
    const NLCheckedNodeView *choice;
    const NLCheckedNodeView *condition;
    NLCheckedIfArmParts arms[2];
} NLCheckedIfParts;

/* Borrow the live arm blocks, never the sole-normal replay in the parent.
 * Each consumer still checks the value, effects and exits it admits. */
static inline bool nl_checked_if_parts(const NLCheckedFragment *f,
                                       NLCheckedNodeId id, NLCheckedIfParts *p)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(f, id);
    const NLCheckedNodeView *condition =
        choice ? nl_checked_node_view(f, choice->initializer) : NULL;
    if (!choice || choice->kind != NL_CHECKED_IF || choice->item_count != 2 ||
        !condition || choice->initializer >= id || condition->terminates ||
        condition->type != nl_semantic_core_type(f->context, NL_TYPE_BOOL) ||
        condition->result_count != 1)
        return false;
    *p = (NLCheckedIfParts){.choice = choice, .condition = condition};
    size_t normal = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_if_arm(f, id, i);
        if (!copy_if_arm_origin(f, id, i, arm))
            return false;
        const NLCheckedNodeView *root = nl_checked_node_view(arm, arm->root);
        const NLCheckedNodeView *block =
            root ? nl_checked_node_view(arm, root->initializer) : NULL;
        if (!root || root->kind != NL_CHECKED_IF_ARM || !block ||
            block->kind != NL_CHECKED_BLOCK || block->type != root->type ||
            block->terminates != root->terminates)
            return false;
        p->arms[i] = (NLCheckedIfArmParts){arm, root, block};
        normal += !root->terminates;
    }
    return normal == choice->normal_arms && choice->terminates == (normal == 0);
}

#endif
