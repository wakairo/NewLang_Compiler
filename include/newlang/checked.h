#ifndef NEWLANG_CHECKED_H
#define NEWLANG_CHECKED_H

#include "newlang/semantic.h"

typedef size_t NLCheckedNodeId; /* artifact-local; zero absent */
typedef enum {
    NL_CHECKED_TYPE,
    NL_CHECKED_IDENTIFIER,
    NL_CHECKED_BINDING,
    NL_CHECKED_REGISTERED_CALL,
    NL_CHECKED_DOMAIN_CREATE,
    NL_CHECKED_PTR_FROM_REF,
    NL_CHECKED_DOMAIN_FINALIZE,
    NL_CHECKED_INITIALIZE,
    NL_CHECKED_TAKE,
    NL_CHECKED_DESTROY,
    NL_CHECKED_REPLACE,
    NL_CHECKED_STORE,
    NL_CHECKED_SWAP,
    NL_CHECKED_LOAN_HEADER,
    NL_CHECKED_ALLOCATE,
    NL_CHECKED_DEALLOCATE,
    NL_CHECKED_SPLIT,
    NL_CHECKED_MERGE,
    NL_CHECKED_INTO_SLOT,
    NL_CHECKED_ERASE_SLOT,
    NL_CHECKED_STORAGE_LEN,
    NL_CHECKED_STORAGE_ADDR,
    NL_CHECKED_STORAGE_READ_BYTE,
    NL_CHECKED_STORAGE_WRITE_BYTE,
    NL_CHECKED_COPY_RAW_BYTES,
    NL_CHECKED_BYTE_TO_U8,
    NL_CHECKED_U8_TO_BYTE,
    NL_CHECKED_BLOCK,
    NL_CHECKED_STATEMENT,
    NL_CHECKED_MULTI_BINDING,
    NL_CHECKED_RECEIVER,
    NL_CHECKED_AGGREGATE,
    NL_CHECKED_AGGREGATE_FIELD,
    NL_CHECKED_AGGREGATE_BINDING,
    NL_CHECKED_SUM_CONSTRUCTOR,
    NL_CHECKED_MATCH,
    NL_CHECKED_IF,
    NL_CHECKED_IF_ARM,
    NL_CHECKED_MATCH_ARM,
    NL_CHECKED_RETURN,
    NL_CHECKED_LOOP,
    NL_CHECKED_CONTINUE,
    NL_CHECKED_BREAK,
    NL_CHECKED_UNIT,
    NL_CHECKED_U8_LITERAL,
    NL_CHECKED_FIELD_READ,
    NL_CHECKED_TRY_ALLOCATE_ONE,
    NL_CHECKED_REF_FROM_PTR,
    NL_CHECKED_FIELD_REF,     /* selected mode-preserving scoped H projection */
    NL_CHECKED_LINK_READ,     /* Copy read through a checked ref operand */
    NL_CHECKED_USIZE_LITERAL, /* native target checked §6 quantity */
    /* §5.2 bool result, first_argument/next_argument are actual LTR operands;
     * name is the exact operator span. This grants no memory authority. */
    NL_CHECKED_USIZE_EQUALITY,
    NL_CHECKED_ARRAY4_CONSTRUCTOR, /* SPECULATIVE typed positional vector */
    NL_CHECKED_USIZE_ADDITION,     /* genuine LTR usize operands */
    NL_CHECKED_USIZE_SUBTRACTION,  /* guarded lhs >= rhs, fresh result */
    NL_CHECKED_USIZE_LESS_THAN,    /* ordinary Copy bool; no privileged proof */
    NL_CHECKED_USIZE_DIVISION,     /* C1249: name / typed nonzero literal */
    NL_CHECKED_USIZE_REMAINDER,    /* C1274: name % typed nonzero literal */
    NL_CHECKED_USIZE_MULTIPLICATION, /* known operands, representable product */
    NL_CHECKED_ADDR_FROM_PTR,        /* nominal coordinate without provenance */
    NL_CHECKED_ADDR_EQUALITY,
    NL_CHECKED_ADDR_INEQUALITY,
    NL_CHECKED_ADDRESS_DATA_CONVERSION,
    NL_CHECKED_UINTPTR_EQUALITY,
    NL_CHECKED_UINTPTR_INEQUALITY,
    NL_CHECKED_UINTPTR_REMAINDER,
    NL_CHECKED_UINTPTR_ADDITION,
    NL_CHECKED_UINTPTR_SUBTRACTION,
    NL_CHECKED_NUMERIC_CONVERSION,
    /* Other flat usize comparisons: !=, <=, >, >=. The same Bool result,
     * LTR operand links and operator span as USIZE_EQUALITY apply. */
    NL_CHECKED_USIZE_COMPARISON,
    NL_CHECKED_U16_LITERAL, /* exact fixed-width §6 scalar */
    NL_CHECKED_INTEGER_LITERAL,
    NL_CHECKED_INTEGER_BINARY,
    NL_CHECKED_INTEGER_NEGATION, /* §5.3, modular */
    /* §8.4 check mode. The initializer is the evaluated Bool; normal
     * completion yields unit. This is neither Return nor an authority grant. */
    NL_CHECKED_ASSERT,
    /* Decisive Bool synthesized only in a logical IF's skipped arm. */
    NL_CHECKED_SHORT_CIRCUIT_BOOL,
    NL_CHECKED_FIXED_ARRAY_CONSTRUCTOR,
    NL_CHECKED_ARRAY_SPAN,
    NL_CHECKED_SPAN_LENGTH,
    NL_CHECKED_SUBSPAN,
    NL_CHECKED_SPAN_ELEMENT,
    NL_CHECKED_COPY_ELEMENTS, /* section 25.6a */
    /* Section 31.2. The whole body of a function that C defines. */
    NL_CHECKED_FOREIGN_CALL,
    /* Section 3.2c. The result of the trial is an Option of the array. */
    NL_CHECKED_TRY_HEAP_ARRAY,
    NL_CHECKED_RELEASE_HEAP,
    NL_CHECKED_BOOL_LITERAL /* §6.2, known core bool with its exact span */
} NLCheckedKind;
typedef enum {
    NL_VALUE_USE_NONE,
    NL_VALUE_COPIED,
    NL_VALUE_CONSUMED,
    NL_VALUE_REBORROWED,
    NL_VALUE_RECEIVED /* produced responsibility -> binding, never a Copy-use */
} NLValueUse;
typedef struct {
    NLTypeId type;
    NLValueId value;
} NLCheckedResult;
/* Point-in-time checked evidence; locals may be ended in the final context.
 * All IDs belong to this fragment's context, never a C address/offset. */
typedef struct {
    bool present, dependency_compatible;
    NLSymbolId base;
    NLTypeId nominal, type;
    size_t index;
    NLPlaceId parent, child;
    NLIncarnationId parent_incarnation, child_incarnation;
    NLValueFactId parent_fact, child_fact, parent_post_fact, child_post_fact;
    NLAccessSyntax access;
    NLValueId old_value, new_value;
    NLOccurrenceId payload_occurrence, post_payload_occurrence;
} NLCheckedField;
typedef struct {
    NLSymbolId source, stability;
    NLSourceSpan binding, body_open, body_interior, body_close;
    NLAccessSyntax access;
    bool is_exclusive;
    bool stability_weakened;
    NLPlaceId place;
    NLIncarnationId incarnation;
    NLDomainId domain;
    NLScopeId scope, dependency_scope;
    bool prevent_lifetime_end;
    bool prevent_conflicting_access;
    bool body_nonescape_proved; /* false for header-only P3 */
    bool implicit_local, from_ptr, normal_result_forwarded;
    NLSymbolId ref_symbol; /* resolved body-local binder, not source text */
} NLCheckedLoanPlan;
typedef struct {
    NLCheckedKind kind;
    NLSourceSpan span, name, qualifier;
    size_t variant;
    bool borrowed_match;
    /* A fallible trial has no common-context result package. Owned arm worlds
     * record conditional grants only; success is never a runtime assertion. */
    bool allocation_trial, allocation_success;
    NLTypeId allocation_target;
    size_t allocation_size, allocation_alignment;
    NLBackingRegionId backing;
    NLValueId allocation_authority, storage_authority;
    NLPlaceId lifetime_place;
    NLIncarnationId lifetime_incarnation;
    NLDomainId lifetime_domain;
    NLBackingRange lifetime_range;
    /* MATCH: every normal arm proved identical to the incoming public frame.
     * Only symbols in this prefix can be mapped to ancestor C carriers;
     * arm-local symbols belong to the separately owned arm context. */
    bool normal_frame_unchanged;
    size_t match_binding_prefix;
    /* Nested allocation only: BOTH owned arms proved this pre-fork head's
     * complete closure against a post-state derived solely from the parent.
     * IDs are ancestor-prefix identities in this fragment's world; arm-local
     * IDs remain qualified by nl_checked_match_arm's owned path. */
    /* One original LiveTail packet fork. Worlds and IDs are a qualified
     * ancestor-prefix mapping, never an arm-local owner/custody join. */
    struct {
        bool closed, retained; /* distinct common targets; never differential */
        const NLSemanticContext *entry_world, *post_world;
        NLCheckedNodeId producer;
        NLValueId packet;
        NLSymbolId binding;
    } packet_fork;
    /* Whole receiving in an arm: every inherited numeric ID is qualified
     * by this exact world and the enclosing match's common parent proof. */
    struct {
        const NLCheckedFragment *ancestor;
        const NLSemanticContext *world, *entry_world;
        NLCheckedNodeId match;
        NLValueId packet;
    } packet_origin;
    /* Finite §18.1c custody evidence; IDs belong to these owned worlds. */
    struct {
        bool entry_proved, post_proved;
        const NLCheckedFragment *origin;
        const NLSemanticContext *entry_world, *post_world, *world;
        NLCheckedNodeId origin_match;
        NLPlaceId sink;
        NLIncarnationId sink_incarnation;
        NLValueId packet, old_none, new_some;
        NLOccurrenceId occurrence;
        NLSymbolId donor, parameters[2];
    } custody_call;
    struct {
        bool present;
        NLPlaceId sink;
        NLValueId old_sum, new_sum, packet;
        NLOccurrenceId old_occurrence;
    } custody_extraction;
    unsigned custody_selected_variant;
    unsigned
        custody_none_site; /* 1: recipient old None; 2: caller final None */
    bool captured_frame_closed;
    NLBackingRegionId captured_backing;
    NLPlaceId captured_root;
    NLIncarnationId captured_incarnation;
    NLDomainId captured_domain;
    NLSymbolId captured_allocation, captured_domain_binding;
    NLTypeId type;
    NLSymbolId symbol;
    size_t function; /* resolved prelude/registered signature identity */
    bool body_backed;
    /* All IDs below belong to this artifact's world, including the separately
     * owned synchronous callee body. Never compare across match-arm worlds. */
    struct {
        NLTypedOwnerDefinition definition;
        bool entry_proved, post_proved;
        NLValueId inputs[3];
        NLSymbolId donor[3], parameters[3];
        NLPlaceId root;
        NLIncarnationId incarnation;
        NLBackingRange range;
        NLDomainId domain;
    } owner_call;
    /* §18.1b: separately owned entry/return worlds qualify every ID. */
    struct {
        NLTypedOwnerDefinition definition;
        bool entry_proved, return_proved;
        const NLSemanticContext *entry_world,
            *return_world; /* borrowed owned snapshots */
        NLValueId inputs[4], result;
        NLSymbolId donor[4], parameters[4];
        NLCheckedField head;
        NLPlaceId root;
        NLIncarnationId incarnation;
        NLBackingRange range;
        NLDomainId domain, head_domain;
        NLValueId head_before, head_after;
        NLValueFactId head_before_fact, head_after_fact;
    } producer;
    bool terminates; /* no normal outgoing edge; type 0 means absent, not never
                      */
    size_t normal_arms;       /* finite branch count, excludes return edges */
    NLCheckedResult returned; /* RETURN responsibility, not a normal result */
    bool header_inductive; /* LOOP only: abstract-input transfer + all backedges
                            */
    size_t continue_edges, break_edges, return_edges;
    NLValueUse value_use;
    NLValueId copied_from; /* Checked scalar identifier's evaluated input, what
                              a read found in its place, or the heap array of a
                              span. */
    NLValueFactId read_fact; /* LINK_READ only: the last value fact of its
                                world. A later one is a later change. */
    bool contextually_weakened;
    NLTypeId parameter_type;
    NLScopeId reborrow_scope;
    NLCheckedNodeId first_argument, next_argument;
    size_t argument_count;
    NLCheckedNodeId initializer;
    NLCheckedNodeId first_item, next_item, tail;
    size_t item_count, field_index; /* field_index is declaration order */
    size_t
        result_count; /* 0 = unit/no responsibility; 1 or 2 separate values */
    NLCheckedResult results[2];
    bool has_scalar_result; /* U8/USIZE_LITERAL own checked value evidence; raw
                              observations do not mint ValuePackages. */
    NLScalarValue scalar_result;
    size_t raw_offsets[2], raw_count; /* resolved constant selections */
    NLCheckedLoanPlan loan;
    NLCheckedField field;
    bool has_reference_result;
    NLReferenceFacts reference_result; /* checked ptr_from_ref facts */
} NLCheckedNodeView;

/* Source authentication is not proof of an author's true premise. These
 * additive observations issue neither reference/owner rights nor truth.
 * Existing public structures and ordinary checked reference facts are intact.
 */
typedef enum {
    NL_CHECKED_PROOF_INVALID,
    NL_CHECKED_MACHINE_PROVED,
    NL_CHECKED_AUTHOR_PREMISE
} NLCheckedProofClass;
enum {
    NL_AUTHOR_PTR_TARGET_DOMAIN = 1
};
typedef struct {
    const NLSource *source; /* retained body Source, not just a filename */
    const NLCheckedFragment *owner;
    NLSourceSpan span;
    NLCheckedNodeId operation, pointer_argument, stability_argument;
    NLCheckedNodeId pointer_if, projection, read;
    NLTypeId target_type;
    NLValueId pointer_value, reference_value, read_value;
    NLDomainId domain;
    NLScopeId scope;
    /* Conditional anchor under assumed_conditions, NEVER NLReferenceFacts. */
    NLPlaceId conditional_target;
    NLIncarnationId conditional_incarnation;
    NLBackingRange conditional_range;
    unsigned assumed_conditions;
    bool stable_at_operation, original_live_at_operation, loan_closed;
} NLCheckedLocalAssumptionView;
/* Historical GET of a sealed record. Current caller/world integrity and the
 * human premise are not certified by observation. out is untouched on false. */
bool nl_checked_local_assumption_view(const NLCheckedFragment *,
                                      NLCheckedNodeId,
                                      NLCheckedLocalAssumptionView *out);
/* NL_CHECK_OK verifies current source/call/record integrity only. The author
 * premise remains an assumption. */
NLCheckStatus nl_checked_local_assumption_origin(const NLCheckedFragment *,
                                                 NLCheckedNodeId);
/* Classifies the custody owner's whole root. Requires canonical membership,
 * authenticated whole custody, and a current result seal at the owner's
 * root node. NL_CHECKED_PROOF_INVALID covers failed authentication and a
 * missing or failed root seal. A genuine ordinary readonly entry can have
 * committed BODY evidence and valid nested results without a root seal.
 * For a qualified root, the class records whether any recorded read relies
 * on an author premise. */
NLCheckedProofClass nl_checked_proof_class(const NLCheckedFragment *);

/* Owned artifact, immutable after success. Nodes borrow artifact until destroy.
 * Copy views if retaining them across destruction. No syntax pointers, LLVM
 * objects, tuples or semantic ownership transfer on destruction. Result values
 * remain explicit loose responsibilities in the semantic context until bound/
 * forwarded to an operation; freeing artifact is not semantic discard. */
void nl_checked_destroy(NLCheckedFragment *);
NLCheckedNodeId nl_checked_root(const NLCheckedFragment *);
size_t nl_checked_node_count(const NLCheckedFragment *);
const NLCheckedNodeView *nl_checked_node_view(const NLCheckedFragment *,
                                              NLCheckedNodeId);
const NLSource *nl_checked_source(const NLCheckedFragment *);
const NLSemanticContext *nl_checked_context(const NLCheckedFragment *);
/* Producer snapshots are separately owned exact actual entry and return
 * worlds. Validation is read-only (link with the semantic library), requires
 * the matching synchronous checked body and rejects foreign cloned worlds.
 * Neither accessor nor validation mints or consumes source authority. */
/* Validates the owned parent/child lineage, both independently checked
 * terminal calls and the common parent-derived closed-tail postcondition. */
bool nl_checked_packet_fork_valid(const NLCheckedFragment *, NLCheckedNodeId);
/* Owned two-arm original-owner retention; no custody/differential state. */
bool nl_checked_packet_retaining_join_valid(const NLCheckedFragment *,
                                            NLCheckedNodeId);
/* Also validates whole receiving and terminal release in the joined caller. */
bool nl_checked_packet_retention_release_valid(
    const NLCheckedFragment *fragment, NLCheckedNodeId match);
/* §18.1c only: revalidates original transfer, BOTH correlated policy worlds,
 * their source-checked lexical continuations and the common final closure.
 * Read-only; false also on validation OOM. No source/AST replay or authority
 * minting. The continuation index follows nl_checked_match_arm source order;
 * views are borrowed until the parent is destroyed and IDs stay
 * world-qualified. */
bool nl_checked_custody_valid(const NLCheckedFragment *, NLCheckedNodeId);
const NLCheckedFragment *
nl_checked_custody_continuation(const NLCheckedFragment *, NLCheckedNodeId,
                                size_t);
bool nl_checked_producer_valid(const NLCheckedFragment *, NLCheckedNodeId);
/* Historical source-issued whole local -> RETURN linkage. A view is borrowed
 * observation, not ownership authority. Validation combines the retained
 * immutable producer source plan, complete finite checked graph, consumed
 * local and existing original-owner entry/return certificate. false includes
 * scratch OOM in that existing bool validator; it never mutates public state.
 */
typedef struct {
    const NLCheckedFragment *body;
    const NLSemanticContext *entry, *returned;
    NLCheckedNodeId declaration, construction, consumer, return_node;
    NLSymbolId local;
    NLCheckedResult result;
} NLProducerLocalReturnView;
bool nl_checked_producer_local_return_view(const NLCheckedFragment *,
                                           NLCheckedNodeId,
                                           NLProducerLocalReturnView *);
bool nl_checked_producer_local_return_valid(
    const NLCheckedFragment *, NLCheckedNodeId,
    const NLProducerLocalReturnView *candidate);
const NLSemanticContext *nl_checked_producer_entry(const NLCheckedFragment *,
                                                   NLCheckedNodeId);
const NLSemanticContext *nl_checked_producer_return(const NLCheckedFragment *,
                                                    NLCheckedNodeId);
/* Terminal receiver actual entry, after argument evaluation, before effects. */
const NLSemanticContext *nl_checked_owner_entry(const NLCheckedFragment *,
                                                NLCheckedNodeId);
/* Borrowed immutable ancestor-prefix proof target, owned by fragment.
 * NULL unless this exact match proved changed captured closure. */
const NLSemanticContext *nl_checked_captured_post(const NLCheckedFragment *,
                                                  NLCheckedNodeId match);

/* Borrowed arm evidence in source order. Its semantic IDs belong exclusively
 * to nl_checked_context(arm), an artifact-owned hypothetical branch snapshot.
 * They never identify public-context values. The parent owns/destroys arms and
 * their contexts; source lifetime must cover both. Nested matches are outside
 * the bounded P6 slice; nested IF evidence is supported. */
const NLCheckedFragment *nl_checked_match_arm(const NLCheckedFragment *,
                                              NLCheckedNodeId match,
                                              size_t index);

/* IF arm snapshots use the same ownership/public-ID separation as match.
 * Index 0 is then, 1 is else. Nested IF evidence is recursively owned. */
const NLCheckedFragment *nl_checked_if_arm(const NLCheckedFragment *,
                                           NLCheckedNodeId conditional,
                                           size_t index);

/* Borrowed abstract iteration body. All IDs belong to its owned context;
 * header_inductive is published only after complete source transfer/closure. */
const NLCheckedFragment *nl_checked_loop_body(const NLCheckedFragment *,
                                              NLCheckedNodeId loop);
/* C178 single direct Break: verifies the source-owned checked-node → actual
 * target-qualified owned edge association. NOT an issuer/validator of
 * post-Break current, original lifetime or caller result authority. */
bool nl_checked_loop_break_provenance_valid(const NLCheckedFragment *,
                                            NLCheckedNodeId loop);

/* Borrows owned BODY evidence for historical inspection. The body retains
 * its plan source and uses the same public context as the call.
 * Namespace locals are hidden or ended after completion. Stable historical
 * IDs remain. For a current claim, use the applicable role-specific validation
 * where provided. A non-null BODY view does not itself validate a current
 * result or whole root. */
const NLCheckedFragment *nl_checked_call_body(const NLCheckedFragment *,
                                              NLCheckedNodeId call);

#endif
