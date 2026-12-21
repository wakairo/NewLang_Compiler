#ifndef NEWLANG_CONTROL_H
#define NEWLANG_CONTROL_H

#include "newlang/checked.h"

/* Internal production proof substrate; not source-visible control constructs.
 * All out owner slots must initially be NULL. No API commits a public context.
 * Targets are live nominal handles, retained by evidence, never semantic IDs.
 */
#define NL_CONTROL_MAX_EXITS 64
#define NL_CONTROL_MAX_SLOTS 16

typedef enum {
    NL_TARGET_FUNCTION,
    NL_TARGET_LOOP
} NLControlTargetKind;
typedef struct NLControlTarget NLControlTarget;
NLCheckStatus nl_control_target_create(NLControlTargetKind, NLControlTarget **);
void nl_control_target_destroy(NLControlTarget *);
bool nl_control_target_same(const NLControlTarget *, const NLControlTarget *);

typedef struct NLControlState NLControlState;
/* Root construction clones borrowed context. Fork preserves ONLY root/public
 * prefix origin. Mutations use ordinary semantic APIs against the owned clone.
 * Equal post-fork numbers are not shared origins. */
NLCheckStatus nl_control_state_create(const NLSemanticContext *,
                                      NLControlState **);
NLCheckStatus nl_control_state_fork(const NLControlState *, NLControlState **);
/* Capture a checked transfer with the entry's nominal origin certificate. */
NLCheckStatus nl_control_state_capture(const NLControlState *,
                                       const NLSemanticContext *,
                                       NLControlState **);
/* Drop only ended iteration-local bindings/places/scopes after escape checking.
 */
NLCheckStatus nl_control_state_project(const NLControlState *,
                                       const NLSemanticContext *,
                                       NLControlState **);
NLSemanticContext *nl_control_state_context(NLControlState *); /* borrowed */
void nl_control_state_destroy(NLControlState *);

typedef enum {
    NL_EXIT_RETURN,
    NL_EXIT_CONTINUE,
    NL_EXIT_BREAK
} NLControlExitKind;
typedef struct NLControlExits NLControlExits;
typedef struct NLQuantityReturnReceipt NLQuantityReturnReceipt;
const NLControlExits *
nl_checked_control_exits(const NLCheckedFragment *); /* borrowed */
typedef struct {
    NLControlExitKind kind;
    const NLControlTarget *target; /* borrowed from set */
    const NLControlState *state;   /* borrowed owned post-state */
    size_t count;
    NLCheckedResult values[NL_CONTROL_MAX_SLOTS]; /* IDs belong ONLY to state */
    /* Only actual source_control-issued Break and Continue edges have this
     * link. Borrowed source owner lifetime is held by the enclosing checked
     * body. Private exit records seal these observations and own state/target;
     * challenged views never select destruction or reissue through union.
     * Seals authenticate graph provenance, NOT memory/current/owner authority.
     * Generic edges and Return have source_owner == NULL. */
    const NLCheckedFragment *source_owner;
    NLCheckedNodeId source_node;
    const NLControlTarget *source_target;
} NLControlExitView;
/* Append clones post-state and retains target; atomic on every failure.
 * Set union is a finite IF/MATCH alternative composition, never a chosen arm.
 * Empty set is valid: with normal=false it denotes zero-normal-exit.
 * NULL set denotes an empty set, allocation is lazy. */
NLCheckStatus nl_control_exit_append(NLControlExits **, NLControlExitKind,
                                     NLControlTarget *, const NLControlState *,
                                     const NLCheckedResult *, size_t);
/* C178: source-checker-only producer, never an external edge issuer. */
NLCheckStatus
nl_control_source_break_append(NLControlExits **, NLControlTarget *,
                               const NLControlState *, NLCheckedResult,
                               const NLCheckedFragment *, NLCheckedNodeId,
                               const NLCheckedFragment *parent);
/* Verifies one actual body-root block / one source-issued Break / one edge.
 * This is solely a provenance test; it does NOT validate memory-current or
 * grant an original/owner/result transfer to another semantic world. */
bool nl_control_source_break_body_valid(const NLCheckedFragment *,
                                        const NLControlTarget *);
NLCheckStatus nl_control_exits_union(NLControlExits **, const NLControlExits *);
/* A projection compares the ordered records retained by union. It confirms
 * lineage and the issued result; the owning consumer authenticates the world.
 */
bool nl_control_exit_projection_valid(const NLControlExits *, size_t,
                                      const NLControlExits *, size_t);
size_t nl_control_exits_count(const NLControlExits *);
const NLControlExitView *nl_control_exit_view(const NLControlExits *, size_t);
void nl_control_exits_destroy(NLControlExits *);
/* CHECK-only receipt for the bounded one-Return quantity profile. The body
 * owns this opaque record. It retains the original target and private control
 * lineage, while borrowing the caller/body/arm tree that dominates it. */
NLCheckStatus nl_control_quantity_return_receipt_issue(
    NLCheckedFragment *body, const NLCheckedFragment *caller,
    NLCheckedNodeId call, const NLSemanticContext *working);
bool nl_control_quantity_return_receipt_valid(
    const NLCheckedFragment *body, const NLSemanticContext *working,
    const NLCheckedFragment *arm, const NLCheckedNodeView *root,
    const NLCheckedNodeView *returned);
void nl_control_quantity_return_receipt_destroy(NLCheckedFragment *body);
typedef struct {
    bool normal;
    NLControlExits *exits;
} NLControlOutcome;
/* Finite alternatives (IF/MATCH) and sequential lexical-block composition.
 * Inputs borrowed, output owns copies; out must be empty. Atomic on failure.
 * then skips the second flow when first has no normal continuation. */
NLCheckStatus nl_control_outcome_join(const NLControlOutcome *,
                                      const NLControlOutcome *,
                                      NLControlOutcome *);
NLCheckStatus nl_control_outcome_then(const NLControlOutcome *,
                                      const NLControlOutcome *,
                                      NLControlOutcome *);
void nl_control_outcome_destroy(NLControlOutcome *);
/* All exit snapshots validated at boundary; Continue/Break cannot masquerade
 * as Return. Empty exits with no normal completion are legal, not Return unit.
 * Result joining remains the owning finite checker's responsibility. */
NLCheckStatus nl_control_function_boundary(const NLControlExits *,
                                           const NLControlTarget *,
                                           NLTypeId result, size_t scopes,
                                           size_t places);
bool nl_control_exits_only_return(const NLControlExits *,
                                  const NLControlTarget *);

/* Header keeps an owned entry certificate. Slot IDs describe loose carried
 * responsibilities in input state; no symbolic slot is minted as a package.
 * wide_copy=true abstracts flat Copy slots AND existing flat Copy current facts
 * to unknown. Exact non-Copy and outer availability are never widened.
 * Unrepresented dependencies/correlations -> analysis precision, not success.
 */
typedef struct NLLoopHeader NLLoopHeader;
NLCheckStatus nl_loop_header_create(const NLControlState *, NLControlTarget *,
                                    const NLValueId *, size_t count,
                                    bool wide_copy, NLLoopHeader **);
/* Source checker widens slots while keeping the captured memory frame exact. */
NLCheckStatus nl_loop_header_create_bounded(const NLControlState *,
                                            NLControlTarget *,
                                            const NLValueId *, size_t,
                                            bool wide_slots, bool wide_memory,
                                            NLLoopHeader **);
bool nl_control_array_write_loan_valid(const NLSemanticContext *,
                                       NLReferenceFacts);
NLCheckStatus nl_loop_header_create_array_write(const NLControlState *,
                                                NLControlTarget *,
                                                const NLValueId *, size_t,
                                                NLReferenceFacts,
                                                NLLoopHeader **);
NLCheckStatus nl_control_array_loop_break_frame(const NLLoopHeader *,
                                                const NLControlState *);
void nl_loop_header_destroy(NLLoopHeader *);
NLCheckStatus nl_loop_header_includes(const NLLoopHeader *,
                                      const NLControlState *, const NLValueId *,
                                      size_t count);
/* Every supplied Continue must target this header and pass inclusion. Return /
 * Break remain separate and do not feed recurrence. Must supply COMPLETE body
 * transfer evidence: this API does not prove the caller supplied every source
 * edge or that its transfer is sound for all inputs represented by H. */
NLCheckStatus nl_loop_header_closure(const NLLoopHeader *,
                                     const NLControlExits *);

/* Private range evidence for the fresh binding in a completed iteration.
 * Bare numeric IDs and a bound without the issuing body are insufficient. */
typedef struct {
    const NLCheckedFragment *body;
    NLValueId carry;
    NLCheckedNodeId initializer;
    size_t slot, minimum;
} NLLoopLowerBound;

/* An inherited entry fact requires the same Copy on every back edge.
 * Zero means that no such obligation was used for this slot. */
typedef struct {
    NLCheckedNodeId initializer[NL_CONTROL_MAX_SLOTS];
} NLLoopCopies;

NLCheckStatus nl_control_loop_close_copies(NLLoopHeader *,
                                           const NLCheckedFragment *,
                                           const NLLoopCopies *);

NLCheckStatus nl_control_loop_close_lower(NLLoopHeader *,
                                          const NLLoopLowerBound *,
                                          size_t initial_minimum);

typedef struct {
    const NLCheckedFragment *owner, *body;
    const NLControlTarget *target;
    NLCheckedNodeId site;
    NLSymbolId parameter;
    size_t count;
    NLLoopLowerBound lower;
    NLLoopCopies copies;
    NLReferenceFacts array_write;
} NLScalarLoopView;

bool nl_control_ordinary_loop_header(const NLLoopHeader *);
bool nl_control_loop_writes_array(const NLCheckedFragment *, NLCheckedNodeId);
bool nl_control_scalar_loop(const NLCheckedFragment *, NLCheckedNodeId,
                            NLScalarLoopView *);
NLCheckStatus nl_control_scalar_loop_lower(NLScalarLoopView *);
bool nl_control_scalar_loop_exit(const NLScalarLoopView *,
                                 const NLCheckedFragment *, NLCheckedNodeId,
                                 size_t ordinal, NLControlExitKind);

#endif
