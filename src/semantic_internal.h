#ifndef NEWLANG_SEMANTIC_INTERNAL_H
#define NEWLANG_SEMANTIC_INTERNAL_H

#include "captured_trace_internal.h"
#include "control.h"
#include "frozen_copy_internal.h"
#include "newlang/captured_closure.h"
#include "newlang/checked.h"
#include "newlang/node_join.h"
#include "newlang/raw_storage.h"
#include "ordinary_name.h"

#include <stdio.h>

/* Borrowed spelling; only ordinary lexical names, never member labels.
 * Draft 17.14 preserves core/structural reasons without changing lexer tokens.
 */
bool nl_sem_lexical_name_admissible(const void *bytes, size_t length);

typedef struct {
    size_t start, length;
    NLRawRepView state;
} NLRawInterval;
enum {
    NL_RAW_WRITTEN_OFFSETS = 16
};
typedef struct {
    NLSemanticBackingView view;
    NLRawInterval *intervals; /* owning full-range partition */
    size_t count;
    NLValueId definition_allocation; /* temporary definition model */
    size_t named; /* the audit: of the root or the Storage that it backs */
    /* The bytes at these offsets are Defined, although no one knows which
     * bytes they are. A full list forgets the oldest. */
    NLValueId written[NL_RAW_WRITTEN_OFFSETS];
    size_t written_count;
} NLRawRegionEntry;

/* The offsets, or the lengths, that one evaluated value can have. */
typedef struct {
    size_t lower, upper;
    NLValueId origin; /* zero when no one knows where the value was issued */
} NLRawSelection;

/* The record has no padding, so a new member makes this size wrong. Then add it
 * to both comparisons, below and in same_continuation.c, and to the hash of a
 * list. */
_Static_assert(sizeof(NLReferenceFacts) - sizeof(size_t) ==
                   sizeof(NLPlaceId) + sizeof(NLIncarnationId) +
                       sizeof(NLScopeId) + sizeof(NLProvenance) +
                       2 * sizeof(bool) + sizeof(uint16_t) +
                       sizeof(NLOccurrenceId),
               "compare each member of a reference");
static inline bool nl_same_reference(NLReferenceFacts a, NLReferenceFacts b)
{
    return a.place == b.place && a.incarnation == b.incarnation &&
           a.scope == b.scope && a.provenance == b.provenance &&
           a.readable == b.readable && a.writable == b.writable &&
           a.occurrence_dependency == b.occurrence_dependency &&
           a.assumed == b.assumed && a.named == b.named;
}

/* The members of a value, the parts of a place and the alternatives of a
 * reference can be as many as an Array has elements. A context and its clones
 * keep one immutable copy of each such list. Two lists of one family are the
 * same exactly when they stand at the same address. */
typedef struct NLValueLists NLValueLists;
bool nl_list_holds(const void *list, size_t count);
NLCheckStatus nl_lists_create(NLSemanticContext *);
NLCheckStatus nl_lists_share(const NLSemanticContext *, NLSemanticContext *);
void nl_lists_release(NLSemanticContext *);
NLCheckStatus nl_list_ids(NLSemanticContext *, const size_t *, size_t,
                          const size_t **);
NLCheckStatus nl_list_references(NLSemanticContext *, const NLReferenceFacts *,
                                 size_t, const NLReferenceFacts **);
/* A list to fill in before its value or place is issued. The family frees it.
 * nl_list_room returns the given draft, or a larger copy, with one free entry
 * after the first count. */
size_t *nl_list_draft_ids(NLSemanticContext *, size_t count);
NLReferenceFacts *nl_list_draft_references(NLSemanticContext *, size_t count);
NLReferenceFacts *nl_list_room(NLSemanticContext *, const NLReferenceFacts *,
                               size_t count);
static inline bool nl_same_ids(const size_t *a, const size_t *b, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}
NLCheckStatus nl_sem_set_fields(NLSemanticContext *, NLValueId,
                                const NLValueId *, size_t);
_Static_assert(NL_SEMANTIC_MAX_VARIANTS <= 64,
               "a set of variants has a bit for each of them");
static inline uint64_t nl_sem_variant_bit(size_t variant)
{
    return UINT64_C(1) << (variant - 1);
}
/* The value never has this variant. */
static inline bool nl_sem_absent_variant(const NLSemanticValueView *sum,
                                         size_t variant)
{
    return sum->variant ? sum->variant != variant
                        : sum->absent_variants & nl_sem_variant_bit(variant);
}
/* What is known of the payload that the value has as this variant. */
NLValueId nl_sem_payload_bounds(const NLSemanticValueView *, size_t variant);
/* The variants that the list has an entry for: all, or none. */
size_t nl_sem_payload_count(const NLSemanticValueView *);
/* Takes one entry for each variant of the type of the value. */
NLCheckStatus nl_sem_set_payload_bounds(NLSemanticContext *,
                                        NLSemanticValueView *,
                                        const NLValueId *);

typedef struct {
    size_t size, alignment, maximum;
} NLNominalUsizeTarget;

/* One source declaration, with one lexical formal. Zero in a field's type
 * expression refers to that formal. The shared declaration, not its name or
 * location, identifies the family across ordinary context clones. */
typedef struct {
    size_t owners;
    char *name, *formal;
    NLAggregateField fields[NL_SEMANTIC_MAX_FIELDS];
    size_t field_count;
    size_t function;
    const NLSyntaxView *producer; /* borrowed from the retained main body */
    NLNominalUsizeTarget usize_target;
} NLNominalFamily;

typedef struct {
    size_t size, alignment;
    size_t field_offsets[NL_SEMANTIC_MAX_FIELDS];
} NLNominalLayout;

typedef struct {
    size_t size, alignment, payload_offset;
} NLSumLayout;

typedef struct {
    char *name;
    const NLNominalFamily *nominal_family; /* borrowed from owning context */
    NLTypeId nominal_argument;
    bool incomplete, recursive_header, ordinary_result;
    /* An ordinary product that a link names before its members complete. */
    bool linked;
    /* A type of C. Its one member only gives refs to it the form of refs to an
     * ordinary product, and is called NL_FOREIGN_MEMBER and the name in C. No
     * value of it exists (section 31.2). */
    bool foreign;
    size_t ordinary_sum_depth; /* zero for types outside the value carrier */
    NLTypeId allocated_target,
        one_backing_target; /* closed allocation/result registry */
    NLTypeId
        option_target; /* canonical Option instantiation argument, not name */
    NLSemanticTypeView view;
    char *field_names[NL_SEMANTIC_MAX_FIELDS]; /* none for an element */
    const NLTypeId *field_types;
    /* One entry for each variant, and no lists without variants. Both lists
     * and the names are one allocation, which starts at the types. */
    NLTypeId *variant_types;
    const char **variant_names;
} NLTypeEntry;
NLCheckStatus nl_sem_set_variants(NLTypeEntry *, const NLSumVariant *, size_t);
/* Every authority of such a value lies in its own members. Ordinary Copy data
 * can be duplicated and dropped; a heap array only moves (section 3.2c). */
static inline bool nl_package_type(const NLSemanticTypeView *type)
{
    return type->owns_heap || (type->is_copy && type->is_discardable);
}
static inline size_t nl_type_label_count(const NLTypeEntry *type)
{
    return type->view.kind == NL_TYPE_ARRAY ? 0 : type->view.field_count;
}
typedef struct {
    char *name;
    NLSemanticBindingView view;
    bool hidden; /* lexical scope ended; stable historical IDs remain */
} NLBindingEntry;
typedef struct NLFunctionBody {
    size_t owners;
    NLSource *source;
    size_t start; /* of the source, in the text that it was copied from */
    NLSyntaxTree *syntax;
    char *parameter_names[NL_SEMANTIC_MAX_PARAMETERS];
    size_t count;
    char *foreign; /* its name in C, or NULL (section 31.2) */
    NLTypedOwnerDefinition owner_definition;
    uint64_t
        custody_cases; /* independently checked variants of the owning formal */
} NLFunctionBody;      /* immutable plan; only ownership count is mutable */

typedef struct {
    const char *name; /* static for prelude; owned for registered entries */
    NLCheckedKind kind;
    NLTypeId *parameters;
    size_t count;
    NLTypeId result;
    bool caller_effects, hidden_dependencies, owner_receiver;
    NLFunctionBody *body; /* owned retained plan, NULL for signature-only */
    /* For a function that a chain of calls can enter again: what a call does
     * as far as the signature tells, and the first function of its cycle. */
    NLFunctionBody *summary;
    size_t cycle;
    bool enters_cycle; /* it is in a cycle, or its calls lead to one */
    bool wide; /* only the wide search for relations accepts the definition */
} NLFunctionEntry;
/* The conditions that nothing gets past, where an operation behind them was
 * accepted for that reason alone. */
enum {
    NL_UNENTERED_ARMS = 32
};
typedef struct {
    struct {
        NLSourceSpan condition;
        size_t arm; /* as in NLIntegerGuard */
        bool match;
    } arms[NL_UNENTERED_ARMS];
    size_t count;
    size_t placed; /* these are spans of the input, and the rest of one body */
} NLUnenteredArms;
/* Each `unchecked` that nothing proves, once with no call, and once with each
 * call that relies on it, by the bytes of the unit where they start. */
typedef struct {
    size_t promise;
    bool called;
    size_t call;
    size_t function; /* every call of this one relies on it too */
} NLPromise;
typedef struct {
    NLPromise *items; /* owned */
    size_t count, room;
    bool failed; /* no memory */
} NLPromises;
void nl_promises_note(NLPromises *, NLPromise);
struct NLSemanticContext {
    NLValueLists *lists;
    NLFrozenParts *frozen; /* for the copies made of this world */
    NLSemanticOccurrenceView *occurrences;
    size_t occurrence_count;
    NLTypeEntry *types;
    size_t type_count;
    NLBindingEntry *bindings;
    size_t binding_count;
    NLSemanticValueView *values;
    size_t value_count;
    NLSemanticPlaceView *places;
    size_t place_count;
    NLSemanticDomainView *domains;
    size_t domain_count;
    NLSemanticScopeView *scopes;
    size_t scope_count;
    NLFunctionEntry *functions;
    size_t function_count;
    NLIncarnationId last_incarnation;
    NLValueFactId last_value_fact;
    NLRawRegionEntry *regions;
    size_t region_count, raw_interval_count;
    /* The first values of an isolated definition are its formals. An owner
     * among them has no region until an operation models one. */
    size_t definition_owner_values;
    NLNominalFamily *nominal_family;
    /* The Return whose state this is lies in an arm that no execution of the
     * checked path enters. */
    bool unreached_return;
    bool external_arguments; /* C passes them: the bodies need the world */
    /* Every loop is an ordinary one, and every entry keeps its world for the
     * ordinary emitter. No specialized route takes a part of the unit. */
    bool ordinary_only;
    /* No call of a definition goes by a summary (#2596). */
    bool with_bodies;
    bool *specialized; /* borrowed: a specialized route took a loop, or NULL */
    NLUnenteredArms *unentered; /* borrowed, or NULL */
    NLPromises *promises;       /* borrowed, or NULL */
    FILE *definition_trace;     /* borrowed, or NULL */
    /* Borrowed, or NULL: an audit compares what each definition tells of its
     * calls with what the check of each call finds. */
    struct NLSummaries *summaries;
    /* Borrowed, or NULL: gets the summaries that proved every definition. */
    struct NLSummaries **told;
};
typedef struct NLSummaries NLSummaries;
NLSummaries *nl_summaries_create(bool audited);
void nl_summaries_destroy(NLSummaries *);
/* The calls in this function go by the summaries of their functions, or by the
 * bodies. False for the bodies, also where the definition needed them. */
bool nl_summaries_tell(NLSummaries *, size_t function, bool telling);
/* Whether the summaries prove a definition with the wide search only. */
bool nl_summaries_wide(const NLSummaries *);
/* Whether the host had no memory for a question about a summary. */
bool nl_summaries_failed(const NLSummaries *);
/* The body that a call walks which goes by the summary, or NULL. */
const NLFunctionBody *nl_summary_body(const NLSemanticContext *,
                                      size_t function);
/* Writes one JSON object in each line: the summary of each function, each
 * answer of the check that the summary denies, and the counts. */
bool nl_summaries_render(NLSummaries *, bool accepted, FILE *, size_t *wrong);
/* Binds one name for each parameter of the function, to a value of which only
 * the type is known. A call with these names stands for every call from C. */
NLCheckStatus nl_semantic_bind_external_arguments(NLSemanticContext *context,
                                                  size_t function,
                                                  const char *const *names);
typedef struct {
    NLCheckedNodeId match;
    struct NLCheckedFragment *artifact; /* owns hypothetical arm context */
    /* Borrowed issuance-time identity, independent of the current child
     * view. Only the authentic parent-owned record is a trusted anchor;
     * this is not a seal for arbitrary writable/caller-supplied parents. */
    const NLSemanticContext *context_origin;
} NLCheckedArm;
typedef struct NLCapturedClosure {
    NLCapturedClosureView view;
    NLSemanticContext *ancestor_owned, *closed_owned;
    const NLSemanticContext *parent_world;
    struct {
        NLSemanticContext *entry; /* owned pre-grant fork snapshot */
        const NLSemanticContext *entry_origin; /* nominal owned fork anchor */
        const NLCheckedFragment *arm;          /* borrowed owning subtree */
        const NLSemanticContext *world;        /* exact owned arm identity */
    } branches[2];
} NLCapturedClosure;
typedef struct {
    NLCheckedNodeId node;
    const NLSemanticContext *world;
    NLSemanticContext *before, *after; /* owned point-in-time worlds */
    const NLSemanticContext *before_origin, *after_origin;
} NLCapturedChange;
typedef struct NLNodeJoinProof {
    NLNodeJoinView view;
    NLSemanticContext *entry_owned, *post_owned, *arm_entry[2];
    const NLSemanticContext *arm_origin[2];
    const NLCheckedFragment *parent;
    bool complete;
    struct NLNodeJoinProof *next;
} NLNodeJoinProof;
NLCheckStatus nl_array4_registry(NLSemanticContext *, NLTypeId *);
bool nl_array4_type(const NLSemanticContext *, NLTypeId);
NLCheckStatus nl_fixed_array_registry(NLSemanticContext *, NLTypeId, size_t,
                                      NLTypeId *);
NLCheckStatus nl_unknown_array_registry(NLSemanticContext *, NLTypeId,
                                        NLTypeId *);
NLCheckStatus nl_heap_array_registry(NLSemanticContext *, NLTypeId, NLTypeId *);
bool nl_fixed_array_type(const NLSemanticContext *, NLTypeId);
/* The owner of elements whose number is only known when it runs. */
bool nl_heap_array_type(const NLSemanticContext *, NLTypeId);
bool nl_array_element_type(const NLSemanticContext *, NLTypeId);
/* The span that a callee receives. Its body learns no extent from a call. */
void nl_formal_span(const NLSemanticContext *, NLSemanticValueView *);
bool nl_span_package(const NLSemanticContext *, NLSemanticValueView);
bool nl_span_option_type(const NLSemanticContext *, NLTypeId);
NLValueId nl_span_option_payload(NLSemanticValueView);

NLCheckStatus nl_array4_capture(NLCheckedFragment *, NLCheckedNodeId,
                                const NLSemanticContext *);
/* Additional actual source construction events. The original first-event
 * fields stay inline for the frozen P534 internal fault-test hooks. */
typedef struct NLArray4Capture {
    NLSemanticContext *world;
    NLCheckedNodeId binding;
    struct NLArray4Construction *issued;
    struct NLArray4Capture *next;
} NLArray4Capture;
NLCheckStatus nl_usize_arithmetic_capture(NLCheckedFragment *, NLCheckedNodeId,
                                          const NLSyntaxNode *,
                                          const NLSemanticContext *);
typedef struct NLJoinRoom {
    struct NLJoinRoom *outer;
    max_align_t entries[];
} NLJoinRoom;
struct NLCheckedFragment {
    NLJoinRoom *join_rooms; /* owned, for the joins under way */
    struct NLHOriginOwner *h_origin;
    struct NLIfFieldProof *if_fields;
    void (*destroy_if_fields)(NLCheckedFragment *);
    struct NLLinearBreakProof *linear_breaks;
    void (*destroy_linear_breaks)(NLCheckedFragment *);
    struct NLCopyBodyProof *copy_body;
    void (*destroy_copy_body)(NLCheckedFragment *);
    struct NLUsizeAdditionProof *usize_additions;
    void (*destroy_usize_additions)(NLCheckedFragment *);
    NLSemanticContext *array4_world; /* owned live placement checkpoint */
    NLCheckedNodeId array4_binding;
    struct NLArray4Construction
        *array4_issued;           /* immutable source event record */
    NLArray4Capture *array4_more; /* owned source-order event chain */
    /* Owned checkpoint of the exact read before its temporary results end. */
    NLSemanticContext *array4_read_world;
    NLCheckedNodeId array4_read;
    /* Borrowed finite IF fork lineage. Never authority, ownership, or a
     * general CFG edge; parent owns this arm and outlives its borrowed view. */
    const struct NLCheckedFragment *if_parent;
    NLCheckedNodeId if_parent_node;
    size_t if_arm_index;
    const struct NLCheckedFragment *result_match_parent;
    NLCheckedNodeId result_match_node;
    size_t result_match_arm_index;
    /* What the arm of this variant received from its operand. */
    NLValueId result_match_payload;
    size_t result_match_variant;
    /* The same lineage for an arm of a Copy grant. Its site and arm index are
     * authenticated by the origin record. */
    const struct NLCheckedFragment *grant_parent;
    const NLNodeJoinProof *node_join_parent; /* finite fork lineage only */
    NLNodeJoinProof *node_joins; /* owned finite source-issued checkpoints */
    void (*destroy_node_joins)(NLCheckedFragment *);
    NLCapturedChange *field_changes[NL_CAPTURED_CHANGE_CAPACITY];
    size_t field_change_count;
    void (*destroy_field_changes)(NLCheckedFragment *);
    struct NLCapturedReads *captured_reads; /* owned temporal read events */
    NLCapturedClosure *captured_closure;
    void (*destroy_captured_closure)(NLCapturedClosure *);
    NLSemanticContext *owner_entry; /* exact pre-callee actual world snapshot */
    NLCheckedNodeId owner_entry_call;
    void (*destroy_owner_entry)(NLSemanticContext *);
    /* Nested allocation proof target; owned ancestor-only closed snapshot,
     * independent of either hypothetical arm and later lexical cleanup. */
    NLSemanticContext *captured_post;
    NLCheckedNodeId captured_match;
    void (*destroy_captured_post)(NLSemanticContext *);
    NLControlExits *loop_returns; /* owned early loop Return evidence */
    NLControlExits *exits;        /* owned complete finite control evidence */
    NLControlTarget *function_target; /* owned boundary identity, if any */
    /* The ordinary scalar iteration retains its checked header and borrows
     * its lexical owner for replay of facts about preserved entry values. */
    NLLoopHeader *scalar_loop_header;
    const struct NLCheckedFragment *scalar_loop_owner;
    NLCheckedNodeId scalar_loop_site;
    NLSymbolId scalar_loop_parameter;
    struct NLLoopRelations *loop_relations; /* owned, for an ordinary loop */
    /* Owned, for a function. What was not found of its result. */
    struct NLLoopRelations *result_relations;
    NLQuantityReturnReceipt
        *quantity_return_receipt; /* owned private CHECK issuance record */
    const NLSource *source;
    const NLSemanticContext *context;
    NLCheckedNodeView *nodes;
    struct NLIssuedIndex *issued; /* owned, a cache over the nodes */
    size_t count, capacity;
    NLCheckedNodeId root;
    NLCheckedArm *arms;
    size_t arm_count;
    NLValueFactId branch_fact_prefix; /* original current-value facts */
    size_t branch_value_prefix; /* proven original IDs for IF exit rebasing */
    /* The result of this function stands for the owner that any way out hands
     * on. The values up to the prefix are from before the call. */
    bool owner_exits_joined;
    size_t exit_value_prefix;
    /* The caller of this body shares its values. Later IDs belong to the
     * body. This names where a value was issued and borrows no path fact. */
    const struct NLCheckedFragment *value_caller;
    size_t caller_values;
    /* The body has new values for the arguments that are passed by value. */
    bool without_numbers;
    bool wide; /* its questions use the wide search */
    /* Of the questions of a whole check, in the fragment that it began with. No
     * limit if that is zero. */
    size_t proof_work, proof_limit;
    /* What is left for the questions that only a summary asks, while it does,
     * or for all of them in a trial of a definition. */
    size_t *proof_room;
    /* A proof about this body read what only its caller knows. */
    const NLSemanticContext *unfinished; /* its world while it is checked */
    bool asked_caller;
    bool asked_result; /* a caller asked what its exits have in common */
    bool paths_closed;
    /* Holds this body while a later call can reuse its answer. */
    const struct NLCheckedFragment **answer;
    void (*destroy_context)(NLSemanticContext *); /* arm snapshots only */
    struct NLCheckedFragment **bodies;
    NLCheckedNodeId *body_calls;
    size_t body_count;
    NLFunctionBody *body_owner;
    void (*release_body)(NLFunctionBody *);
};

NLCheckStatus nl_node_join_prepare(NLCheckedFragment *, NLCheckedNodeId,
                                   const NLSemanticContext *, NLValueId);
NLCheckStatus nl_node_join_fork(NLCheckedFragment *, NLCheckedNodeId, size_t,
                                NLCheckedFragment *);
NLCheckStatus nl_node_join_finish(NLCheckedFragment *, NLCheckedNodeId,
                                  NLPlaceId, const NLSemanticContext *);
void nl_node_join_destroy(NLCheckedFragment *);
/* Shared exact arm-frame kernel; no issuer state or post commitment. */
NLCheckStatus nl_node_join_arm_check(const NLSemanticContext *,
                                     const NLCheckedFragment *, NLValueId,
                                     NLPlaceId *);

NLCheckStatus nl_captured_change_begin(NLCheckedFragment *, NLCheckedNodeId,
                                       const NLSemanticContext *);
NLCheckStatus nl_captured_change_end(NLCheckedFragment *,
                                     const NLSemanticContext *);
NLCheckStatus nl_captured_read_begin(NLCheckedFragment *, NLCheckedKind,
                                     const NLSemanticContext *);
NLCheckStatus nl_captured_read_end(NLCheckedFragment *, NLCheckedNodeId,
                                   const NLSemanticContext *);
bool nl_node_unit_arm_frame(const NLSemanticContext *,
                            const NLSemanticContext *, NLValueId,
                            const NLCheckedNodeView *);
bool nl_scalar_copy_arm_frame(const NLSemanticContext *,
                              const NLSemanticContext *, NLValueId,
                              const NLCheckedNodeView *);
NLCheckStatus nl_captured_closure_create(const NLSemanticContext *,
                                         NLCapturedClosure **);
void nl_captured_closure_destroy(NLCapturedClosure *);
NLCheckStatus nl_captured_closure_finish(NLCheckedFragment *, NLCheckedNodeId);
/* Explicitly isolated checker-integration entry. No CLI/source admission
 * flag, host seed or allocation grant. Parses/checks the supplied real unit
 * through the same body/primitive transactions; result owns its context. */
NLCheckStatus nl_captured_closure_probe(const NLSyntaxTree *,
                                        NLCheckedFragment **,
                                        NLCheckDiagnostic *);

/* All ref consumers either iterate this may-set or explicitly reject it.
 * A concrete fact remains the P3 representation when reference_count == 0. */
static inline size_t nl_sem_ref_count(NLSemanticValueView v)
{
    return v.reference_count == 0 ? 1 : v.reference_count;
}
static inline NLReferenceFacts nl_sem_ref_fact(NLSemanticValueView v, size_t i)
{
    return v.reference_count == 0 ? v.reference : v.references[i];
}

/* No name of a source has this form. */
#define NL_FOREIGN_MEMBER "extern(c) "
/* The name in C of a type that C defines, after struct or union if needed. */
static inline const char *nl_foreign_type_name(const NLTypeEntry *type)
{
    return type->field_names[0] + sizeof(NL_FOREIGN_MEMBER) - 1;
}

NLCheckStatus nl_body_create(const NLSyntaxTree *, const NLFunctionParameter *,
                             size_t, NLFunctionBody **);
/* A body with one operation that does what the signature tells. */
NLCheckStatus nl_body_create_summary(const NLFunctionParameter *, size_t,
                                     NLFunctionBody **);
/* The same, where the text around that operation tells more of the result. */
NLCheckStatus nl_body_create_told(const char *text, const NLFunctionParameter *,
                                  size_t, NLFunctionBody **);
/* The body of a function that C defines under `name`: one call with its
 * parameters. */
NLCheckStatus nl_body_create_foreign(const char *name,
                                     const NLFunctionParameter *, size_t,
                                     NLFunctionBody **);
NLCheckStatus nl_body_create_span(const NLSource *, NLSourceSpan,
                                  const NLFunctionParameter *, size_t,
                                  NLFunctionBody **);
NLCheckStatus nl_body_retain(NLFunctionBody *);
void nl_body_release(NLFunctionBody *);
bool nl_owner_signature(const NLSemanticContext *, const NLTypeId *, size_t,
                        NLTypeId);
/* Independent symbolic checking: read-only registry, no concrete value/place
 * operations, no assumption that the three symbolic parameters correlate. */
NLCheckStatus nl_owner_definition(const NLSemanticContext *, NLFunctionBody *,
                                  NLTypeId, NLTypedOwnerDefinition *,
                                  NLCheckDiagnostic *);
NLCheckStatus nl_owner_relations(const NLSemanticContext *, const NLValueId *,
                                 const NLTypedOwnerDefinition *, NLSourceSpan,
                                 NLCheckDiagnostic *);
NLCheckStatus nl_owner_package_relations(const NLSemanticContext *,
                                         const NLValueId *, NLTypeId,
                                         NLValueId aggregate, NLSourceSpan,
                                         NLCheckDiagnostic *);
/* Surviving packages after body/parameter cleanup may not reference newly
 * ending local scopes/places. Used by registration, real calls and fixtures. */
NLCheckStatus nl_sem_function_exit(const NLSemanticContext *,
                                   size_t scope_floor, size_t place_floor);

/* Concrete candidate state helpers; no general allocator/transaction DSL. */
NLCheckStatus nl_sem_extend_types(NLSemanticContext *,
                                  const NLSemanticContext *);
NLCheckStatus nl_sem_clone(const NLSemanticContext *, NLSemanticContext **);
void nl_sem_commit(NLSemanticContext *, NLSemanticContext *);
/* Do two worlds that one expression left behind from the same entry, each with
 * its result or 0, go on in the same way? False where that is not shown. */
NLCheckStatus nl_sem_same_continuation(const NLSemanticContext *entry,
                                       const NLSemanticContext *a,
                                       NLValueId left,
                                       const NLSemanticContext *b,
                                       NLValueId right, bool *same);
NLCheckStatus nl_sem_compound(NLSemanticContext *, NLSemanticTypeKind, NLTypeId,
                              NLAccessSyntax, bool, NLTypeId *);
NLCheckStatus nl_sem_new_value(NLSemanticContext *, NLSemanticValueView,
                               NLValueId *);
NLCheckStatus nl_sem_new_place(NLSemanticContext *, NLTypeId, NLDomainId, bool,
                               NLValueId, NLPlaceId *);
NLCheckStatus nl_sem_install(NLSemanticContext *, NLPlaceId, NLValueId,
                             NLDomainId);
NLCheckStatus nl_sem_bind(NLSemanticContext *, const char *, NLValueId,
                          NLSymbolId *);
NLCheckStatus nl_sem_bind_in_scope(NLSemanticContext *, const char *, NLValueId,
                                   size_t binding_floor, NLSymbolId *);
NLCheckStatus nl_sem_bind_consumed(NLSemanticContext *, const char *, NLTypeId,
                                   size_t binding_floor);
NLCheckStatus nl_sem_copy_value(NLSemanticContext *, NLValueId, NLValueId *);
/* A new package takes everything over, and the source ends. */
NLCheckStatus nl_sem_transfer_value(NLSemanticContext *, NLValueId,
                                    NLValueId *);
/* The part of this package that a Copy of it issued this many IDs after the
 * package itself, or zero. */
NLValueId nl_sem_copied_part(const NLSemanticContext *, NLValueId package,
                             size_t offset);
void nl_sem_end_value(NLSemanticContext *, NLValueId);
NLCheckStatus nl_sem_new_domain(NLSemanticContext *, NLDomainId *, NLValueId *);
NLCheckStatus nl_sem_new_scope(NLSemanticContext *, NLScopeId, bool,
                               NLScopeId *);
NLCheckStatus nl_sem_fresh_fact(NLSemanticContext *, NLValueFactId *);
/* The last Change that can have put other contents into this place. */
static inline NLValueFactId nl_sem_contents_fact(const NLSemanticContext *c,
                                                 NLPlaceId id)
{
    const NLSemanticPlaceView *const place = &c->places[id - 1];
    return place->kept_at == place->current_fact ? place->kept_from
                                                 : place->current_fact;
}
NLNominalUsizeTarget nl_native_usize_target(void);
bool nl_nominal_prepare_usize_target(const NLSemanticContext *,
                                     NLNominalUsizeTarget *);
const NLNominalUsizeTarget *nl_nominal_usize_target(const NLSemanticContext *);
NLTypeId nl_nominal_lookup(const NLSemanticContext *, NLTypeId);
NLCheckStatus nl_nominal_instantiate(NLSemanticContext *, NLTypeId, NLTypeId *);
bool nl_nominal_instance(const NLSemanticContext *, NLTypeId);
bool nl_nominal_layout(const NLSemanticContext *, const NLTypeId *, size_t,
                       NLNominalLayout *);
bool nl_fixed_type(const NLSemanticContext *, NLTypeId);
bool nl_recursive_local_type(const NLSemanticContext *, NLTypeId);
/* Read-only write-admission predicate, not a mint/seed operation. Caller still
 * checks explicit domain stability, dependencies and scope/conflicts. */
NLCheckStatus nl_allocated_write_access(const NLSemanticContext *, NLValueId);
/* Private transaction helpers. No header is committed until unit completion.
 * Strings/arrays are borrowed for the call; successful types own copies. */
NLCheckStatus nl_sem_nominal(NLSemanticContext *, const char *, bool, bool,
                             NLTypeId *);
NLCheckStatus nl_recursive_header(NLSemanticContext *, const char *,
                                  NLTypeId *);
NLCheckStatus nl_recursive_option(NLSemanticContext *, NLTypeId, NLTypeId *);
NLCheckStatus nl_recursive_complete(NLSemanticContext *, NLTypeId,
                                    const NLAggregateField *, size_t);
NLCheckStatus nl_recursive_validate(const NLSemanticContext *);
bool nl_recursive_value_type(const NLSemanticContext *, NLTypeId);
NLCheckStatus nl_fixed_attach(NLSemanticContext *, NLPlaceId);
/* Coarse content top for the Copy local-Node Option only. No payload or
 * dereference facts; dependency freedom is proved separately by the join. */
bool nl_sum_unknown_node_option(const NLSemanticContext *, NLSemanticValueView);
void nl_fixed_detach(NLSemanticContext *, NLPlaceId);
NLCheckStatus nl_fixed_validate(const NLSemanticContext *);
NLCheckStatus nl_sem_validate(const NLSemanticContext *);
bool nl_fixed_overlap(const NLSemanticContext *, NLPlaceId, NLPlaceId);
bool nl_fixed_contains(const NLSemanticContext *, NLPlaceId, NLPlaceId);
bool nl_fixed_live(const NLSemanticContext *, NLPlaceId);
NLCheckStatus nl_fixed_dependencies(const NLSemanticContext *);
NLCheckStatus nl_fixed_change_dependencies(const NLSemanticContext *, NLPlaceId,
                                           NLValueId discarded);
NLCheckStatus nl_fixed_end_dependencies(const NLSemanticContext *, NLPlaceId,
                                        size_t ending_binding_floor);
NLCheckStatus nl_fixed_member_changed(NLSemanticContext *, NLPlaceId,
                                      NLValueId);
NLCheckStatus nl_fixed_change(NLSemanticContext *, NLPlaceId, NLValueId, bool);
NLCheckStatus nl_fixed_refresh_product(NLSemanticContext *, NLPlaceId);
static inline bool nl_fixed_frame_same(NLSemanticPlaceView a,
                                       NLSemanticPlaceView b)
{
    if (a.parent_aggregate != b.parent_aggregate ||
        a.parent_incarnation != b.parent_incarnation ||
        a.parent_field_index != b.parent_field_index ||
        a.fixed_field_count != b.fixed_field_count)
        return false;
    for (size_t i = 0; i < a.fixed_field_count; ++i)
        if (a.fixed_fields[i] != b.fixed_fields[i])
            return false;
    return true;
}
/* The next node after this one whose first result is the value, or zero. A
 * node keeps the first result that it was added with until it is reissued. */
NLCheckedNodeId nl_checked_issued(const NLCheckedFragment *, NLValueId,
                                  NLCheckedNodeId after);
/* The last copy of a product or a sum before this node, or of all of them. */
NLCheckedNodeId nl_checked_package_copy(const NLCheckedFragment *,
                                        NLCheckedNodeId before);
void nl_checked_reissue(NLCheckedFragment *);
/* Takes back the nodes after the first `count`. The index of what issued a
 * value then starts again, so nothing else may lower the count. */
void nl_checked_drop(NLCheckedFragment *, size_t count);
/* Lets go of the rooms that were taken after this one. */
void nl_checked_leave_joins(NLCheckedFragment *, NLJoinRoom *);
NLCheckStatus nl_checked_add(NLCheckedFragment *, NLCheckedNodeView,
                             NLCheckedNodeId *);

NLCheckStatus nl_sum_validate(const NLSemanticContext *);
NLCheckStatus nl_sum_attach(NLSemanticContext *, NLPlaceId);
void nl_sum_detach(NLSemanticContext *, NLPlaceId);
NLCheckStatus nl_sum_payload_changed(NLSemanticContext *, NLPlaceId);
bool nl_sum_authority(const NLSemanticContext *, NLTypeId);
bool nl_ordinary_sum_type(const NLSemanticContext *, NLTypeId);
bool nl_custody_copy_payload(const NLSemanticContext *, NLTypeId, NLValueId);
bool nl_custody_same_copy_payload(const NLSemanticContext *, NLValueId,
                                  const NLSemanticContext *, NLValueId,
                                  NLTypeId);
bool nl_custody_sum_cases(const NLSemanticContext *, NLValueId, size_t *,
                          uint64_t *);
bool nl_custody_conditional_sum(const NLSemanticContext *, NLValueId, size_t *,
                                size_t *);
bool nl_ordinary_copy_sum_type(const NLSemanticContext *, NLTypeId);
bool nl_custody_sum_type(const NLSemanticContext *, NLTypeId);
bool nl_ordinary_sum_payload_layout(const NLSemanticContext *, NLTypeId,
                                    NLNominalLayout *);
bool nl_link_pointer_type(const NLSemanticContext *, NLTypeId);
bool nl_root_pointer_type(const NLSemanticContext *, NLTypeId);
bool nl_link_type(const NLSemanticContext *, NLTypeId);
bool nl_pointer_sum_type(const NLSemanticContext *, NLTypeId);
bool nl_sum_owner_type(const NLSemanticContext *, NLTypeId);
bool nl_link_pointer_package(const NLSemanticContext *, NLTypeId,
                             NLSemanticValueView);
NLCheckStatus nl_link_header(NLSemanticContext *, const char *, NLTypeId *);
bool nl_ordinary_sum_loan_origin(const NLSemanticContext *, NLReferenceFacts,
                                 NLReferenceFacts *);
bool nl_ordinary_sum_package(const NLSemanticContext *, NLTypeId, NLValueId);
bool nl_ordinary_sum_layout(const NLSemanticContext *, const NLTypeId *, size_t,
                            NLSumLayout *);
NLCheckStatus nl_complete_source_sum(NLSemanticContext *, NLTypeId,
                                     const NLSumVariant *, size_t);
bool nl_ordinary_sum_unknown(const NLSemanticContext *, NLSemanticValueView);
NLCheckStatus nl_ordinary_result_registry(NLSemanticContext *, NLTypeId,
                                          NLTypeId, NLTypeId *);
NLCheckStatus nl_ordinary_option_registry(NLSemanticContext *, NLTypeId,
                                          NLTypeId *);

void nl_raw_dispose(NLSemanticContext *);
NLCheckStatus nl_raw_clone(const NLSemanticContext *, NLSemanticContext *);
NLCheckStatus nl_raw_validate(const NLSemanticContext *);
NLCheckStatus nl_raw_start_root(NLSemanticContext *, NLValueId slot, NLPlaceId);
/* The target that an unreached arm assumes for a link. */
NLCheckStatus nl_raw_assume_root(NLSemanticContext *, NLValueId, NLDomainId,
                                 NLPlaceId *out);
/* One root and backing in place of those of the owners that an IF selects
 * from. */
NLCheckStatus nl_raw_issue_selected_root(NLSemanticContext *, NLValueId,
                                         NLDomainId, NLPlaceId *, NLValueId *);
NLCheckStatus nl_raw_model_definition_root(NLSemanticContext *, NLPlaceId);
NLCheckStatus nl_raw_model_definition_storage(NLSemanticContext *, NLValueId,
                                              size_t size, size_t alignment);
void nl_raw_restore_root(NLSemanticContext *, NLSemanticContext *, NLPlaceId);
void nl_raw_return_to_entry(NLSemanticContext *, NLSemanticContext *entry);
void nl_raw_forget_root(NLSemanticContext *, NLPlaceId);
NLCheckStatus nl_raw_end_root(NLSemanticContext *, NLBackingRange,
                              NLValueId slot);
/* The caller has proved the bounds of every selection. */
bool nl_raw_defined_at(const NLSemanticContext *, NLBackingRange claim,
                       NLRawSelection offset);
NLCheckStatus nl_raw_write_at(NLSemanticContext *, NLBackingRange claim,
                              NLRawSelection offset, NLRawRepView);
NLCheckStatus nl_raw_copy_at(NLSemanticContext *, NLBackingRange destination,
                             NLRawSelection destination_offset,
                             NLBackingRange source,
                             NLRawSelection source_offset,
                             NLRawSelection count);
/* An ended region has no byte facts. */
void nl_raw_end_region(NLSemanticContext *, NLBackingRegionId);
/* Two regions with one identity and access, whatever their bytes are. */
bool nl_raw_same_backing(const NLRawRegionEntry *, const NLRawRegionEntry *);
bool nl_raw_same_bytes(const NLRawRegionEntry *, const NLRawRegionEntry *);
/* Every byte fact of the first world holds in the second one. */
bool nl_raw_includes(const NLSemanticContext *assumed,
                     const NLSemanticContext *supplied);
/* Leave in this world what holds of the bytes in each of the others. Those
 * share only the first values with it. */
NLCheckStatus nl_raw_join(NLSemanticContext *, const NLSemanticContext *const *,
                          size_t count, size_t shared_values);
NLCheckStatus nl_raw_apply(NLSemanticContext *, const NLRawOperation *,
                           const NLValueId inputs[2], NLCheckedNodeView *,
                           NLCheckDiagnostic *);

/* Trusted host-known ordinary-function boundary, INTERNAL ONLY. The caller
 * constructs/owns the semantic setup; these floors define which scopes/places
 * end at function exit. No source declaration/context admission is exposed.
 * Clone/check/commit; failure leaves context and *out unchanged. Tree/source
 * borrowed, source must outlive the owned returned checked artifact.
 */
typedef struct {
    NLTypeId result;
    size_t bindings, scopes, places;
} NLFunctionBoundary;
NLCheckStatus nl_sem_check_function_block(NLSemanticContext *,
                                          const NLSyntaxTree *,
                                          NLFunctionBoundary,
                                          NLCheckedFragment **,
                                          NLCheckDiagnostic *);

/* Private-candidate operations; caller rolls back the entire candidate on
 * failure. */
bool nl_allocated_type(const NLSemanticContext *, NLTypeId);
NLCheckStatus nl_allocated_registry(NLSemanticContext *, NLTypeId, NLTypeId *);
NLTypeId nl_transport_target(const NLSemanticContext *, NLTypeId);
bool nl_transport_relay_signature(const NLSemanticContext *, const NLTypeId *,
                                  size_t, NLTypeId);
bool nl_owner_choice_signature(const NLSemanticContext *, const NLTypeId *,
                               size_t, NLTypeId);
/* Derive a CLOSED prefix from the incoming single live allocated H only.
 * This is a comparison target, never source cleanup or an arm import.
 * Success owns *out; failure leaves output/certificate untouched. */
NLCheckStatus nl_allocated_closed_prefix(const NLSemanticContext *,
                                         NLSemanticContext **,
                                         NLCheckedNodeView *);
bool nl_packet_same_entry(const NLSemanticContext *, const NLSemanticContext *);
/* Reuse the existing exact package comparison without changing its callers. */
bool nl_node_value_same(NLSemanticValueView, NLSemanticValueView);
bool nl_allocated_post_matches(const NLSemanticContext *,
                               const NLSemanticContext *,
                               const NLCheckedNodeView *);
NLCheckStatus nl_allocated_grant(NLSemanticContext *, NLTypeId, NLTypeId, bool,
                                 NLCheckedNodeView *, NLCheckDiagnostic *);
#endif
