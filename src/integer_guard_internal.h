#ifndef NEWLANG_INTEGER_GUARD_INTERNAL_H
#define NEWLANG_INTEGER_GUARD_INTERNAL_H

#include "semantic_internal.h"

/* A source-issued comparison on an IF edge or on the normal continuation of
 * an assertion. A completed ordinary block can carry its sequenced assertions
 * to its continuation. The representation is shared by all integer types. */
typedef struct {
    const NLCheckedFragment *owner;
    NLCheckedNodeId site, continuation_block;
    size_t arm;
} NLIntegerGuard;

static inline bool nl_guard_scalar_value(const NLSemanticContext *c,
                                         NLValueId id, NLTypeId type,
                                         NLSemanticValueView *out)
{
    NLSemanticValueView v;
    if (!nl_semantic_value_view(c, id, &v) || v.type != type ||
        (!v.scalar_known && v.scalar_value) ||
        v.dependencies != NL_DEPENDENCY_FREE || v.value_dependency_count ||
        v.domain || v.reference.place || v.reference.incarnation ||
        v.reference.scope || v.reference.provenance != NL_PROVENANCE_UNKNOWN ||
        v.reference.readable || v.reference.writable ||
        v.reference.occurrence_dependency || v.reference_count ||
        v.slot_place || v.allocation_region || v.occupancy.region ||
        v.occupancy.start || v.occupancy.length || v.aggregate_owner ||
        v.field_count || v.sum_owner || v.sum_payload || v.variant)
        return false;
    if (out)
        *out = v;
    return true;
}

bool nl_integer_guard_at(const NLCheckedFragment *, const NLSemanticContext *,
                         NLCheckedNodeId, size_t arm, NLIntegerGuard *);
bool nl_integer_guard_excludes(const NLIntegerGuard *,
                               const NLCheckedFragment *,
                               const NLSemanticContext *,
                               const NLCheckedNodeView *, size_t excluded);
/* A null operand is a dispatch hint that an assertion supplies some bound.
 * Proving a conversion always requires its actual operand. */
bool nl_integer_guard_upper(const NLIntegerGuard *, const NLCheckedFragment *,
                            const NLSemanticContext *,
                            const NLCheckedNodeView *, size_t upper);
const NLCheckedFragment *nl_integer_guard_parent(const NLCheckedFragment *,
                                                 NLCheckedNodeId *, size_t *);
bool nl_integer_guard_dominates(const NLIntegerGuard *,
                                const NLCheckedFragment *, NLCheckedNodeId,
                                const NLCheckedFragment *body);
bool nl_integer_replay_excludes(const NLCheckedFragment *, NLCheckedNodeId,
                                const NLCheckedFragment *body,
                                const NLCheckedNodeView *, size_t excluded);
bool nl_integer_replay_upper(const NLCheckedFragment *, NLCheckedNodeId,
                             const NLCheckedNodeView *, size_t upper);

#endif
