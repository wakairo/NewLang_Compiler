#ifndef NEWLANG_H_ORIGIN_INTERNAL_H
#define NEWLANG_H_ORIGIN_INTERNAL_H
#include "semantic_internal.h"

/* Memory custody only: zero H sites confer no H-origin authority. Every real
 * CHECK fragment joins before it can publish children. The root owns metadata;
 * child attachments borrow it. Pending edges do not own their endpoints. */
typedef enum {
    NL_CUSTODY_ARM,
    NL_CUSTODY_BODY,
    NL_CUSTODY_OWNER_ALTERNATE
} NLCustodyRole;
NLCheckStatus nl_h_custody_attach(NLCheckedFragment *parent,
                                  NLCheckedFragment *child);
NLCheckStatus nl_h_custody_reserve(NLCheckedFragment *parent,
                                   NLCheckedFragment *child, NLCustodyRole role,
                                   NLCheckedNodeId site, size_t slot);
void nl_h_custody_commit(NLCheckedFragment *parent, NLCheckedFragment *child,
                         NLCustodyRole role, size_t slot);
/* A loop body that CHECK walks again leaves nothing of the walk before. The
 * mark is taken before the first walk, and a discarded child is still local. */
typedef struct {
    size_t sites;
    bool invocation, closed, aborted;
} NLHCustodyMark;
NLHCustodyMark nl_h_custody_mark(const NLCheckedFragment *parent);
void nl_h_custody_discard(NLCheckedFragment *parent, NLCheckedFragment *child,
                          const NLHCustodyMark *);
typedef struct {
    const NLSemanticContext *fragment, *member, *edge;
} NLHLentWorld;
NLHLentWorld nl_h_custody_lend_world(NLCheckedFragment *, const NLHLentWorld *);
void nl_h_custody_drop_body(NLCheckedFragment *, const NLHCustodyMark *);
/* Two CHECK replays of one issued allocation success. The alternate owns a
 * distinct world and borrows the already issued original grants. */
const NLCheckedFragment *nl_h_owner_alternate(const NLCheckedFragment *);
typedef struct {
    size_t arm;
    NLCheckedNodeId body;
} NLOwnerReplay;
/* The original IF owns its actual edges. C17 follows this private replay
 * within the individual caller world. */
NLCheckStatus nl_h_owner_select(NLCheckedFragment *, NLCheckedNodeId,
                                NLOwnerReplay);
bool nl_h_owner_replay(const NLCheckedFragment *, NLCheckedNodeId,
                       NLOwnerReplay *);
/* CHECK-only result lineage. Seal records the actual call plus its complete
 * owned callee subtree before publication. Validation authenticates those
 * issued bytes; it never mints a value, owner, or source permission. A ptr IF
 * or normal Bool control supplies its genuine commit-pending candidate to
 * freeze the same receipt's semantic storage; NULL retains the existing
 * node-only seal. */
NLCheckStatus nl_h_custody_seal_result(NLCheckedFragment *parent,
                                       NLCheckedFragment *child,
                                       NLCheckedNodeId call,
                                       const NLSemanticContext *result_world);
/* CHECK appends the second actual after both evaluations. Complete that one
 * link in the original first actual and its existing node-only result seal. */
NLCheckStatus nl_h_custody_link_usize_actual(NLCheckedFragment *,
                                             NLCheckedNodeId enclosing_call,
                                             NLCheckedNodeId first,
                                             NLCheckedNodeId second);
bool nl_h_custody_result_valid(const NLCheckedFragment *parent,
                               NLCheckedNodeId call);
/* Coverage observation of this same canonical receipt, not validation or a
 * truth/owner grant. Consumers needing world bytes require this AND the
 * existing result validator; a legacy node-only receipt is insufficient. */
bool nl_h_custody_result_world_present(const NLCheckedFragment *parent,
                                       NLCheckedNodeId call);
typedef enum {
    NL_ENTRY_EVIDENCE_INVALID,
    NL_ENTRY_EVIDENCE_UNSEALED,
    NL_ENTRY_EVIDENCE_NODES,
    NL_ENTRY_EVIDENCE_WORLD
} NLEntryEvidence;
/* An absent optional CLI entry seal is distinct from a damaged issued seal.
 * This authenticates the actual published entry before backend selection. */
NLEntryEvidence nl_h_custody_entry_evidence(const NLCheckedFragment *);
/* Historical observation only. The actual parent and recorded call select a
 * live COMMITTED BODY; current world/view integrity is not authenticated. */
const NLCheckedFragment *nl_h_custody_observe_body(const NLCheckedFragment *,
                                                   NLCheckedNodeId);
/* Record exact positional binding at CHECK BODY entry. Consumers validate
 * the owning call and sealed world before using a binding after Change. */
void nl_h_custody_record_exact_formals(NLCheckedFragment *, NLSymbolId);
NLSymbolId nl_h_custody_exact_formals(const NLCheckedFragment *,
                                      NLCheckedNodeId);
bool nl_h_custody_validate(const NLCheckedFragment *root);
/* A reader that walks the whole unchanged entry asks for the same validation at
 * every branch. Between hold and release the first answer stands, so the walk
 * does not cost the size of the entry once more for each branch. */
void nl_h_custody_hold(const NLCheckedFragment *root);
void nl_h_custody_release(const NLCheckedFragment *root);
/* Only the unpublished CHECK transaction may validate its commit candidate.
 * Published validation always follows the canonical recorded world. */
bool nl_h_custody_validate_candidate(const NLCheckedFragment *root,
                                     const NLSemanticContext *candidate);
/* Recognize the canonical BODY and its attached CHECK state before reserve.
 * The arithmetic caller still authenticates the registered source event. */
bool nl_h_custody_is_body(const NLCheckedFragment *);
/* Resolve the existing BODY edge. CHECK may inspect its pending reservation.
 * Published consumers read the original world through the existing seals. */
const NLCheckedFragment *
nl_h_custody_body_caller(const NLCheckedFragment *,
                         const NLSemanticContext *working,
                         NLCheckedNodeId *call);
/* Locate the owning registered BODY invocation of a canonical normal IF arm.
 * The CHECK planner supplies its exact parent while the graph is unpublished.
 * Callers verify the registered source, IF and exact syntax event separately.
 */
const NLCheckedFragment *
nl_h_custody_if_body(const NLCheckedFragment *arm,
                     const NLCheckedFragment *if_parent, size_t *function);
/* Verify a borrowed result and post-state together in their canonical arm. */
bool nl_h_custody_normal_if_edge(const NLCheckedFragment *, NLCheckedNodeId,
                                 size_t, const NLCheckedFragment *,
                                 const NLSemanticContext *, NLCheckedResult);
/* CHECK appends the canonical arm's exits and records their parent positions.
 * Consumers check the same projection without independently counting exits
 * in the enclosing function to decide what belongs to this arm. */
NLCheckStatus nl_h_custody_merge_arm_exits(NLCheckedFragment *, NLCheckedNodeId,
                                           const NLCheckedFragment *);
bool nl_h_custody_arm_exit_projection(const NLCheckedFragment *,
                                      NLCheckedNodeId, size_t,
                                      const NLCheckedFragment *, size_t *);
bool nl_h_custody_consume_arm_exits(const NLCheckedFragment *, NLCheckedNodeId,
                                    size_t, const NLCheckedFragment *,
                                    size_t *);
/* CHECK joined the ordinary Copy result and current field from the canonical
 * normal arms. The choice's receipt lives with its existing custody. */
NLCheckStatus nl_h_custody_record_copy_match_join(NLCheckedFragment *,
                                                  NLCheckedNodeId,
                                                  const NLSemanticContext *,
                                                  NLPlaceId);
bool nl_h_custody_copy_match_join(const NLCheckedFragment *, NLCheckedNodeId);
/* Borrowed structural views only; never an owner/source-authority receipt. */
bool nl_h_custody_borrow_valid(const NLCheckedFragment *fragment);
bool nl_h_origin_has_sites(const NLCheckedFragment *root);
/* Returns false only for artifacts outside the CHECK-owned protocol. */
bool nl_h_custody_destroy_children(NLCheckedFragment *);

/* CHECK-only construction; no public authority or externally supplied receipt.
 * The incomplete type is deliberately not defined in the shared header. */
NLCheckStatus nl_h_origin_site(NLCheckedFragment *root,
                               NLCheckedFragment *invocation,
                               NLCheckedNodeId call, NLCheckedFragment *parent,
                               NLCheckedNodeId match, NLCheckedNodeId trial,
                               const NLSemanticContext *cut);
void nl_h_origin_fork(NLCheckedFragment *parent, NLCheckedNodeId match,
                      size_t ordinal, NLCheckedFragment *child);
void nl_h_origin_arm(NLCheckedFragment *parent, NLCheckedNodeId match,
                     size_t ordinal, NLCheckedFragment *child);
void nl_h_origin_take_arm(NLCheckedFragment *parent, NLCheckedNodeId match,
                          size_t ordinal, size_t slot);
void nl_h_origin_finish_site(NLCheckedFragment *, NLCheckedNodeId);
void nl_h_origin_take_body(NLCheckedFragment *, NLCheckedFragment *,
                           NLCheckedNodeId, size_t);
void nl_h_origin_close(NLCheckedFragment *);
bool nl_h_origin_validate(const NLCheckedFragment *);
/* Authenticate a particular allocation MATCH and its two owned arms. */
bool nl_h_origin_copy_arms(const NLCheckedFragment *entry,
                           const NLCheckedFragment *parent, NLCheckedNodeId,
                           const NLCheckedFragment *arms[2]);
bool nl_h_origin_copy_sites(const NLCheckedFragment *entry);
const NLCheckedFragment *nl_h_origin_copy_parent(const NLCheckedFragment *arm,
                                                 NLCheckedNodeId *site,
                                                 size_t *index);
bool nl_h_origin_edge(const NLCheckedFragment *root,
                      const NLCheckedFragment *parent, NLCheckedNodeId match,
                      size_t ordinal, const NLCheckedFragment *child);
/* Canonical custody is independent of exchangeable graph-view entries. */
void nl_h_origin_release_fragment(NLCheckedFragment *);
#endif
