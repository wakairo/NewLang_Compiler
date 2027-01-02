#ifndef NEWLANG_SCALAR_VIEW_INTERNAL_H
#define NEWLANG_SCALAR_VIEW_INTERNAL_H

#include "semantic_internal.h"
#include <stdio.h>
#include <string.h>

/* Read-only scalar/source consistency; no issuer, ownership or runtime state.
 */
static inline bool copy_if_plain(NLSemanticValueView v, NLTypeId type)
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
