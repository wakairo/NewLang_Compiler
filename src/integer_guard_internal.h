#ifndef NEWLANG_INTEGER_GUARD_INTERNAL_H
#define NEWLANG_INTEGER_GUARD_INTERNAL_H

#include "ordinary_integer_internal.h"
#include "semantic_internal.h"

/* A source-issued comparison on an IF edge or on the normal continuation of
 * an assertion. A completed ordinary block can carry its sequenced assertions
 * to its continuation. The representation is shared by all integer types. */
typedef struct {
    const NLCheckedFragment *owner;
    NLCheckedNodeId site, continuation_block;
    size_t arm;
} NLIntegerGuard;

enum {
    NL_INTEGER_GUARD_JOIN = 2
};

/* IF arm 0 represents true and arm 1 false. The same operator spelling also
 * describes the synthetic Bool returned by the short-circuited arm. */
static inline size_t nl_logical_decisive_arm(const NLSource *source,
                                             NLSourceSpan span)
{
    NLSourceView view;
    if (!nl_source_view(source, span, &view) || view.length != 2 ||
        view.bytes[0] != view.bytes[1])
        return 2;
    return view.bytes[0] == '&' ? 1 : view.bytes[0] == '|' ? 0 : 2;
}

const NLCheckedFragment *nl_logical_right_arm(const NLCheckedFragment *,
                                              NLCheckedNodeId, size_t *decisive,
                                              NLCheckedNodeId *right);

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
/* Update the interval on a completed inquiry. False signals workspace OOM. */
bool nl_integer_guard_range(const NLIntegerGuard *, const NLCheckedFragment *,
                            const NLSemanticContext *,
                            const NLCheckedNodeView *, NLIntegerRange *);
/* The conversion route is selected by an assertion or an evaluated logical
 * RHS. A null operand tests dispatch eligibility only. */
bool nl_integer_guard_u8_narrowing(const NLIntegerGuard *,
                                   const NLCheckedFragment *,
                                   const NLSemanticContext *,
                                   const NLCheckedNodeView *);
bool nl_integer_guard_logical_rhs(const NLIntegerGuard *);
bool nl_integer_guard_unentered(const NLIntegerGuard *,
                                const NLSemanticContext *);
const NLCheckedFragment *nl_integer_guard_parent(const NLCheckedFragment *,
                                                 NLCheckedNodeId *, size_t *);
bool nl_integer_guard_dominates(const NLIntegerGuard *,
                                const NLCheckedFragment *, NLCheckedNodeId,
                                const NLCheckedFragment *body);
bool nl_integer_replay_excludes(const NLCheckedFragment *, NLCheckedNodeId,
                                const NLCheckedFragment *body,
                                const NLCheckedNodeView *, size_t excluded);
bool nl_integer_replay_range(const NLCheckedFragment *, NLCheckedNodeId,
                             const NLCheckedFragment *body,
                             const NLCheckedNodeView *, NLIntegerRange *);
bool nl_integer_replay_unentered(const NLCheckedFragment *, NLCheckedNodeId,
                                 const NLCheckedFragment *body);
typedef bool (*NLIntegerRangeRefine)(void *, const NLCheckedNodeView *,
                                     NLIntegerRange *);
/* Bounds for a checked value, using facts on the actual normal path and
 * representable Add/Sub/Mul results. False signals workspace OOM. */
bool nl_integer_expression_range(const NLCheckedFragment *,
                                 const NLSemanticContext *, NLCheckedNodeId,
                                 const NLIntegerType *, NLIntegerRangeRefine,
                                 void *, NLIntegerRange *);
bool nl_ordinary_integer_conversion(const NLCheckedFragment *,
                                    const NLSemanticContext *,
                                    const NLCheckedNodeView *);
NLCheckStatus nl_integer_conversion_validate(const NLCheckedFragment *,
                                             NLCheckedNodeId,
                                             const NLCheckedFragment *body);
bool nl_wider_unsigned_type(const NLSemanticContext *, NLTypeId);
bool nl_proven_u8_narrowing(const NLCheckedFragment *,
                            const NLSemanticContext *,
                            const NLCheckedNodeView *);

#endif
