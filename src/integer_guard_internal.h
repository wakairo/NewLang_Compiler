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

typedef struct NLIntegerSpanBounds NLIntegerSpanBounds;

/* Otherwise the arm is 0 or 1 of an IF, or the one-based variant that enters
 * an arm of a MATCH. */
enum {
    NL_INTEGER_GUARD_JOIN = NL_SEMANTIC_MAX_VARIANTS + 1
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

static inline bool nl_plain_scalar(NLSemanticValueView v, NLTypeId type)
{
    if (v.type != type || (!v.scalar_known && v.scalar_value) ||
        v.dependencies != NL_DEPENDENCY_FREE || v.value_dependency_count ||
        v.domain || v.reference.place || v.reference.incarnation ||
        v.reference.scope || v.reference.provenance != NL_PROVENANCE_UNKNOWN ||
        v.reference.readable || v.reference.writable ||
        v.reference.occurrence_dependency || v.reference_count ||
        v.slot_place || v.allocation_region || v.occupancy.region ||
        v.occupancy.start || v.occupancy.length || v.aggregate_owner ||
        v.field_count || v.sum_owner || v.sum_payload || v.variant)
        return false;
    return true;
}

static inline bool nl_guard_scalar_value(const NLSemanticContext *c,
                                         NLValueId id, NLTypeId type,
                                         NLSemanticValueView *out)
{
    NLSemanticValueView v;
    if (!nl_semantic_value_view(c, id, &v) || !nl_plain_scalar(v, type))
        return false;
    if (out)
        *out = v;
    return true;
}

/* Its function was proved on its own for every actual. One call can carry
 * facts that contradict an arm. That arm then has no execution to prove. */
static inline bool nl_integer_unentered(NLSemanticValueView value)
{
    return value.scalar_bounds.present && value.scalar_bounds.unentered;
}

/* Carried bounds that contradict the path say nothing more of its edge. */
static inline NLIntegerRange nl_integer_carried_range(NLSemanticValueView value,
                                                      NLIntegerRange path)
{
    const NLScalarBounds b = value.scalar_bounds;
    if (!b.present)
        return path;
    const NLIntegerRange range =
        nl_integer_range_intersect(path, (NLIntegerRange){b.lower, b.upper});
    return nl_integer_range_empty(range) ? path : range;
}

/* The excluded pattern is zero, the sign bit, or all ones. */
static inline bool nl_integer_carried_exclusion(const NLIntegerType *type,
                                                NLSemanticValueView value,
                                                size_t excluded)
{
    const NLScalarBounds b = value.scalar_bounds;
    const uint64_t ordered = excluded ^ nl_integer_sign(type);
    return b.present &&
           (b.unentered || ordered < b.lower || ordered > b.upper ||
            (b.excludes_zero && excluded == 0) ||
            (b.excludes_ones && excluded == nl_integer_mask(type)));
}

/* The bounds that hold on every one of the joined edges. */
/* Two values that copy one evaluated value. */
bool nl_integer_same_origin(const NLCheckedFragment *,
                            const NLSemanticContext *, NLValueId, NLValueId);
NLScalarBounds nl_integer_join_bounds(const NLIntegerType *,
                                      NLSemanticValueView, NLSemanticValueView);
const NLSemanticContext *nl_fragment_world(const NLCheckedFragment *);
void nl_asked_caller(const NLCheckedFragment *);
bool nl_integer_guard_at(const NLCheckedFragment *, const NLSemanticContext *,
                         NLCheckedNodeId, size_t arm, NLIntegerGuard *);
bool nl_integer_guard_excludes(const NLIntegerGuard *,
                               const NLCheckedFragment *,
                               const NLSemanticContext *,
                               const NLCheckedNodeView *, size_t excluded);
/* Whether the quotient fits: the dividend is not the least value of the signed
 * type, or the divisor is not minus one. */
bool nl_integer_guard_quotient(const NLIntegerGuard *,
                               const NLCheckedFragment *,
                               const NLSemanticContext *, const NLIntegerType *,
                               const NLCheckedNodeView *dividend,
                               const NLCheckedNodeView *divisor);
/* Facts that contradict each other prove nothing. An inquiry then asks again
 * with fewer of them: without the bounds that its expression gives the other
 * operand of a comparison, and without what another read observed. */
typedef enum {
    NL_RANGE_EVERY_FACT,
    NL_RANGE_TYPE_BOUNDS,
    NL_RANGE_COPIES,
    NL_RANGE_COPIES_TYPE_BOUNDS,
    NL_RANGE_ATTEMPTS
} NLRangeAttempt;
/* Update the interval on a completed inquiry. False signals workspace OOM. */
bool nl_integer_guard_range(const NLIntegerGuard *, const NLCheckedFragment *,
                            const NLSemanticContext *,
                            const NLCheckedNodeView *, NLIntegerRange *);
bool nl_integer_guard_span_range(const NLIntegerGuard *,
                                 const NLSemanticContext *guard_world,
                                 const NLCheckedFragment *,
                                 const NLSemanticContext *,
                                 const NLCheckedNodeView *, NLRangeAttempt,
                                 const NLIntegerSpanBounds *, NLIntegerRange *);
/* Both operands must be the observed values on the same reachable edge.
 * False signals workspace OOM. */
bool nl_integer_guard_order(const NLIntegerGuard *, const NLCheckedFragment *,
                            const NLSemanticContext *,
                            const NLCheckedNodeView *lower,
                            const NLCheckedNodeView *upper, bool strict,
                            bool *proved);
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
bool nl_integer_replay_quotient(const NLCheckedFragment *, NLCheckedNodeId,
                                const NLCheckedFragment *body,
                                const NLIntegerType *,
                                const NLCheckedNodeView *dividend,
                                const NLCheckedNodeView *divisor);
bool nl_integer_replay_range(const NLCheckedFragment *, NLCheckedNodeId,
                             const NLCheckedFragment *body,
                             const NLCheckedNodeView *, NLIntegerRange *);
bool nl_integer_replay_order(const NLCheckedFragment *, NLCheckedNodeId,
                             const NLCheckedFragment *body,
                             const NLCheckedNodeView *lower,
                             const NLCheckedNodeView *upper, bool strict,
                             bool *proved);
bool nl_integer_arithmetic_range_fits(const NLIntegerType *, NLIntegerOp,
                                      NLIntegerRange left,
                                      NLIntegerRange right);
bool nl_integer_replay_unentered(const NLCheckedFragment *, NLCheckedNodeId,
                                 const NLCheckedFragment *body);
typedef bool (*NLIntegerRangeRefine)(void *, const NLCheckedFragment *,
                                     const NLSemanticContext *,
                                     const NLCheckedNodeView *,
                                     const NLIntegerSpanBounds *,
                                     NLIntegerRange *);
/* Bounds for a checked value on its normal path, including representable
 * conversions and Add/Sub/Mul results. False signals workspace OOM. */
bool nl_integer_expression_range(const NLCheckedFragment *,
                                 const NLSemanticContext *, NLCheckedNodeId,
                                 const NLIntegerType *, NLIntegerRangeRefine,
                                 void *, NLIntegerRange *);
/* The same bounds without the exact values of one particular call. They can
 * contradict each other when that call does not reach the node. */
bool nl_integer_retained_range(const NLCheckedFragment *,
                               const NLSemanticContext *, NLCheckedNodeId,
                               const NLIntegerType *, NLIntegerRangeRefine,
                               void *, NLIntegerRange *, bool *contradictory);
/* Comparisons between several evaluated integers on one path. The caller
 * walks its own path and adds each guard to the inquiry. */
typedef struct NLIntegerLinear NLIntegerLinear;
bool nl_integer_guard_linear(NLIntegerLinear *, const NLIntegerGuard *,
                             const NLSemanticContext *guard_world);
typedef bool (*NLIntegerPathFacts)(void *, NLIntegerLinear *);
typedef struct {
    NLIntegerRangeRefine refine;
    NLIntegerPathFacts facts;
    void *context;
    bool finds; /* CHECK can look for what a loop keeps. Replay only reads. */
    bool *limited; /* set when a question without a proof reached a limit */
    /* Called when the answer is yes only because nothing gets here. */
    void (*unentered)(void *context);
} NLIntegerPath;
/* The fragment that a check began with. It counts the work of all its
 * questions. */
NLCheckedFragment *nl_checked_first_fragment(const NLCheckedFragment *);
/* Whether the facts of this path contradict each other. */
bool nl_integer_linear_unentered(const NLCheckedFragment *,
                                 const NLSemanticContext *, NLIntegerPath,
                                 bool *unentered);
/* What every iteration of a loop keeps between its parameters and the values
 * from before it. An inquiry that fails without one asks for it. The entry
 * and every Continue have to prove it. */
typedef struct NLLoopRelations NLLoopRelations;
NLLoopRelations *nl_loop_relations_create(const NLCheckedFragment *body,
                                          size_t guards);
/* One of the conditions in force before the body is checked. Those at the call
 * of its function come last. */
void nl_loop_relations_enter(NLLoopRelations *, const NLIntegerGuard *,
                             bool caller);
void nl_loop_relations_start(NLLoopRelations *, const NLCheckedNodeId *initials,
                             size_t count, NLLoopRelations *refused);
/* The relations that did not hold in earlier checks of the loop at this place,
 * also when the loop around it is checked again. */
NLLoopRelations *nl_loop_relations_refused(const NLCheckedFragment *parent,
                                           size_t place);
void nl_loop_relations_leave(NLLoopRelations *refused);
/* Prove all of them for a checked body. One that an edge does not keep moves
 * to the refused ones, and the body has to be checked again without it. */
NLCheckStatus nl_loop_relations_close(const NLCheckedFragment *body,
                                      NLLoopRelations *refused);
NLCheckStatus nl_loop_relations_replay(const NLCheckedFragment *body);
/* Prove that a checked result fits, or that a divisor is not zero. False
 * signals workspace OOM. */
bool nl_integer_linear_arithmetic(const NLCheckedFragment *,
                                  const NLSemanticContext *,
                                  const NLIntegerType *, NLIntegerOp,
                                  NLCheckedNodeId left, NLCheckedNodeId right,
                                  NLIntegerPath, bool *fits);
bool nl_integer_replay_linear(const NLCheckedFragment *, NLCheckedNodeId site,
                              const NLCheckedFragment *body,
                              const NLIntegerType *, NLIntegerOp,
                              NLCheckedNodeId left, NLCheckedNodeId right,
                              bool *fits);
/* Prove that an unsigned operand fits the type it is converted to. */
bool nl_integer_linear_conversion(const NLCheckedFragment *,
                                  const NLSemanticContext *,
                                  const NLIntegerType *source,
                                  const NLIntegerType *target,
                                  NLCheckedNodeId operand, NLIntegerPath,
                                  bool *fits);
/* Narrow the facts of the base span to those of its checked subspan. */
bool nl_integer_subspan(const NLCheckedFragment *, const NLSemanticContext *,
                        NLCheckedNodeId base, NLIntegerPath,
                        NLSemanticValueView *span, bool *fits);
bool nl_integer_replay_subspan(const NLCheckedFragment *, NLCheckedNodeId site,
                               const NLCheckedFragment *body,
                               NLCheckedNodeId base, NLSemanticValueView *span,
                               bool *fits);
/* Prove that a range of raw bytes ends inside its Storage. Without a count it
 * is the one byte at the offset. False signals workspace OOM. */
bool nl_integer_raw_range(const NLCheckedFragment *, const NLSemanticContext *,
                          NLCheckedNodeId offset, NLCheckedNodeId count,
                          size_t length, NLIntegerPath, bool *fits);
bool nl_integer_replay_raw_range(const NLCheckedFragment *,
                                 NLCheckedNodeId site,
                                 const NLCheckedFragment *body,
                                 NLCheckedNodeId offset, NLCheckedNodeId count,
                                 size_t length, bool *fits);
/* The value that a chain of Copies started from, or zero. */
NLValueId nl_integer_value_origin(const NLCheckedFragment *,
                                  const NLSemanticContext *, NLCheckedNodeId);
/* Prove that a number is not above the length of a span, or is below it. False
 * signals workspace OOM. */
bool nl_integer_in_length(const NLCheckedFragment *, const NLSemanticContext *,
                          NLCheckedNodeId number, NLCheckedNodeId span,
                          bool below, bool widely, NLIntegerPath, bool *holds);
/* Prove that two spans have one length. False signals workspace OOM. */
bool nl_integer_same_length(const NLCheckedFragment *,
                            const NLSemanticContext *, NLCheckedNodeId left,
                            NLCheckedNodeId right, NLIntegerPath, bool *same);
bool nl_integer_replay_same_length(const NLCheckedFragment *,
                                   NLCheckedNodeId site,
                                   const NLCheckedFragment *body,
                                   NLCheckedNodeId left, NLCheckedNodeId right,
                                   bool *same);
bool nl_integer_replay_expression_range(const NLCheckedFragment *,
                                        NLCheckedNodeId site,
                                        const NLCheckedFragment *body,
                                        NLCheckedNodeId operand,
                                        const NLIntegerType *,
                                        NLIntegerRange *);
/* A contradictory call specialization cannot stand in for the proof of an
 * element in the retained arm. The span belongs to the checked operation. */
bool nl_integer_span_element_range(const NLCheckedFragment *,
                                   const NLSemanticContext *,
                                   NLCheckedNodeId span,
                                   NLCheckedNodeId operand, NLIntegerPath,
                                   NLIntegerRange *);
bool nl_integer_replay_span_element_range(const NLCheckedFragment *,
                                          NLCheckedNodeId site,
                                          const NLCheckedFragment *body,
                                          NLCheckedNodeId span,
                                          NLCheckedNodeId operand,
                                          NLIntegerRange *);
/* A guarded point projection is bounded by the length of its actual span.
 * An inductive Array loop checks every possible child of that point; a
 * non-loop Change also needs the singular destination proof from its own
 * span's length. A known excluded index can describe a skipped write. */
typedef struct {
    bool bounded;
    bool skipped;
    NLValueId given; /* no operation of the function issued this ref */
} NLIntegerSpanPoint;
bool nl_integer_span_point(const NLCheckedFragment *, const NLSemanticContext *,
                           NLCheckedNodeId reference, bool inductive_loop,
                           NLIntegerPath, NLIntegerSpanPoint *);
NLValueId nl_integer_earlier_read(const NLCheckedFragment *,
                                  const NLSemanticContext *,
                                  NLCheckedNodeId ref, const size_t *fields,
                                  size_t depth, NLValueFactId changed);
bool nl_integer_same_copy(const NLCheckedFragment *, const NLSemanticContext *,
                          NLValueId, NLValueId);
bool nl_integer_replay_span_point(const NLCheckedFragment *,
                                  NLCheckedNodeId site,
                                  const NLCheckedFragment *body,
                                  NLCheckedNodeId reference,
                                  bool inductive_loop, NLIntegerSpanPoint *);
/* Between byte and u8. It is total and keeps the bits. */
bool nl_ordinary_octet_conversion(const NLCheckedFragment *,
                                  const NLSemanticContext *,
                                  const NLCheckedNodeView *);
bool nl_ordinary_integer_conversion(const NLCheckedFragment *,
                                    const NLSemanticContext *,
                                    const NLCheckedNodeView *);
NLCheckStatus nl_integer_conversion_validate(const NLCheckedFragment *,
                                             NLCheckedNodeId,
                                             const NLCheckedFragment *body);
#endif
