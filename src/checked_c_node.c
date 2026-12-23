#include "newlang/checked_c_node.h"
#include "checked_c_current_internal.h"
#include "checked_c_five.h"
#include "checked_c_target.h"
#include "checked_c_transport_internal.h"
#include "h_origin_internal.h"
#include "newlang/copy_body.h"
#include "newlang/if_field.h"
#include "newlang/node_join.h"
#include "newlang/node_links.h"
#include "newlang/raw_storage.h"
#include "ordinary_control_internal.h"
#include "producer_status_internal.h"
#include "readonly_u8_consumer_internal.h"
#include "unchecked_ref_internal.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Backend-private representation. Semantic IDs select checked carriers, never
 * machine addresses. No source spelling, AST, final-state liveness replay,
 * runtime provenance policy, or reconstruction of semantic packages. */
#define C_BYTES 131072
#define C_LOCALS 128
#define C_STEPS 512
#define C_DEPTH 16
typedef struct {
    NLSymbolId symbol;
    NLTypeId type;
    size_t frame;
    NLPlaceId place;
    NLIncarnationId incarnation;
    NLValueFactId copy_fact, copy_fact_child[2];
    NLPlaceId copy_child[2];
    NLIncarnationId copy_inc[2];
    NLValueId copy_value[2];
    NLValueId transported;
} Local;
typedef struct {
    unsigned stage;
    size_t owner_frame, domain_frame;
    NLSymbolId owner_symbol, domain_symbol;
} HeapLifecycle;
/* Emit each CHECK-owned continuation separately up to the same predicate.
 * The offset is in private generated text, never a semantic identity. */
typedef struct {
    size_t arm, offset, predicate;
} OwnerSplit;
typedef struct {
    char *text;
    char *receiver;
    char *producer;
    char *recipient;
    size_t recipient_used, recipient_calls;
    NLTypeId custody_type;
    bool custody, custody_authorized;
    const NLCheckedNodeView *custody_active_call;
    size_t producer_used, producer_calls;
    NLTypeId live_tail;
    NLValueId returned_members[3];
    const NLCheckedFragment *producer_issuer;
    NLCheckedNodeId producer_node;
    NLCheckedResult same_live_tail; /* same producer on both sealed IF edges */
    NLSymbolId pending_live;
    size_t pending_frame;
    NLValueId pending_value;
    bool taking_live;
    size_t receiver_used, owner_calls;
    bool owner_read;
    bool scalar_issued; /* existing sealed CHECK body, no new issuer */
    bool direct_h;      /* direct physical closure, never a LiveTail producer */
    size_t direct_payload_reads;
    size_t direct_receiver_reads; /* emitted discarded refs, never authority */
    /* One genuine terminal receiver in the direct H2 arm. Borrowed source
     * call identity only; owner_evidence still proves every actual relation. */
    const NLCheckedFragment *direct_receiver_issuer;
    NLCheckedNodeId direct_receiver_call;
    bool scalar_control; /* primitive normal result, existing whole-root seal */
    NLTypeId boolean, usize;
    size_t scalar_none_expected;
    size_t scalar_readonly_calls; /* one bounded source scalar call */
    size_t ptr_ifs, ptr_roundtrips, ptr_reads; /* emitted observations only */
    /* One whole-root-authenticated local author premise.  This is an
     * emitter admission plan, never a reference/owner proof and never a new
     * issuer.  Every pointer used by C still comes from the selected runtime
     * arm; the conditional target below only checks the already sealed local
     * read event. */
    bool qualified_unchecked;
    const NLCheckedFragment *qualified_owner, *qualified_body;
    const NLUncheckedProof *qualified_recipe;
    NLCheckedLocalAssumptionView qualified_read;
    NLCheckedNodeId qualified_binding, qualified_call, qualified_condition,
        qualified_if;
    NLCheckedKind qualified_predicate;
    NLTypeId qualified_bool, qualified_usize;
    size_t qualified_calls, qualified_conditions, qualified_refs,
        qualified_projections, qualified_loads;
    /* Backend admission only: the exact already-issued local producer call
     * licensing the no-pre-read lane; never a new owner/Domain authority. */
    bool no_pre_read;
    size_t no_read_copies; /* authenticated effect-free link reads, 0 or 1 */
    /* Emission roles after a certified local LiveTail return. Borrowed only
     * during this synchronous traversal; not semantic authority. */
    size_t caller_tail_reads, receiver_tail_reads;
    const NLCheckedNodeView *caller_tail_read, *active_owner_call;
    const NLCheckedFragment *active_owner_body;
    NLCheckedNodeId active_owner_id;
    const NLCheckedFragment *no_read_issuer;
    NLCheckedNodeId no_read_call;
    const NLCheckedFragment *attach_issuer;
    const NLCheckedNodeView *initial_attach;
    size_t used, temp, steps, frames, roots;
    bool allocated;
    bool three_lexical_links;
    bool two_heap, transport, transport_fork, relay_selected;
    size_t transport_rebindings;
    bool transport_if, owner_flow;
    OwnerSplit *owner_split;
    HeapLifecycle lifecycle[2]; /* backend-only carrier validation */
    bool heap_link;
    size_t projections, reads;
    NLPlaceId link_place;
    NLIncarnationId link_incarnation;
    NLValueId link_value;
    NLValueFactId root_fact, link_fact;
    NLOccurrenceId occurrence;
    size_t allocations, destroys, releases, domains, finalized, slots, erased,
        reloans, option_bindings, link_updates;
    NLTypeId bundle;
    NLTypeId copy_type;
    size_t copy_function, copy_second_function;
    size_t copy_calls, copy_expected_calls, copy_roots, copy_expected_roots;
    const NLCheckedFragment *origin_root;
    const NLPhysicalCurrent *current; /* authenticated, synchronous borrow */
    bool current_h_closed, current_emitted;
    const NLSemanticContext *current_world;
    size_t current_post_used;
    const NLCheckedFragment *copy_issuer;
    const NLSemanticContext *copy_anchor;
    /* One main MATCH scheduled by source order; completed only after both
     * normal arms have passed the existing H carrier/cleanup checks. */
    NLCheckedNodeId copy_after_match;
    bool copy_h_closed;
    /* One unchanged main-prefix original. Its pre-state is observed only
     * through the exact sealed outer None arm's public prefix relation. */
    const NLCheckedFragment *copy_surviving_issuer;
    const NLSemanticContext *copy_surviving_anchor;
    NLCheckedNodeId copy_surviving_constructor, copy_surviving_match;
    /* Optional exact main-caller call, separate from the nested Copy issuer.
     * Admission still needs the unchanged-prefix/closed-H plan below. */
    NLCheckedNodeId copy_surviving_call;
    /* Optional startup call on that SAME main original, authenticated with
     * its post-H call by the existing Copy proofs and unchanged H prefix. */
    NLCheckedNodeId copy_prefix_call;
    /* One actual H2-only named Change of the existing main original. These
     * borrow the same authenticated H tree and Copy records, never authority.
     */
    const NLCheckedFragment *copy_conditional_issuer, *copy_conditional_inner;
    NLCheckedNodeId copy_conditional_call, copy_conditional_match,
        copy_conditional_inner_match;
    /* Borrowed admission ledger, never a semantic capability. */
    const NLCheckedFragment *pre_copy_issuer;
    NLCheckedNodeId pre_copy_constructors[2];
    NLPlaceId pre_copy_places[2];
    /* Synchronous observations of already validated source calls, never new
     * owner receipts. Kept only for this one checked-artifact traversal. */
    const NLCheckedFragment *terminal_issuer, *post_copy_issuer;
    NLCheckedNodeId terminal_node;
    NLBackingRegionId post_copy_regions[2];
    NLTypeId node, option, ptr, u8, unit;
    NLNodeCStatus status;
} Emit;
typedef struct Env {
    Local locals[C_LOCALS];
    size_t count, frame, depth, prefix;
    NLValueId scalar_prefix; /* readonly IF's authenticated original values */
    bool scalar_read_arm;    /* one closed original-H read, no owner transfer */
    NLBackingRegionId backing;
    size_t region_slot;
    NLPlaceId heap_place;
    NLIncarnationId heap_incarnation;
    NLDomainId heap_domain;
    NLSymbolId heap_symbol;
    NLScopeId stability_scope;
    NLDomainId stability_domain;
    NLPlaceId stability_place;
    const NLNodeJoinView
        *node_join; /* borrowed only during synchronous arm emit */
    size_t node_join_arm;
    /* Borrowed, source-owned nodes, valid only in this synchronous scope.
     * These normalize unit results; they do not issue ownership or authority.
     */
    const NLCheckedNodeView *unit_function_body, *unit_observation;
    const NLCheckedNodeView *scalar_observation;
    const NLCheckedNodeView *ptr_observation;
    const NLCheckedNodeView *producer_change;
    NLCheckedNodeId previous_item;
    bool relay_body, transport_arm, owner_prefix;
    const struct Env *parent;
    const NLCheckedFragment *artifact;
} Env;
typedef struct {
    NLTypeId type;
    size_t temp; /* generated carrier, not a semantic ID */
} Value;
static bool reject(Emit *e)
{
    if (e->status == NL_NODE_C_OK)
        e->status = NL_NODE_C_UNSUPPORTED;
    return false;
}

/* Preserve only a status from the same genuine producer validation. Public
 * bool validators still return false for both invalid proof and scratch OOM. */
static bool producer_status(Emit *e, NLCheckStatus status)
{
    if (status == NL_CHECK_OK)
        return true;
    if (e->status == NL_NODE_C_OK)
        e->status = status == NL_CHECK_OUT_OF_MEMORY ? NL_NODE_C_OUT_OF_MEMORY
                    : status == NL_CHECK_RESOURCE_LIMIT
                        ? NL_NODE_C_RESOURCE_LIMIT
                        : NL_NODE_C_UNSUPPORTED;
    return false;
}

static bool put(Emit *e, const char *format, ...)
{
    if (e->status != NL_NODE_C_OK)
        return false;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(e->text + e->used, C_BYTES - e->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= C_BYTES - e->used) {
        e->status = NL_NODE_C_RESOURCE_LIMIT;
        return false;
    }
    e->used += (size_t)n;
    return true;
}
static const NLCheckedNodeView *get(const Env *env, NLCheckedNodeId id)
{
    return nl_checked_node_view(env->artifact, id);
}
/* Changed-frame inheritance is world-qualified by a validated source fork.
 * Ordinary unchanged-frame inheritance retains its existing prefix contract. */
static bool inherited(const Env *env, NLSymbolId symbol, NLTypeId type)
{
    if (env->parent == NULL || symbol == 0 || symbol > env->prefix)
        return false;
    if (env->transport_arm) {
        NLSemanticBindingView parent, arm;
        return nl_semantic_binding_view(env->parent->artifact->context, symbol,
                                        &parent) &&
               nl_semantic_binding_view(env->artifact->context, symbol, &arm) &&
               parent.type == type && arm.type == type &&
               parent.value == arm.value && parent.place == arm.place;
    }
    if (env->scalar_prefix) {
        NLSemanticBindingView a, b;
        const NLSemanticContext *c = nl_checked_context(env->artifact);
        const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8),
                       boolean = nl_semantic_core_type(c, NL_TYPE_BOOL),
                       usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
        NLSemanticTypeView t;
        const bool read_carrier =
            env->scalar_read_arm &&
            (type == nl_semantic_domain_type(c) ||
             (nl_semantic_type_view(c, type, &t) && t.kind == NL_TYPE_PTR));
        /* Only map a source fork's unchanged prefix binding to its existing
         * C carrier. The whole-world seal and ordinary H read consumer still
         * authenticate the actual original/Domain/loan at the operation. */
        return (type == u8 || type == boolean || type == usize ||
                read_carrier) &&
               nl_semantic_binding_view(
                   nl_checked_context(env->parent->artifact), symbol, &a) &&
               nl_semantic_binding_view(c, symbol, &b) && a.type == type &&
               b.type == type && a.value && a.value == b.value &&
               a.value <= env->scalar_prefix && a.place == b.place;
    }
    if (env->node_join == NULL)
        return true;
    NLSemanticBindingView a, b;
    return env->node_join_arm < 2 &&
           nl_checked_context(env->artifact) ==
               env->node_join->arms[env->node_join_arm].world &&
           nl_semantic_binding_view(env->node_join->entry, symbol, &a) &&
           nl_semantic_binding_view(
               env->node_join->arms[env->node_join_arm].entry, symbol, &b) &&
           a.availability == NL_AVAILABLE && b.availability == NL_AVAILABLE &&
           a.type == type && b.type == type && a.place == b.place &&
           a.value == b.value;
}
static const Local *local(const Env *env, NLSymbolId symbol, NLTypeId type)
{
    for (size_t i = 0; i < env->count; ++i)
        if (env->locals[i].symbol == symbol && env->locals[i].type == type)
            return &env->locals[i];
    /* Public prefix mapping is authorized by the parent's checked MATCH
     * certificate, not numeric coincidence of hypothetical local IDs. */
    return inherited(env, symbol, type) ? local(env->parent, symbol, type)
                                        : NULL;
}
static const Local *root(const Env *env, NLTypeId type, NLPlaceId place,
                         NLIncarnationId incarnation)
{
    for (size_t i = 0; i < env->count; ++i)
        if (env->locals[i].type == type && env->locals[i].place == place &&
            env->locals[i].incarnation == incarnation)
            return &env->locals[i];
    if (env->parent != NULL) {
        const Local *p = root(env->parent, type, place, incarnation);
        return p != NULL && inherited(env, p->symbol, p->type) ? p : NULL;
    }
    return NULL;
}
static const Env *region(const Env *, NLBackingRegionId);
static const Env *domain_heap(const Env *, NLDomainId);
static bool add_local(Emit *e, Env *env, NLSymbolId symbol, NLTypeId type,
                      bool physical_root)
{
    if (symbol == 0 || env->count == C_LOCALS ||
        local(env, symbol, type) != NULL)
        return reject(e);
    NLSemanticBindingView binding;
    if (!nl_semantic_binding_view(nl_checked_context(env->artifact), symbol,
                                  &binding) ||
        binding.type != type)
        return reject(e);
    Local l = {.symbol = symbol, .type = type, .frame = env->frame};
    if (physical_root) {
        NLSemanticBindingView b;
        NLSemanticPlaceView p;
        if (!nl_semantic_binding_view(nl_checked_context(env->artifact), symbol,
                                      &b) ||
            b.type != type ||
            !nl_semantic_place_view(nl_checked_context(env->artifact), b.place,
                                    &p) ||
            p.type != type || p.incarnation == 0 || !p.implicit_local ||
            !p.independent_root || p.governing_domain != 0)
            return reject(e);
        l.place = b.place;
        l.incarnation = p.incarnation;
    }
    if (e->two_heap) {
        const NLSemanticContext *c = nl_checked_context(env->artifact);
        NLSemanticValueView value;
        if (!nl_semantic_value_view(c, binding.value, &value))
            return reject(e);
        const bool owner = type == nl_semantic_core_type(c, NL_TYPE_ALLOCATION);
        const bool domain = type == nl_semantic_domain_type(c);
        if (owner || domain) {
            const Env *r = owner ? region(env, value.allocation_region)
                                 : domain_heap(env, value.domain);
            if (r == NULL && domain)
                r = env; /* newly created domain before INITIALIZE */
            if (r == NULL || r->region_slot > 1)
                return reject(e);
            HeapLifecycle *h = &e->lifecycle[r->region_slot];
            size_t *frame = owner ? &h->owner_frame : &h->domain_frame;
            NLSymbolId *carrier = owner ? &h->owner_symbol : &h->domain_symbol;
            if (*carrier != 0)
                return reject(e);
            *frame = l.frame;
            *carrier = l.symbol;
        }
    }
    env->locals[env->count++] = l;
    return true;
}
static const char *ctype(const Emit *e, const Env *env, NLTypeId type)
{
    if (e->copy_type && type == e->copy_type)
        return "nl_copy_record";
    if (type == e->node)
        return "nl_node";
    if (type == e->option)
        return "nl_node_option";
    if (type == e->ptr)
        return "const nl_node *";
    if (type == e->u8)
        return "uint8_t";
    if ((e->scalar_control || e->transport_if) && type == e->boolean)
        return "uint8_t";
    if ((e->scalar_control || e->transport_if) && type == e->usize)
        return "size_t";
    if (e->qualified_unchecked && type == e->qualified_bool)
        return "uint8_t";
    if (e->qualified_unchecked && type == e->qualified_usize)
        return "size_t";
    if (e->allocated) {
        NLSemanticTypeView t;
        if (!nl_semantic_type_view(nl_checked_context(env->artifact), type, &t))
            return NULL;
        if (e->custody_type != 0 && type == e->custody_type)
            return "nl_custody";
        if (e->live_tail != 0 && type == e->live_tail)
            return "nl_live_tail";
        if (type == e->bundle)
            return "nl_backing";
        if (t.kind == NL_TYPE_ALLOCATION)
            return "nl_allocation";
        if (t.kind == NL_TYPE_STORAGE)
            return "nl_storage";
        if (t.kind == NL_TYPE_SLOT && t.target == e->node)
            return "nl_slot";
        if (type == nl_semantic_domain_type(nl_checked_context(env->artifact)))
            return "nl_domain";
        if (t.kind == NL_TYPE_REF) {
            if (e->custody_type != 0 && t.target == e->custody_type &&
                !t.is_exclusive && t.access == NL_ACCESS_WRITE)
                return "nl_custody *";
            if (t.target == e->node && !t.is_exclusive)
                return t.access == NL_ACCESS_WRITE ? "nl_node *"
                                                   : "const nl_node *";
            if (t.target == e->option && !t.is_exclusive)
                return t.access == NL_ACCESS_WRITE ? "nl_node_option *"
                                                   : "const nl_node_option *";
            if (t.target == nl_semantic_domain_type(
                                nl_checked_context(env->artifact)) &&
                t.access == NL_ACCESS_READ)
                return "const nl_domain *";
        }
    }
    return NULL;
}
static bool shape(Emit *e, const Env *env, NLTypeId type)
{
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    NLAggregateField link, payload;
    NLSemanticTypeView option, ptr, h;
    /* Registry predicate includes completed recursive-header identity and the
     * exact Option constructor metadata; names are never consulted. */
    if (!nl_semantic_recursive_local_type(c, type) ||
        !nl_semantic_type_view(c, type, &h) ||
        (e->allocated &&
         (!h.layout_known || h.size != 24 || h.alignment != 8)) ||
        !nl_semantic_aggregate_field_view(c, type, 0, &link) ||
        !nl_semantic_aggregate_field_view(c, type, 1, &payload) ||
        !nl_semantic_type_view(c, link.type, &option))
        return reject(e);
    NLTypeId pointer = 0;
    /* Resolve the exact committed pointer from constructor payload evidence.
     * A read-only type observation below avoids a name/structural guess. */
    if (!nl_semantic_recursive_link_types(c, type, &pointer) ||
        !nl_semantic_type_view(c, pointer, &ptr) ||
        option.kind != NL_TYPE_SUM || option.variant_count != 2 ||
        !option.is_copy || !option.is_discardable || ptr.kind != NL_TYPE_PTR ||
        ptr.target != type || payload.type != e->u8 ||
        (e->node != 0 && e->node != type))
        return reject(e);
    e->node = type;
    e->option = link.type;
    e->ptr = pointer;
    return true;
}
static bool field(Emit *e, const Env *env, const NLCheckedField *f,
                  NLAccessSyntax access)
{
    return f->present && f->dependency_compatible && f->nominal == e->node &&
                   f->type == e->option && f->index == 0 &&
                   f->access == access && f->parent != 0 && f->child != 0 &&
                   f->parent_incarnation != 0 && f->child_incarnation != 0 &&
                   f->parent_fact != 0 && f->child_fact != 0 &&
                   local(env, f->base, e->node) != NULL &&
                   root(env, e->node, f->parent, f->parent_incarnation) ==
                       local(env, f->base, e->node)
               ? true
               : reject(e);
}
static bool expr(Emit *, Env *, NLCheckedNodeId, Value *);

static bool transport_type(const Emit *e, const Env *env, NLTypeId type)
{
    return e->transport && e->node &&
           nl_transport_target(nl_checked_context(env->artifact), type) ==
               e->node;
}

/* One receiver for issued whole values. An already materialized parameter or
 * match binder supplies its checked result without a C temporary. Transport
 * does not touch either original's HeapLifecycle. */
static bool consume_out(Emit *e, Env *env, NLSymbolId symbol,
                        NLCheckedResult result, size_t temp)
{
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    NLSemanticBindingView binding;
    NLSemanticPlaceView place;
    const char *type = ctype(e, env, result.type);
    if (!type || !transport_type(e, env, result.type) ||
        !nl_semantic_binding_view(c, symbol, &binding) ||
        binding.value != result.value || binding.type != result.type ||
        !nl_semantic_place_view(c, binding.place, &place) ||
        place.type != result.type || !place.independent_root ||
        !place.incarnation || place.parent_aggregate || place.parent_sum ||
        !add_local(e, env, symbol, result.type, false))
        return reject(e);
    Local *receiver = &env->locals[env->count - 1];
    receiver->transported = result.value;
    receiver->place = binding.place;
    receiver->incarnation = place.incarnation;
    return !temp || put(e,
                        "%s nl_b_%zu_%zu = nl_v_%zu;\n"
                        "nl_v_%zu = (%s){0};\n",
                        type, env->frame, symbol, temp, temp, type);
}

static const char *transport_field(const Emit *e, NLTypeId type, size_t index)
{
    static const char *const live[] = {"ptr", "allocation", "domain"};
    static const char *const backing[] = {"allocation", "raw"};
    if (type == e->live_tail && index < sizeof(live) / sizeof(*live))
        return live[index];
    if (type == e->bundle && index < sizeof(backing) / sizeof(*backing))
        return backing[index];
    return NULL;
}

/* The producer package on both checked IF edges can move through fresh
 * receivers in its issuing world before and after the IF.
 * The earlier producer forwarding profile still has its own source limits. */
static bool transport_binding(Emit *e, Env *env, NLSymbolId symbol,
                              const NLCheckedNodeView *init, size_t temp)
{
    if (!init || init->result_count != 1)
        return reject(e);
    const NLCheckedResult result = init->results[0];
    const bool checked_if_transfer = env->artifact == e->producer_issuer &&
                                     result.value &&
                                     result.type == e->same_live_tail.type &&
                                     result.value == e->same_live_tail.value;
    if (!checked_if_transfer && !e->owner_flow && !env->relay_body &&
        !env->transport_arm && init->kind == NL_CHECKED_IDENTIFIER) {
        const NLCheckedNodeView *prior = get(env, env->previous_item);
        const NLCheckedNodeView *detached =
            prior && prior->kind == NL_CHECKED_BINDING &&
                    prior->symbol == init->symbol
                ? get(env, prior->initializer)
                : NULL;
        if (e->relay_selected || env->producer_change ||
            env->artifact != e->producer_issuer || init->type != e->live_tail ||
            e->transport_rebindings >= 2 || !detached ||
            (e->transport_rebindings
                 ? detached->kind != NL_CHECKED_IDENTIFIER
                 : (detached->kind != NL_CHECKED_LOAN_HEADER ||
                    !detached->loan.normal_result_forwarded)))
            return reject(e);
        ++e->transport_rebindings;
    }
    return consume_out(e, env, symbol, result, temp);
}

static bool transport_receive(Emit *e, Env *env, const NLCheckedNodeView *v,
                              Value *out)
{
    const NLCheckedNodeView *init = get(env, v->initializer);
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    NLSemanticValueView package;
    Value incoming = {0};
    if (!init || init->result_count != 1 ||
        !nl_semantic_value_view(c, init->results[0].value, &package) ||
        package.type != init->type ||
        package.field_count != v->argument_count ||
        package.carrier != NL_CARRIER_ENDED ||
        !expr(e, env, v->initializer, &incoming) || incoming.type != init->type)
        return reject(e);
    NLCheckedNodeId item = v->first_argument;
    bool seen[NL_SEMANTIC_MAX_FIELDS] = {0};
    for (size_t i = 0; i < v->argument_count; ++i) {
        const NLCheckedNodeView *r = get(env, item);
        NLAggregateField member;
        NLSemanticBindingView receiver;
        if (!r || r->kind != NL_CHECKED_RECEIVER ||
            r->field_index >= package.field_count || seen[r->field_index] ||
            !nl_semantic_aggregate_field_view(c, incoming.type, r->field_index,
                                              &member) ||
            !nl_semantic_binding_view(c, r->symbol, &receiver) ||
            receiver.value != package.fields[r->field_index] ||
            receiver.type != member.type || r->type != member.type ||
            !add_local(e, env, r->symbol, r->type, false))
            return reject(e);
        const char *field = transport_field(e, incoming.type, r->field_index);
        const char *type = ctype(e, env, r->type);
        if (!field || !type ||
            !put(e, "%s nl_b_%zu_%zu = nl_v_%zu.%s;\n(void)nl_b_%zu_%zu;\n",
                 type, env->frame, r->symbol, incoming.temp, field, env->frame,
                 r->symbol))
            return reject(e);
        seen[r->field_index] = true;
        item = r->next_argument;
    }
    out->type = e->unit;
    return item == 0 && put(e, "nl_v_%zu = (%s){0};\n", incoming.temp,
                            ctype(e, env, incoming.type));
}

/* Producer and relay use the same checked body result. The checked Return
 * node is a terminator; a normal result comes from the actual block tail. */
static bool transport_result(Emit *e, Env *env, NLCheckedResult result,
                             Value *out)
{
    const NLCheckedNodeView *body = get(env, nl_checked_root(env->artifact));
    if (!body || body->kind != NL_CHECKED_BLOCK)
        return reject(e);
    NLCheckedNodeId item = body->first_item, operand = body->tail;
    for (size_t i = 0; i < body->item_count; ++i) {
        const NLCheckedNodeView *n = get(env, item);
        if (!n)
            return reject(e);
        if (n->kind == NL_CHECKED_RETURN) {
            if (i + 1 != body->item_count || !body->terminates ||
                !n->terminates || body->tail ||
                n->returned.type != result.type ||
                n->returned.value != result.value)
                return reject(e);
            operand = n->initializer;
        } else {
            Value ignored = {0};
            if (!expr(e, env, item, &ignored) || ignored.type != e->unit)
                return reject(e);
        }
        item = n->next_item;
    }
    const NLCheckedNodeView *value = get(env, operand);
    if (item || !value || value->result_count != 1 ||
        value->results[0].type != result.type ||
        value->results[0].value != result.value ||
        !expr(e, env, operand, out) || out->type != result.type)
        return reject(e);
    return true;
}

static bool transport_relay(Emit *e, Env *env, NLCheckedNodeId id,
                            const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedFragment *body = nl_checked_call_body(env->artifact, id);
    const NLSymbolId formal = nl_h_custody_exact_formals(env->artifact, id);
    const NLCheckedNodeView *actual = get(env, v->first_argument);
    Value incoming = {0};
    if (e->transport_rebindings || !body || !formal || v->argument_count != 1 ||
        !actual || actual->kind != NL_CHECKED_IDENTIFIER ||
        actual->next_argument || actual->result_count != 1 ||
        actual->results[0].type != v->type ||
        actual->results[0].value != v->results[0].value ||
        !expr(e, env, v->first_argument, &incoming) || incoming.type != v->type)
        return reject(e);
    e->relay_selected = true;
    Env callee = {.artifact = body,
                  .frame = ++e->frames,
                  .depth = env->depth + 1,
                  .relay_body = true};
    const char *type = ctype(e, env, v->type);
    const size_t result = ++e->temp;
    Value returned = {0};
    if (!type || !put(e, "%s nl_v_%zu;\n{\n", type, result) ||
        !consume_out(e, &callee, formal, actual->results[0], incoming.temp) ||
        !transport_result(e, &callee, v->results[0], &returned) ||
        !put(e, "nl_v_%zu = nl_v_%zu;\n}\n", result, returned.temp))
        return reject(e);
    *out = (Value){.type = v->type, .temp = result};
    return true;
}

static bool allocated_body(Emit *, Env *, NLCheckedNodeId, Value *);
static bool owner_body(Emit *, Env *, NLCheckedNodeId, Value *);

static bool owner_if(Emit *e, Env *env, const NLCheckedNodeView *v,
                     NLOwnerReplay replay, Value *out)
{
    OwnerSplit *split = e->owner_split;
    Value condition = {0};
    if (!split || split->predicate || split->arm != replay.arm ||
        v->kind != NL_CHECKED_IF || !expr(e, env, v->initializer, &condition) ||
        condition.type != e->boolean || !condition.temp)
        return reject(e);
    split->offset = e->used;
    split->predicate = condition.temp;
    return owner_body(e, env, replay.body, out);
}

/* Same source-issued body/formal custody as the one-package relay. The
 * callee shares the caller's Open allocation case; its formals do not share
 * the caller's lexical scope. Generated local names distinguish frames. */
static bool owner_call_body(Emit *e, Env *env, NLCheckedNodeId id,
                            const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedFragment *body = nl_checked_call_body(env->artifact, id);
    const NLSymbolId formal = nl_h_custody_exact_formals(env->artifact, id);
    if (!e->owner_split || e->owner_split->predicate || !body || !formal ||
        body->context != env->artifact->context || v->type != e->bundle ||
        v->result_count != 1 || v->results[0].type != v->type ||
        !v->results[0].value)
        return reject(e);
    const NLCheckedNodeId root = nl_checked_root(body);
    const NLCheckedNodeView *completion = nl_checked_node_view(body, root);
    if (!completion)
        return reject(e);
    const NLCheckedResult result =
        completion->terminates ? completion->returned : completion->results[0];
    if (result.type != v->type || result.value != v->results[0].value)
        return reject(e);

    Env callee = {.artifact = body,
                  .parent = env,
                  .frame = ++e->frames,
                  .depth = env->depth + 1,
                  .owner_prefix = true};
    NLCheckedNodeId item = v->first_argument;
    for (size_t i = 0; i < v->argument_count; ++i) {
        const NLCheckedNodeView *actual = get(env, item);
        Value incoming = {0};
        NLSemanticBindingView binding;
        if (!actual || actual->result_count != 1 ||
            !expr(e, env, item, &incoming) || !incoming.temp ||
            !nl_semantic_binding_view(body->context, formal + i, &binding) ||
            binding.type != incoming.type ||
            binding.value != actual->results[0].value)
            return reject(e);
        if (incoming.type == e->bundle) {
            if (!consume_out(e, &callee, formal + i, actual->results[0],
                             incoming.temp))
                return false;
        } else {
            const char *type = ctype(e, &callee, incoming.type);
            if (!type ||
                !add_local(e, &callee, formal + i, incoming.type, false) ||
                !put(e, "%s nl_b_%zu_%zu = nl_v_%zu;\n(void)nl_b_%zu_%zu;\n",
                     type, callee.frame, formal + i, incoming.temp,
                     callee.frame, formal + i))
                return reject(e);
        }
        item = actual->next_argument;
    }
    return item == 0 && owner_body(e, &callee, root, out) &&
           e->owner_split->predicate && out->type == v->type && out->temp;
}

static bool same_live_tail_edges(const Env *env, NLCheckedNodeId id,
                                 const NLCheckedNodeView *choice,
                                 NLCheckedResult producer)
{
    if (!producer.value || !choice || choice->kind != NL_CHECKED_IF ||
        choice->terminates || choice->item_count != 2 ||
        choice->type != producer.type || choice->normal_arms != 2 ||
        choice->result_count != 1 || choice->results[0].type != producer.type ||
        choice->results[0].value != producer.value)
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_if_arm(env->artifact, id, i);
        if (!arm || !nl_h_custody_normal_if_edge(env->artifact, id, i, arm,
                                                 arm->context, producer))
            return false;
    }
    return true;
}

static bool transport_same_if(Emit *e, Env *env, NLCheckedNodeId id, Value *out)
{
    const NLCheckedNodeView *choice = get(env, id);
    const NLCheckedResult result = e->same_live_tail;
    Value condition = {0};
    if (env->artifact != e->producer_issuer ||
        !same_live_tail_edges(env, id, choice, result) ||
        !choice->initializer || choice->initializer >= id ||
        !expr(e, env, choice->initializer, &condition) ||
        condition.type != e->boolean || !condition.temp)
        return reject(e);
    const size_t slot = ++e->temp;
    if (!put(e, "nl_live_tail nl_v_%zu;\nif (nl_v_%zu) {\n", slot,
             condition.temp))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_if_arm(env->artifact, id, i);
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        const NLCheckedNodeView *body =
            nl_checked_node_view(arm, root->initializer);
        if (!body || body->result_count != 1 ||
            body->results[0].value != result.value)
            return reject(e);
        Env branch = {.artifact = arm,
                      .frame = ++e->frames,
                      .depth = env->depth + 1,
                      .prefix = env->artifact->context->binding_count,
                      .parent = env,
                      .transport_arm = true};
        Value selected = {0};
        if (!allocated_body(e, &branch, root->initializer, &selected) ||
            selected.type != result.type || !selected.temp ||
            !put(e, "nl_v_%zu = nl_v_%zu;\n", slot, selected.temp) ||
            !put(e, i == 0 ? "} else {\n" : "}\n"))
            return reject(e);
    }
    *out = (Value){.type = result.type, .temp = slot};
    return true;
}

static bool same_reference(NLReferenceFacts, NLReferenceFacts);
static bool copy_post_world(Emit *, const Env *);
/* A function's final literal unit result has no runtime effect. This only
 * classifies the spelling: block still emits every preceding operation, and
 * the owning consumer must independently check all completion obligations. */
static bool final_unit_return(const NLCheckedFragment *body, NLCheckedNodeId id,
                              NLTypeId unit)
{
    const NLCheckedNodeView *block = nl_checked_node_view(body, id);
    if (!block || block->kind != NL_CHECKED_BLOCK || !block->terminates ||
        block->type != 0 || block->returned.type != unit ||
        block->result_count != 0 || block->tail || !block->item_count ||
        block->item_count > nl_checked_node_count(body))
        return false;
    NLCheckedNodeId item = block->first_item;
    for (size_t i = 0; i < block->item_count; ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(body, item);
        if (!n)
            return false;
        if (i + 1 == block->item_count) {
            const NLCheckedNodeView *value =
                nl_checked_node_view(body, n->initializer);
            return n->kind == NL_CHECKED_RETURN && n->terminates &&
                   !n->next_item && n->returned.type == unit &&
                   n->result_count == 0 && value &&
                   value->kind == NL_CHECKED_UNIT && value->type == unit &&
                   value->result_count == 0 && !value->terminates;
        }
        if (n->terminates)
            return false;
        item = n->next_item;
    }
    return false;
}
/* Typed results borrow the existing sealed CHECK graph. They do not carry a
 * root, owner or source authority: only a dependency-free primitive package
 * can become a C scalar in the parent scope. */
static bool scalar_result_type(const Emit *e, NLTypeId type)
{
    return type == e->u8 || (e->scalar_control && type == e->boolean);
}
static bool match_result_shape(const Emit *e, const NLCheckedFragment *f,
                               const NLCheckedNodeView *v)
{
    if (!v || v->terminates)
        return false;
    if (v->type == e->unit)
        return v->result_count == 0;
    NLSemanticValueView value;
    return e->scalar_issued && e->allocated && e->two_heap &&
           (!e->current || physical_current_heap_result(e->current, f, v)) &&
           !e->custody && scalar_result_type(e, v->type) &&
           v->result_count == 1 && v->results[0].type == v->type &&
           nl_semantic_value_view(nl_checked_context(f), v->results[0].value,
                                  &value) &&
           value.type == v->type && value.dependencies == NL_DEPENDENCY_FREE &&
           !value.value_dependency_count && !value.reference_count &&
           !value.reference.place && !value.reference.scope &&
           !value.reference.occurrence_dependency && !value.owner_place &&
           !value.domain && !value.slot_place && !value.allocation_region &&
           !value.occupancy.region && !value.aggregate_owner &&
           !value.field_count && !value.variant && !value.sum_payload &&
           !value.sum_owner;
}
static bool match_arm_body(const Emit *e, const NLCheckedFragment *f,
                           const NLCheckedNodeView *arm, NLCheckedNodeId body)
{
    const NLCheckedNodeView *b = nl_checked_node_view(f, body);
    return arm && arm->kind == NL_CHECKED_MATCH_ARM &&
           match_result_shape(e, f, arm) && b && !b->terminates &&
           b->kind == NL_CHECKED_BLOCK && b->type == arm->type &&
           b->result_count == 1 && arm->result_count == 1 &&
           b->results[0].type == arm->results[0].type &&
           b->results[0].value == arm->results[0].value;
}

/* Borrow the completed source graph and its existing target-qualified exit.
 * This classifier grants no normal result and never replays a cleanup. */
static bool allocated_unit_return_arm(const Emit *e, const NLCheckedFragment *f,
                                      const NLCheckedNodeView *arm)
{
    const NLCheckedFragment *main_body =
        nl_checked_call_body(e->origin_root, nl_checked_root(e->origin_root));
    return main_body && main_body->function_target && arm &&
           arm->kind == NL_CHECKED_MATCH_ARM && arm->variant == 1 &&
           arm->terminates && !arm->type && !arm->result_count &&
           !arm->normal_frame_unchanged && arm->returned.type == e->unit &&
           !arm->returned.value && final_unit_return(f, arm->tail, e->unit) &&
           nl_control_exits_count(f->exits) == 1 &&
           nl_control_exits_only_return(f->exits, main_body->function_target) &&
           nl_control_function_boundary(f->exits, main_body->function_target,
                                        e->unit, 0, 0) == NL_CHECK_OK;
}
static bool match_store_result(Emit *e, const NLCheckedFragment *f,
                               const NLCheckedNodeView *arm,
                               NLCheckedNodeId body, Value result,
                               size_t destination)
{
    if (!destination)
        return arm->type == e->unit;
    if (!match_arm_body(e, f, arm, body) || result.type != arm->type ||
        !result.temp)
        return reject(e);
    return put(e, "nl_v_%zu = nl_v_%zu;\n", destination, result.temp);
}
#include "checked_c_copy_if_internal.h"
static bool selected_reference(const Env *, const NLCheckedNodeView *,
                               NLSemanticValueView *);
static const NLCheckedNodeView *scalar_observation(const Emit *, const Env *,
                                                   NLCheckedNodeId);
static const Env *domain_heap(const Env *, NLDomainId);
static bool qualified_ptr_if(Emit *, Env *, NLCheckedNodeId,
                             const NLCheckedNodeView *, Value *);
#include "checked_c_ptr_if_internal.h"
#include "checked_c_qualified_internal.h"
static bool block(Emit *, Env *, NLCheckedNodeId, Value *);
#include "checked_c_scalar_control_internal.h"

static size_t expected_owner_calls(const Emit *);
#include "checked_c_copy_internal.h"
/* Uses the Copy carrier helpers above. */
#include "checked_c_copy_field_if_internal.h"
#include "checked_c_current_emit_internal.h"
static bool producer_call(Emit *, Env *, NLCheckedNodeId,
                          const NLCheckedNodeView *, Value *);
static bool transport_producer(Emit *, Env *, NLCheckedNodeId,
                               const NLCheckedNodeView *, Value *);
static bool transport_constructor(Emit *, Env *, const NLCheckedNodeView *,
                                  Value *);
static bool transport_detach(Emit *, Env *, const NLCheckedNodeView *, Value *);
static bool live_destructure(Emit *, Env *, const NLCheckedNodeView *, Value *);
static bool live_binding(Emit *, Env *, const NLCheckedNodeView *, Value);
static bool owner_call(Emit *, Env *, NLCheckedNodeId,
                       const NLCheckedNodeView *, Value *);
static bool allocated_match(Emit *, Env *, NLCheckedNodeId,
                            const NLCheckedNodeView *, Value *);
static bool allocated_expr(Emit *, Env *, const NLCheckedNodeView *, Value *);
static bool heap_link_expr(Emit *, Env *, const NLCheckedNodeView *, Value *);
static bool custody_expr(Emit *, Env *, NLCheckedNodeId,
                         const NLCheckedNodeView *, Value *);
static bool custody_match(Emit *, Env *, NLCheckedNodeId,
                          const NLCheckedNodeView *, Value *);
static bool same_reference(NLReferenceFacts a, NLReferenceFacts b)
{
    return a.place == b.place && a.incarnation == b.incarnation &&
           a.scope == b.scope && a.provenance == b.provenance &&
           a.readable == b.readable && a.writable == b.writable &&
           a.occurrence_dependency == b.occurrence_dependency;
}
static bool terminal_role_lane(const Emit *e)
{
    return (e->copy_type || e->scalar_issued ||
            (e->current && e->current->post_count)) &&
           e->live_tail && e->no_pre_read && !e->custody;
}
static size_t expected_owner_calls(const Emit *e)
{
    return e->direct_h ? (e->direct_receiver_issuer ? 1u : 0u) : 1u;
}

/* Only the body borrowed after owner_evidence authenticated this exact
 * source-issued call. This selects emission reuse, not a new owner proof. */
static bool direct_receiver_body(const Emit *e, const Env *env)
{
    return e->two_heap && e->direct_h && !e->live_tail && !e->custody &&
           !e->current && !e->producer_calls && e->owner_calls == 1 &&
           e->active_owner_call &&
           e->active_owner_id == e->direct_receiver_call &&
           e->active_owner_call ==
               nl_checked_node_view(e->direct_receiver_issuer,
                                    e->direct_receiver_call) &&
           e->active_owner_body == env->artifact &&
           nl_checked_call_body(e->direct_receiver_issuer,
                                e->direct_receiver_call) == env->artifact;
}

/* The same source-issued producer original licenses the optional caller read
 * and its later terminal. No count supplies a missing owner relationship. */
static bool terminal_sequence(Emit *e, const Env *env,
                              const NLCheckedNodeView *call)
{
    const NLCheckedFragment *f = env->artifact;
    const NLCheckedNodeView *producer = get(env, e->producer_node);
    if (!terminal_role_lane(e) || e->producer_issuer != f ||
        e->no_read_issuer != f || e->no_read_call != e->producer_node ||
        e->producer_calls != 1 || e->pending_live || e->owner_calls ||
        e->active_owner_call || e->active_owner_body ||
        e->receiver_tail_reads || e->caller_tail_reads > 1 || !producer ||
        !producer_status(e, nl_producer_validate(f, e->producer_node, true)) ||
        !producer->producer.return_proved ||
        producer->span.end_byte > call->span.start_byte ||
        producer->producer.root != call->owner_call.root ||
        producer->producer.incarnation != call->owner_call.incarnation ||
        producer->producer.domain != call->owner_call.domain ||
        memcmp(&producer->producer.range, &call->owner_call.range,
               sizeof(call->owner_call.range)) ||
        e->reloans != e->projections + e->reads - e->no_read_copies +
                          e->caller_tail_reads)
        return false;
    if (!e->caller_tail_reads)
        return e->caller_tail_read == NULL;
    const NLCheckedNodeView *read = e->caller_tail_read;
    bool owned = false;
    for (size_t id = 1; id <= nl_checked_node_count(f); ++id)
        owned |= nl_checked_node_view(f, id) == read;
    return owned && read->kind == NL_CHECKED_REF_FROM_PTR &&
           !read->reference_result.writable &&
           producer->span.end_byte < read->span.start_byte &&
           read->span.end_byte < call->span.start_byte &&
           read->lifetime_place == call->owner_call.root &&
           read->lifetime_incarnation == call->owner_call.incarnation &&
           read->lifetime_domain == call->owner_call.domain;
}

/* Classify an actually traversed read, while retaining every ordinary
 * ref_from_ptr provenance/scope/target/operand check below. */
static bool terminal_read_role(const Emit *e, const Env *env,
                               const NLCheckedNodeView *read, const Env *target)
{
    const NLCheckedNodeView *origin =
        e->owner_calls ? e->active_owner_call : get(env, e->producer_node);
    if (!origin || !target || read->reference_result.writable ||
        target->region_slot != 1 || e->producer_calls != 1 || e->pending_live ||
        e->link_updates != 2 || e->projections != 2 + e->no_read_copies ||
        e->reads != e->no_read_copies || e->caller_tail_reads > 1 ||
        target->heap_place != read->lifetime_place ||
        target->heap_incarnation != read->lifetime_incarnation ||
        target->heap_domain != read->lifetime_domain ||
        env->stability_domain != target->heap_domain ||
        e->lifecycle[1].stage != 4)
        return false;
    if (!e->owner_calls)
        return env->artifact == e->producer_issuer && !e->active_owner_body &&
               !e->active_owner_call && !e->caller_tail_reads &&
               !e->caller_tail_read && !e->receiver_tail_reads &&
               origin->producer.root == target->heap_place &&
               origin->producer.incarnation == target->heap_incarnation &&
               origin->producer.domain == target->heap_domain &&
               origin->span.end_byte < read->span.start_byte &&
               e->reloans == e->projections + e->reads - e->no_read_copies;
    return e->owner_calls == 1 && e->owner_read && !e->receiver_tail_reads &&
           env->artifact == e->active_owner_body &&
           nl_checked_node_view(e->producer_issuer, e->active_owner_id) ==
               origin &&
           nl_checked_call_body(e->producer_issuer, e->active_owner_id) ==
               env->artifact &&
           origin->owner_call.root == target->heap_place &&
           origin->owner_call.incarnation == target->heap_incarnation &&
           origin->owner_call.domain == target->heap_domain &&
           e->reloans == e->projections + e->reads - e->no_read_copies +
                             e->caller_tail_reads;
}

static bool selected_reference(const Env *env, const NLCheckedNodeView *arg,
                               NLSemanticValueView *value)
{
    NLSemanticBindingView b;
    NLSemanticValueView original;
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    return arg != NULL && arg->kind == NL_CHECKED_IDENTIFIER &&
           arg->value_use == NL_VALUE_COPIED && arg->result_count == 1 &&
           local(env, arg->symbol, arg->type) != NULL &&
           nl_semantic_binding_view(c, arg->symbol, &b) &&
           b.type == arg->type &&
           nl_semantic_value_view(c, b.value, &original) &&
           nl_semantic_value_view(c, arg->results[0].value, value) &&
           original.type == arg->type && value->type == arg->type &&
           original.dependencies == NL_DEPENDENCY_FREE &&
           value->dependencies == NL_DEPENDENCY_FREE &&
           original.value_dependency_count == 0 &&
           value->value_dependency_count == 0 &&
           original.reference_count == 0 && value->reference_count == 0 &&
           same_reference(original.reference, value->reference);
}
/* One direct initial link to the already constructed lexical original.
 * The checked loan establishes the pointer; the existing Local establishes
 * its physical C carrier. Copy bits or final-context liveness grant nothing.
 * No alias-chain search, heap path or hypothetical arm is admitted here. */
static bool initial_some(Emit *e, const Env *env, const NLCheckedNodeView *some)
{
    if (e->allocated || e->two_heap || e->custody || env->parent != NULL ||
        e->roots != 1 || some->result_count != 1)
        return reject(e);
    const NLCheckedNodeView *arg = get(env, some->initializer);
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    NLSemanticValueView value, sum, payload;
    if (arg == NULL || arg->type != e->ptr ||
        !selected_reference(env, arg, &value) || !arg->has_reference_result ||
        !same_reference(arg->reference_result, value.reference) ||
        value.reference.scope != 0 ||
        value.reference.provenance != NL_PROVENANCE_VALID ||
        !value.reference.readable ||
        value.reference.occurrence_dependency != 0 ||
        !nl_semantic_value_view(c, some->results[0].value, &sum) ||
        sum.type != e->option || sum.variant != 2 ||
        !nl_semantic_value_view(c, sum.sum_payload, &payload) ||
        payload.type != e->ptr || payload.reference_count != 0 ||
        payload.dependencies != NL_DEPENDENCY_FREE ||
        payload.value_dependency_count != 0 ||
        !same_reference(payload.reference, value.reference))
        return reject(e);
    const Local *peer =
        root(env, e->node, value.reference.place, value.reference.incarnation);
    const Local *pointer = local(env, arg->symbol, e->ptr);
    if (peer == NULL || pointer == NULL || peer->frame != env->frame ||
        pointer->frame != env->frame)
        return reject(e);
    const NLCheckedNodeView *producer = NULL;
    for (size_t i = 1; i <= nl_checked_node_count(env->artifact); ++i) {
        const NLCheckedNodeView *v = get(env, i);
        if (v->kind != NL_CHECKED_BINDING || v->symbol != arg->symbol)
            continue;
        if (producer != NULL)
            return reject(e);
        producer = get(env, v->initializer);
        if (producer == NULL)
            return reject(e);
    }
    const NLCheckedNodeView *body =
        producer == NULL ? NULL : get(env, producer->initializer);
    const NLCheckedNodeView *tail = body == NULL ? NULL : get(env, body->tail);
    if (producer == NULL || producer->kind != NL_CHECKED_LOAN_HEADER ||
        producer->type != e->ptr || !producer->loan.implicit_local ||
        producer->loan.from_ptr || producer->loan.access != NL_ACCESS_READ ||
        !producer->loan.body_nonescape_proved ||
        !producer->loan.normal_result_forwarded ||
        producer->loan.source != peer->symbol ||
        producer->loan.place != peer->place ||
        producer->loan.incarnation != peer->incarnation || tail == NULL ||
        tail->kind != NL_CHECKED_PTR_FROM_REF || !tail->has_reference_result ||
        !same_reference(tail->reference_result, value.reference))
        return reject(e);
    /* This exact producer already passed loan() before its pointer Local was
     * registered. Reuse its emitted runtime pointer, never synthesize one. */
    return true;
}
static bool block(Emit *e, Env *env, NLCheckedNodeId id, Value *out)
{
    const NLCheckedNodeView *v = get(env, id);
    const NLCheckedNodeView *arm = get(env, nl_checked_root(env->artifact));
    const bool scalar_arm = v && scalar_result_type(e, v->type) &&
                            env->parent && arm &&
                            (arm->tail ? arm->tail : arm->initializer) == id &&
                            (match_arm_body(e, env->artifact, arm, id) ||
                             scalar_if_body(e, env->artifact, arm, id));
    const bool unit_return = v && v == env->unit_function_body &&
                             final_unit_return(env->artifact, id, e->unit);
    if (v == NULL || v->kind != NL_CHECKED_BLOCK ||
        (!unit_return && !scalar_arm &&
         (v->terminates || v->type != e->unit)) ||
        v->result_count != (scalar_arm ? 1u : 0u) || env->depth >= C_DEPTH)
        return reject(e);
    NLCheckedNodeId item = v->first_item;
    bool custody_suffix = false;
    env->previous_item = 0;
    ++env->depth;
    for (size_t i = 0; i < v->item_count; ++i) {
        const NLCheckedNodeView *n = get(env, item);
        Value ignored = {0};
        if (unit_return && i + 1 == v->item_count) {
            /* The final literal result was classified above. Every earlier
             * operation was emitted; completion checks remain with callers. */
            --env->depth;
            return expr(e, env, n->initializer, out);
        }
        if (n == NULL || !expr(e, env, item, &ignored))
            return reject(e);
        if (ignored.temp != 0 && !put(e, "(void)nl_v_%zu;\n", ignored.temp))
            return false;
        custody_suffix = !e->transport && n->kind == NL_CHECKED_STATEMENT &&
                         nl_checked_custody_continuation(
                             env->artifact, n->initializer, 0) != NULL;
        env->previous_item = item;
        item = n->next_item;
    }
    --env->depth;
    if (v->tail == 0 && item == 0 &&
        ((e->transport && v->type == e->unit && !v->result_count) ||
         (e->custody && custody_suffix))) {
        *out = (Value){.type = e->unit};
        return true;
    }
    return item == 0 && expr(e, env, v->tail, out);
}
static bool loan(Emit *e, Env *env, const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedLoanPlan *l = &v->loan;
    const NLCheckedNodeView *body = get(env, v->initializer);
    const NLCheckedNodeView *tail = body == NULL ? NULL : get(env, body->tail);
    const bool write = l->access == NL_ACCESS_WRITE;
    if (!l->implicit_local || !l->body_nonescape_proved ||
        !l->normal_result_forwarded || !l->prevent_lifetime_end ||
        l->is_exclusive || l->scope == 0 || l->ref_symbol == 0 ||
        l->place == 0 || l->incarnation == 0 || body == NULL ||
        body->kind != NL_CHECKED_BLOCK || body->item_count != 0 ||
        body->terminates || tail == NULL || body->type != v->type ||
        body->result_count != v->result_count || tail->type != v->type ||
        tail->result_count != v->result_count ||
        (l->access != NL_ACCESS_READ && !write))
        return reject(e);
    const Local *src =
        local(env, l->source, write || !l->from_ptr ? e->node : e->ptr);
    if (src == NULL)
        return reject(e);
    NLSemanticBindingView binder;
    NLSemanticTypeView ref_type;
    if (!nl_semantic_binding_view(nl_checked_context(env->artifact),
                                  l->ref_symbol, &binder) ||
        !nl_semantic_type_view(nl_checked_context(env->artifact), binder.type,
                               &ref_type) ||
        ref_type.kind != NL_TYPE_REF || ref_type.is_exclusive ||
        ref_type.access != l->access ||
        ref_type.target != (write ? e->option : e->node))
        return reject(e);
    if (l->from_ptr) {
        NLSemanticBindingView binding;
        NLSemanticValueView pointer;
        if (!nl_semantic_binding_view(nl_checked_context(env->artifact),
                                      l->source, &binding) ||
            !nl_semantic_value_view(nl_checked_context(env->artifact),
                                    binding.value, &pointer) ||
            pointer.type != e->ptr || pointer.reference_count != 0 ||
            pointer.dependencies != NL_DEPENDENCY_FREE ||
            pointer.reference.provenance != NL_PROVENANCE_VALID ||
            !pointer.reference.readable ||
            pointer.reference.place != l->place ||
            pointer.reference.incarnation != l->incarnation)
            return reject(e);
    }
    const size_t reference = ++e->temp;
    if (write) {
        if (l->from_ptr || !field(e, env, &v->field, NL_ACCESS_WRITE) ||
            l->place != v->field.child ||
            l->incarnation != v->field.child_incarnation ||
            tail->kind != NL_CHECKED_REPLACE || tail->type != e->option ||
            tail->result_count != 1 || tail->argument_count != 2 ||
            !field(e, env, &tail->field, NL_ACCESS_WRITE) ||
            tail->field.base != l->source ||
            tail->field.parent != v->field.parent ||
            tail->field.parent_incarnation != v->field.parent_incarnation ||
            tail->field.child != v->field.child ||
            tail->field.child_incarnation != l->incarnation ||
            tail->field.old_value != tail->results[0].value ||
            tail->field.new_value == 0 || tail->field.parent_post_fact == 0 ||
            tail->field.child_post_fact == 0 ||
            tail->field.parent_fact == tail->field.parent_post_fact ||
            tail->field.child_fact == tail->field.child_post_fact)
            return reject(e);
        const NLCheckedNodeView *ref = get(env, tail->first_argument);
        NLSemanticTypeView rt;
        if (ref == NULL || ref->kind != NL_CHECKED_IDENTIFIER ||
            ref->symbol != l->ref_symbol ||
            !nl_semantic_type_view(nl_checked_context(env->artifact), ref->type,
                                   &rt) ||
            rt.kind != NL_TYPE_REF || rt.target != e->option ||
            rt.is_exclusive || rt.access != NL_ACCESS_WRITE)
            return reject(e);
        if (e->allocated) {
            const NLCheckedNodeView *replacement = get(env, ref->next_argument);
            if (e->link_updates >= 2 || e->destroys != 0 ||
                replacement == NULL ||
                replacement->kind != NL_CHECKED_SUM_CONSTRUCTOR ||
                replacement->variant != (e->link_updates == 0 ? 2u : 1u) ||
                (e->link_updates == 1 && e->reloans != 1))
                return reject(e);
            ++e->link_updates;
        }
        Value replacement = {0};
        if (!expr(e, env, ref->next_argument, &replacement) ||
            replacement.type != e->option)
            return reject(e);
        out->type = e->option;
        return put(e,
                   "{ nl_node_option *nl_ref_%zu = &nl_b_%zu_%zu.f0;\n"
                   "const nl_node_option nl_old_%zu = *nl_ref_%zu;\n"
                   "*nl_ref_%zu = nl_v_%zu;\n"
                   "NL_NODE_REPLACE(&nl_b_%zu_%zu, &nl_old_%zu);\n"
                   "nl_v_%zu = nl_old_%zu; }\n",
                   reference, src->frame, src->symbol, reference, reference,
                   reference, replacement.temp, src->frame, src->symbol,
                   reference, out->temp, reference);
    }
    if (v->field.present ||
        root(env, e->node, l->place, l->incarnation) == NULL)
        return reject(e);
    if (!l->from_ptr &&
        (src->place != l->place || src->incarnation != l->incarnation))
        return reject(e);
    if (tail->kind == NL_CHECKED_UNIT) {
        if (!l->from_ptr || v->type != e->unit || v->result_count != 0)
            return reject(e);
        out->type = e->unit;
        return put(e,
                   "{ const nl_node *nl_ref_%zu = nl_b_%zu_%zu;\n"
                   "NL_NODE_RELOAN(nl_ref_%zu); (void)nl_ref_%zu; }\n",
                   reference, src->frame, src->symbol, reference, reference);
    }
    if (l->from_ptr || tail->kind != NL_CHECKED_PTR_FROM_REF ||
        tail->type != e->ptr || tail->argument_count != 1 ||
        tail->result_count != 1 || !tail->has_reference_result ||
        tail->reference_result.scope != 0 ||
        tail->reference_result.provenance != NL_PROVENANCE_VALID ||
        !tail->reference_result.readable ||
        tail->reference_result.place != l->place ||
        tail->reference_result.incarnation != l->incarnation)
        return reject(e);
    const NLCheckedNodeView *ref = get(env, tail->first_argument);
    NLSemanticTypeView rt;
    if (ref == NULL || ref->kind != NL_CHECKED_IDENTIFIER ||
        ref->symbol != l->ref_symbol ||
        !nl_semantic_type_view(nl_checked_context(env->artifact), ref->type,
                               &rt) ||
        rt.kind != NL_TYPE_REF || rt.target != e->node || rt.is_exclusive ||
        rt.access != NL_ACCESS_READ)
        return reject(e);
    out->type = e->ptr;
    return put(e,
               "{ const nl_node *nl_ref_%zu = &nl_b_%zu_%zu;\n"
               "nl_v_%zu = nl_ref_%zu; }\n",
               reference, src->frame, src->symbol, out->temp, reference);
}
/* One proof-consumer lane, not a new issuer or a normal-frame boolean bypass.
 * The semantic snapshots authorize identity; actual constructed Local records
 * authorize physical C carriers. Either missing edge fails before C publish. */
static bool join_carriers(Emit *e, const Env *env, const NLNodeJoinView *proof)
{
    if (e->allocated || e->two_heap || e->custody || env->parent != NULL ||
        e->roots != 2)
        return reject(e);
    const Local *originals[2] = {NULL, NULL};
    for (size_t i = 0; i < 2; ++i) {
        NLSemanticPlaceView r, post;
        if (!nl_semantic_place_view(proof->entry, proof->originals[i], &r) ||
            !nl_semantic_place_view(proof->post, proof->originals[i], &post) ||
            !r.live || !post.live || r.type != e->node || post.type != r.type ||
            r.incarnation != post.incarnation || !r.implicit_local ||
            !r.independent_root || r.governing_domain != 0 ||
            post.governing_domain != 0 || r.placement.region != 0 ||
            post.placement.region != 0 || r.fixed_field_count != 2 ||
            post.fixed_field_count != 2 ||
            r.fixed_fields[0] != post.fixed_fields[0] ||
            r.fixed_fields[1] != post.fixed_fields[1])
            return reject(e);
        const Local *l = root(env, e->node, proof->originals[i], r.incarnation);
        NLSemanticBindingView b;
        if (l == NULL || l->frame != env->frame ||
            !nl_semantic_binding_view(proof->entry, l->symbol, &b) ||
            b.availability != NL_AVAILABLE || b.type != e->node ||
            b.place != proof->originals[i] ||
            local(env, l->symbol, e->node) != l)
            return reject(e);
        originals[i] = l;
        for (size_t k = 0; k < 2; ++k) {
            NLSemanticPlaceView arm_root;
            NLSemanticBindingView arm_binding;
            if (!nl_semantic_place_view(proof->arms[k].entry,
                                        proof->originals[i], &arm_root) ||
                !nl_semantic_binding_view(proof->arms[k].entry, l->symbol,
                                          &arm_binding) ||
                arm_root.incarnation != l->incarnation ||
                arm_root.type != l->type ||
                arm_root.fixed_fields[0] != r.fixed_fields[0] ||
                arm_root.fixed_fields[1] != r.fixed_fields[1] ||
                arm_binding.place != l->place || arm_binding.type != l->type ||
                arm_binding.value != b.value)
                return reject(e);
        }
    }
    if (originals[0] == originals[1])
        return reject(e);
    NLSemanticPlaceView changed, parent, sibling;
    if (!nl_semantic_place_view(proof->entry, proof->changed, &changed) ||
        !nl_semantic_place_view(proof->entry, changed.parent_aggregate,
                                &parent) ||
        !nl_semantic_place_view(proof->entry, proof->sibling, &sibling) ||
        changed.type != e->option || changed.parent_field_index != 0 ||
        parent.fixed_fields[0] != proof->changed ||
        parent.fixed_fields[1] != proof->sibling || sibling.type != e->u8 ||
        sibling.parent_field_index != 1 ||
        sibling.parent_aggregate != changed.parent_aggregate)
        return reject(e);
    for (size_t k = 0; k < 2; ++k) {
        if (proof->arms[k].operation == 0)
            continue;
        const NLCheckedField f = proof->arms[k].change;
        const Local *l = root(env, e->node, f.parent, f.parent_incarnation);
        if (f.child != proof->changed || f.index != 0 ||
            f.child_incarnation != changed.incarnation ||
            f.parent_incarnation != parent.incarnation || l == NULL ||
            l != local(env, f.base, e->node) ||
            (l != originals[0] && l != originals[1]))
            return reject(e);
    }
    /* Every already emitted inherited carrier is tied to the exact entry
     * binding, not a guessed arm-private symbol with the same integer. */
    for (size_t i = 0; i < env->count; ++i) {
        const Local l = env->locals[i];
        NLSemanticBindingView b;
        if (!nl_semantic_binding_view(proof->entry, l.symbol, &b) ||
            b.availability != NL_AVAILABLE || b.type != l.type ||
            (l.type == e->node && b.place != l.place))
            return reject(e);
    }
    return true;
}

static bool match_runtime(Emit *e, Env *env, NLCheckedNodeId id,
                          const NLCheckedNodeView *v, Value *out,
                          const NLNodeJoinView *proof)
{
    NLSemanticSnapshot snapshot;
    if (!nl_semantic_snapshot(nl_checked_context(env->artifact), &snapshot) ||
        v->match_binding_prefix > snapshot.bindings)
        return reject(e);
    Value scrutinee = {0};
    if (!expr(e, env, v->initializer, &scrutinee) ||
        scrutinee.type != e->option)
        return reject(e);
    const size_t result_temp = scalar_result_type(e, v->type) ? ++e->temp : 0;
    if ((result_temp && !put(e, "uint8_t nl_v_%zu;\n", result_temp)) ||
        !put(e, "switch (nl_v_%zu.tag) {\n", scrutinee.temp))
        return false;
    const bool fork = e->transport && v->packet_fork.closed;
    const bool custody =
        e->transport && nl_checked_custody_continuation(env->artifact, id, 0);
    const bool ending = fork || custody;
    const HeapLifecycle incoming[2] = {e->lifecycle[0], e->lifecycle[1]};
    bool seen[2] = {false, false};
    if ((ending && (e->owner_calls || e->transport_fork)) ||
        (custody && (e->custody_authorized ||
                     !nl_checked_custody_valid(env->artifact, id))))
        return reject(e);
    e->transport_fork |= fork;
    e->custody_authorized |= custody;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm =
            nl_checked_match_arm(env->artifact, id, i);
        const NLCheckedNodeView *a =
            nl_checked_node_view(arm, nl_checked_root(arm));
        if (a == NULL || a->kind != NL_CHECKED_MATCH_ARM || a->terminates ||
            a->type != v->type || !match_result_shape(e, arm, a) ||
            a->variant < 1 || a->variant > 2 || seen[a->variant - 1] ||
            env->depth >= C_DEPTH)
            return reject(e);
        seen[a->variant - 1] = true;
        if (ending) {
            e->lifecycle[0] = incoming[0];
            e->lifecycle[1] = incoming[1];
            e->owner_calls = 0;
        }
        Env branch = {.artifact = arm,
                      .parent = env,
                      .prefix = v->match_binding_prefix,
                      .frame = ++e->frames,
                      .depth = env->depth + 1,
                      .backing = ending ? 0 : env->backing,
                      .node_join = proof,
                      .node_join_arm = i};
        if (!put(e, "case %zu: {\n", a->variant - 1) ||
            (custody && !put(e, "NL_CUSTODY_POLICY(%zu);\n", a->variant)))
            return false;
        if (a->variant == 2) {
            if (a->symbol <= branch.prefix ||
                !add_local(e, &branch, a->symbol, e->ptr, false) ||
                !put(e,
                     "const nl_node *const nl_b_%zu_%zu = nl_v_%zu.ptr;\n"
                     "NL_NODE_ARM(2, nl_b_%zu_%zu);\n"
                     "(void)nl_b_%zu_%zu;\n",
                     branch.frame, a->symbol, scrutinee.temp, branch.frame,
                     a->symbol, branch.frame, a->symbol))
                return reject(e);
        } else {
            if (a->symbol != 0 ||
                !put(e, "NL_NODE_ARM(1, nl_v_%zu.ptr);\n", scrutinee.temp))
                return reject(e);
        }
        Value ignored = {0};
        if (!block(e, &branch, a->initializer, &ignored) ||
            !match_store_result(e, arm, a, a->initializer, ignored,
                                result_temp))
            return reject(e);
        if (custody) {
            const NLCheckedFragment *suffix =
                nl_checked_custody_continuation(env->artifact, id, i);
            Env continuation = {.artifact = suffix,
                                .parent = env,
                                .prefix = v->match_binding_prefix,
                                .frame = ++e->frames,
                                .depth = env->depth + 1};
            if (!suffix ||
                !block(e, &continuation, nl_checked_root(suffix), &ignored))
                return reject(e);
        }
        if ((ending &&
             (e->owner_calls != 1 || e->lifecycle[1].stage != 8 ||
              e->lifecycle[0].stage != (custody ? 8 : incoming[0].stage))) ||
            !put(e, "break; }\n"))
            return reject(e);
    }
    if (fork)
        e->transport_fork = false;
    if (result_temp && !put(e, "default: abort();\n"))
        return false;
    out->type = v->type;
    out->temp = result_temp;
    return put(e, "}\n") &&
           (!e->scalar_control || v->type != e->boolean ||
            put(e, "NL_SCALAR_BOOL_RESULT(nl_v_%zu,0);\n", result_temp));
}
static bool changed_match(Emit *e, Env *env, NLCheckedNodeId id,
                          const NLCheckedNodeView *v, Value *out)
{
    NLNodeJoinView proof;
    if (v->borrowed_match || v->terminates || v->type != e->unit ||
        v->result_count != 0 || v->item_count != 2 || v->normal_arms != 2 ||
        v->normal_frame_unchanged || v->match_binding_prefix == 0 ||
        !nl_checked_node_join_view(env->artifact, id, &proof))
        return reject(e);
    const NLCheckStatus status =
        nl_checked_node_join_validate(env->artifact, id, &proof);
    if (status != NL_CHECK_OK) {
        e->status = status == NL_CHECK_OUT_OF_MEMORY ? NL_NODE_C_OUT_OF_MEMORY
                    : status == NL_CHECK_RESOURCE_LIMIT
                        ? NL_NODE_C_RESOURCE_LIMIT
                        : NL_NODE_C_UNSUPPORTED;
        return false;
    }
    return join_carriers(e, env, &proof) &&
           match_runtime(e, env, id, v, out, &proof);
}

static bool match(Emit *e, Env *env, NLCheckedNodeId id,
                  const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedNodeView *trial = get(env, v->initializer);
    if (trial != NULL && trial->kind == NL_CHECKED_TRY_ALLOCATE_ONE)
        return allocated_match(e, env, id, v, out);
    if (e->custody) {
        const bool policy =
            nl_checked_custody_continuation(env->artifact, id, 0) != NULL;
        if (policy && e->transport)
            return match_runtime(e, env, id, v, out, NULL);
        if (policy || v->custody_selected_variant || v->custody_none_site)
            return custody_match(e, env, id, v, out);
    }
    if (e->transport && (v->packet_fork.closed || v->packet_fork.retained)) {
        if (!(v->packet_fork.closed
                  ? nl_checked_packet_fork_valid(env->artifact, id)
                  : nl_checked_packet_retention_release_valid(env->artifact,
                                                              id)))
            return reject(e);
        return match_runtime(e, env, id, v, out, NULL);
    }
    NLNodeJoinView issued;
    bool original_change = false;
    for (size_t k = 0; k < 2; ++k) {
        const NLCheckedFragment *arm =
            nl_checked_match_arm(env->artifact, id, k);
        for (size_t n = 1; n <= nl_checked_node_count(arm); ++n) {
            const NLCheckedNodeView *op = nl_checked_node_view(arm, n);
            if (op->kind == NL_CHECKED_REPLACE && op->field.present &&
                root(env, e->node, op->field.parent,
                     op->field.parent_incarnation) != NULL)
                original_change = true;
        }
    }
    /* A forged unchanged boolean, even with a dropped witness, cannot route
     * a real inherited-root Change through the old unchanged-frame lane. */
    if (!v->normal_frame_unchanged || original_change ||
        nl_checked_node_join_view(env->artifact, id, &issued))
        return changed_match(e, env, id, v, out);
    if (v->borrowed_match || !match_result_shape(e, env->artifact, v) ||
        v->item_count != 2 || v->normal_arms != 2 ||
        !v->normal_frame_unchanged || v->match_binding_prefix == 0)
        return reject(e);
    return match_runtime(e, env, id, v, out, NULL);
}

static bool expr(Emit *e, Env *env, NLCheckedNodeId id, Value *out)
{
    const NLCheckedNodeView *v = get(env, id);
    if (++e->steps > C_STEPS || env->depth >= C_DEPTH) {
        e->status = NL_NODE_C_RESOURCE_LIMIT;
        return false;
    }
    if (v == NULL || v->result_count > 1)
        return reject(e);
    *out = (Value){.type = v->type};
    NLOwnerReplay replay;
    if (e->owner_split && nl_h_owner_replay(env->artifact, id, &replay))
        return owner_if(e, env, v, replay, out);
    if (e->owner_split && v->terminates) {
        if (v->kind == NL_CHECKED_STATEMENT)
            return expr(e, env, v->initializer, out);
        if (v->kind == NL_CHECKED_RETURN && v->returned.type == e->bundle) {
            const NLCheckedNodeView *operand = get(env, v->initializer);
            if (operand && operand->result_count == 1 &&
                operand->results[0].value == v->returned.value &&
                operand->type == v->returned.type)
                return expr(e, env, v->initializer, out);
        }
    }
    if (v->terminates)
        return reject(e);
    if (e->transport_if && v->kind == NL_CHECKED_IF && v->type == e->live_tail)
        return transport_same_if(e, env, id, out);
    if (e->current && env->artifact == e->current->body && !env->parent &&
        (v->kind == NL_CHECKED_BINDING ||
         (v->kind == NL_CHECKED_STATEMENT && get(env, v->initializer) &&
          get(env, v->initializer)->kind != NL_CHECKED_MATCH)))
        return physical_current_main(e, env, id, out);
    if (e->copy_type && v->kind == NL_CHECKED_IF) {
        NLIfFieldView field;
        if (nl_checked_if_field_view(env->artifact, id, &field))
            return copy_field_if(e, env, id, v, &field, out);
        if (e->scalar_control && scalar_result_type(e, v->type) &&
            get(env, v->initializer) &&
            get(env, v->initializer)->kind == NL_CHECKED_IDENTIFIER)
            return scalar_if(e, env, id, v, out);
        return copy_value_if(e, env, id, v, out);
    }
    if (e->scalar_control && v->kind == NL_CHECKED_IF &&
        scalar_result_type(e, v->type))
        return scalar_if(e, env, id, v, out);
    if ((e->scalar_control || e->transport_if) &&
        (v->kind == NL_CHECKED_USIZE_LESS_THAN ||
         v->kind == NL_CHECKED_USIZE_EQUALITY ||
         v->kind == NL_CHECKED_USIZE_LITERAL))
        return scalar_comparison(e, env, v, out);
    if (v->kind == NL_CHECKED_IF && v->type == e->ptr)
        return ptr_copy_if(e, env, id, v, out);
    if (v->kind == NL_CHECKED_PTR_FROM_REF && env->ptr_observation)
        return ptr_copy_from_ref(e, env, v, out);
    if (e->custody &&
        (v->custody_call.entry_proved || v->custody_extraction.present ||
         (v->kind == NL_CHECKED_REPLACE && v->type == e->custody_type) ||
         (v->kind == NL_CHECKED_SUM_CONSTRUCTOR &&
          v->type == e->custody_type) ||
         (v->kind == NL_CHECKED_LOAN_HEADER && v->loan.implicit_local)))
        return custody_expr(e, env, id, v, out);
    if (e->copy_type && v->kind == NL_CHECKED_AGGREGATE &&
        v->type == e->copy_type)
        return copy_constructor(e, env, v, out);
    if (e->copy_type && v->kind == NL_CHECKED_LOAN_HEADER &&
        v->field.nominal == e->copy_type)
        return copy_loan(e, env, v, out);
    if (e->copy_type && v->kind == NL_CHECKED_FIELD_READ) {
        const Local *l = copy_field(e, env, &v->field);
        if (!l)
            l = copy_terminal_read_field(e, env, v);
        if (!l || v->type != e->u8 || v->field.access != NL_ACCESS_READ ||
            v->result_count != 1)
            return reject(e);
        out->temp = ++e->temp;
        return put(e, "uint8_t nl_v_%zu=nl_b_%zu_%zu.f%zu;\n", out->temp,
                   l->frame, l->symbol, v->field.index);
    }
    if (v->kind == NL_CHECKED_REGISTERED_CALL && e->copy_type &&
        v->type == e->u8 &&
        (e->scalar_control || direct_scalar_call(e, env, v)))
        return scalar_readonly_call(e, env, id, v, out);
    if (v->kind == NL_CHECKED_REGISTERED_CALL &&
        transport_type(e, env, v->type) && v->function &&
        v->function <= env->artifact->context->function_count) {
        const NLSemanticContext *c = env->artifact->context;
        const NLFunctionEntry *function = &c->functions[v->function - 1];
        if (e->owner_flow &&
            nl_owner_choice_signature(c, function->parameters, function->count,
                                      function->result))
            return owner_call_body(e, env, id, v, out);
        if (!e->owner_flow &&
            nl_transport_relay_signature(c, function->parameters,
                                         function->count, function->result))
            return transport_relay(e, env, id, v, out);
    }
    if (v->kind == NL_CHECKED_REGISTERED_CALL && e->owner_flow)
        return reject(e);
    if (v->kind == NL_CHECKED_REGISTERED_CALL)
        return e->qualified_unchecked && env->artifact == e->qualified_owner &&
                       id == e->qualified_call
                   ? qualified_bool_call(e, env, id, v, out)
               : v->producer.entry_proved
                   ? (e->transport ? transport_producer(e, env, id, v, out)
                                   : producer_call(e, env, id, v, out))
                   : owner_call(e, env, id, v, out);
    if (v->kind == NL_CHECKED_AGGREGATE_BINDING) {
        const NLCheckedNodeView *init = get(env, v->initializer);
        if (init && transport_type(e, env, init->type))
            return transport_receive(e, env, v, out);
        if (init != NULL && e->live_tail != 0 && init->type == e->live_tail)
            return live_destructure(e, env, v, out);
    }
    if (ctype(e, env, v->type) != NULL &&
        (v->result_count != 1 || v->results[0].type != v->type ||
         v->results[0].value == 0))
        return reject(e);
    if (e->allocated &&
        (v->kind == NL_CHECKED_AGGREGATE_BINDING ||
         v->kind == NL_CHECKED_INTO_SLOT || v->kind == NL_CHECKED_ERASE_SLOT ||
         v->kind == NL_CHECKED_DOMAIN_CREATE ||
         v->kind == NL_CHECKED_DOMAIN_FINALIZE ||
         v->kind == NL_CHECKED_INITIALIZE || v->kind == NL_CHECKED_DESTROY ||
         v->kind == NL_CHECKED_DEALLOCATE ||
         v->kind == NL_CHECKED_REF_FROM_PTR ||
         (v->kind == NL_CHECKED_LOAN_HEADER && !v->loan.implicit_local)))
        return allocated_expr(e, env, v, out);
    if (env->producer_change && v->kind == NL_CHECKED_REPLACE)
        return transport_detach(e, env, v, out);
    if (v->kind == NL_CHECKED_AGGREGATE && transport_type(e, env, v->type))
        return transport_constructor(e, env, v, out);
    if (e->allocated &&
        (v->kind == NL_CHECKED_FIELD_REF || v->kind == NL_CHECKED_LINK_READ ||
         v->kind == NL_CHECKED_REPLACE))
        return heap_link_expr(e, env, v, out);
    if (v->kind == NL_CHECKED_UNIT)
        return v->type == e->unit && v->result_count == 0 ? true : reject(e);
    if (v->kind == NL_CHECKED_BLOCK)
        return reject(e); /* nested root scopes require a separate gate */
    if (v->kind == NL_CHECKED_STATEMENT)
        return expr(e, env, v->initializer, out);
    if (v->kind == NL_CHECKED_MATCH)
        return match(e, env, id, v, out);
    if (v->kind == NL_CHECKED_BINDING) {
        const NLCheckedNodeView *r = get(env, v->first_argument);
        if (v->argument_count != 1 || r == NULL ||
            r->kind != NL_CHECKED_RECEIVER || r->next_argument != 0 ||
            r->symbol != v->symbol ||
            (r->type == e->node && env->parent != NULL && !e->allocated))
            return reject(e);
        Value value = {0};
        if (!expr(e, env, v->initializer, &value) || r->type != value.type ||
            ctype(e, env, value.type) == NULL)
            return reject(e);
        if (transport_type(e, env, r->type)) {
            const NLCheckedNodeView *initial = get(env, v->initializer);
            if (r->value_use != NL_VALUE_RECEIVED)
                return reject(e);
            out->type = e->unit;
            return transport_binding(e, env, r->symbol, initial, value.temp);
        }
        if (!add_local(e, env, r->symbol, r->type,
                       r->type == e->node ||
                           (e->copy_type && r->type == e->copy_type)))
            return reject(e);
        if (e->copy_type && r->type == e->copy_type) {
            if (!copy_bind(e, env, &env->locals[env->count - 1],
                           v->initializer) ||
                !put(e,
                     "nl_copy_record nl_b_%zu_%zu = "
                     "nl_v_%zu;\nNL_MIXED_COPY_BIND(%zu,%zu,&nl_b_%zu_%zu.f0,&"
                     "nl_b_%zu_%zu.f1);\n",
                     env->frame, r->symbol, value.temp, env->frame, r->symbol,
                     env->frame, r->symbol, env->frame, r->symbol))
                return reject(e);
            out->type = e->unit;
            return true;
        }
        if (e->copy_type && !e->custody && e->live_tail &&
            r->type == e->live_tail)
            return live_binding(e, env, v, value);
        if (e->allocated && r->type == e->ptr && env->heap_place != 0 &&
            env->heap_symbol == 0)
            env->heap_symbol = r->symbol;
        if (r->type == e->node &&
            ++e->roots > (e->three_lexical_links ? 3u : 2u))
            return reject(e);
        if (!e->transport && e->allocated && r->type == e->option &&
            ++e->option_bindings > 3)
            return reject(e);
        const size_t kind = r->type == e->node     ? 1
                            : r->type == e->ptr    ? 2
                            : r->type == e->option ? 3
                                                   : 4;
        out->type = e->unit;
        return put(e,
                   "%s%s%s nl_b_%zu_%zu = nl_v_%zu;\n"
                   "(void)nl_b_%zu_%zu;\n"
                   "NL_NODE_BIND(%zu, %zu, %zu, &nl_b_%zu_%zu);\n",
                   e->allocated || r->type == e->node || r->type == e->ptr
                       ? ""
                       : "const ",
                   ctype(e, env, r->type), r->type == e->ptr ? " const" : "",
                   env->frame, r->symbol, value.temp, env->frame, r->symbol,
                   env->frame, r->symbol, kind, env->frame, r->symbol);
    }
    if (v->kind == NL_CHECKED_AGGREGATE) {
        if ((env->parent != NULL && !e->allocated) || v->argument_count != 2 ||
            !shape(e, env, v->type))
            return reject(e);
        Value fields[2] = {0};
        bool seen[2] = {false, false};
        NLCheckedNodeId item = v->first_argument;
        for (size_t i = 0; i < 2; ++i) {
            const NLCheckedNodeView *f = get(env, item);
            if (f == NULL || f->kind != NL_CHECKED_AGGREGATE_FIELD ||
                f->field_index >= 2 || seen[f->field_index])
                return reject(e);
            seen[f->field_index] = true;
            const NLCheckedNodeView *init = get(env, f->initializer);
            if (f->field_index == 0 &&
                (init == NULL || init->kind != NL_CHECKED_SUM_CONSTRUCTOR ||
                 init->type != e->option ||
                 (init->variant != 1 &&
                  (init->variant != 2 || !initial_some(e, env, init)))))
                return reject(e);
            if (!expr(e, env, f->initializer, &fields[f->field_index]))
                return false;
            item = f->next_argument;
        }
        if (item != 0 || fields[0].type != e->option || fields[1].type != e->u8)
            return reject(e);
        out->temp = ++e->temp;
        return put(e, "nl_node nl_v_%zu = { nl_v_%zu, nl_v_%zu };\n", out->temp,
                   fields[0].temp, fields[1].temp);
    }
    if (v->kind == NL_CHECKED_IDENTIFIER) {
        const Local *l = local(env, v->symbol, v->type);
        if (l == NULL ||
            (v->value_use != NL_VALUE_COPIED &&
             !(e->allocated && v->value_use == NL_VALUE_CONSUMED)) ||
            ctype(e, env, v->type) == NULL)
            return reject(e);
        NLSemanticTypeView t;
        NLSemanticBindingView binding;
        if (!nl_semantic_binding_view(nl_checked_context(env->artifact),
                                      v->symbol, &binding) ||
            (v->value_use == NL_VALUE_CONSUMED &&
             binding.value != v->results[0].value))
            return reject(e);
        if ((!e->allocated && v->type != e->ptr && v->type != e->option &&
             v->type != e->u8) ||
            !nl_semantic_type_view(nl_checked_context(env->artifact), v->type,
                                   &t) ||
            (v->value_use == NL_VALUE_COPIED && !t.is_copy) ||
            (v->value_use == NL_VALUE_CONSUMED && t.is_copy))
            return reject(e);
        if (transport_type(e, env, v->type)) {
            NLSemanticPlaceView place;
            if (v->result_count != 1 || v->results[0].type != v->type ||
                !l->transported || l->transported != binding.value ||
                l->place != binding.place ||
                binding.availability != NL_CONSUMED ||
                v->value_use != NL_VALUE_CONSUMED ||
                !nl_semantic_place_view(nl_checked_context(env->artifact),
                                        l->place, &place) ||
                place.incarnation != l->incarnation || place.live ||
                place.current_value || place.current_fact ||
                place.governing_domain)
                return reject(e);
        }
        const bool live = e->copy_type && !e->custody && e->live_tail &&
                          v->type == e->live_tail;
        if (live &&
            (!e->taking_live || env->artifact != e->producer_issuer ||
             e->pending_live != v->symbol || e->pending_frame != l->frame ||
             e->pending_value != binding.value ||
             v->value_use != NL_VALUE_CONSUMED || v->result_count != 1 ||
             v->results[0].value != e->pending_value))
            return reject(e);
        if (e->two_heap && v->value_use == NL_VALUE_CONSUMED &&
            (t.kind == NL_TYPE_ALLOCATION ||
             v->type ==
                 nl_semantic_domain_type(nl_checked_context(env->artifact)))) {
            NLSemanticValueView value;
            if (!nl_semantic_value_view(nl_checked_context(env->artifact),
                                        binding.value, &value))
                return reject(e);
            const bool owner = t.kind == NL_TYPE_ALLOCATION;
            const Env *r = owner ? region(env, value.allocation_region)
                                 : domain_heap(env, value.domain);
            if (r == NULL || r->region_slot > 1)
                return reject(e);
            HeapLifecycle *h = &e->lifecycle[r->region_slot];
            size_t *frame = owner ? &h->owner_frame : &h->domain_frame;
            NLSymbolId *carrier = owner ? &h->owner_symbol : &h->domain_symbol;
            if (*frame != l->frame || *carrier != l->symbol)
                return reject(e);
            *frame = 0;
            *carrier = 0;
        }
        out->temp = ++e->temp;
        if (!put(e, "%s nl_v_%zu = nl_b_%zu_%zu;\n", ctype(e, env, v->type),
                 out->temp, l->frame, l->symbol))
            return false;
        if (v->value_use == NL_VALUE_CONSUMED &&
            !put(e, "nl_b_%zu_%zu = (%s){0};\n", l->frame, l->symbol,
                 ctype(e, env, v->type)))
            return false;
        if (live)
            e->pending_live = 0;
        return true;
    }
    if (v->kind == NL_CHECKED_U8_LITERAL) {
        if (e->copy_type && env->artifact == e->copy_issuer) {
            NLSemanticValueView scalar;
            if (!copy_plain(nl_checked_context(env->artifact),
                            v->results[0].value, e->u8, &scalar) ||
                scalar.scalar_value != v->scalar_result.value)
                return reject(e);
        }
        if (v->type != e->u8 || !v->has_scalar_result ||
            v->scalar_result.type != e->u8 || !v->scalar_result.known ||
            v->scalar_result.value > 255)
            return reject(e);
        out->temp = ++e->temp;
        return put(e, "uint8_t nl_v_%zu = %zu;\n", out->temp,
                   v->scalar_result.value);
    }
    if (v->kind == NL_CHECKED_SUM_CONSTRUCTOR) {
        if (v->type != e->option || v->result_count != 1 ||
            v->results[0].type != e->option || v->variant < 1 || v->variant > 2)
            return reject(e);
        Value pointer = {0};
        if (v->variant == 2) {
            if (!expr(e, env, v->initializer, &pointer) ||
                pointer.type != e->ptr)
                return reject(e);
        } else if (v->initializer != 0)
            return reject(e);
        out->temp = ++e->temp;
        return v->variant == 1
                   ? put(e, "nl_node_option nl_v_%zu = { 0, NULL };\n",
                         out->temp)
                   : put(e, "nl_node_option nl_v_%zu = { 1, nl_v_%zu };\n",
                         out->temp, pointer.temp);
    }
    if (v->kind == NL_CHECKED_FIELD_READ) {
        if (v->type != e->option || v->result_count != 1 ||
            !field(e, env, &v->field, NL_ACCESS_READ))
            return reject(e);
        const Local *l = local(env, v->field.base, e->node);
        out->temp = ++e->temp;
        return put(e, "nl_node_option nl_v_%zu = nl_b_%zu_%zu.f0;\n", out->temp,
                   l->frame, l->symbol);
    }
    if (v->kind == NL_CHECKED_LOAN_HEADER) {
        /* Staged outer carrier lives beyond the operation's C scope. */
        size_t slot = ++e->temp;
        if (v->type != e->unit &&
            (ctype(e, env, v->type) == NULL ||
             !put(e, "%s nl_v_%zu;\n", ctype(e, env, v->type), slot)))
            return reject(e);
        Value result = {.temp = v->type == e->unit ? 0 : slot};
        if (!loan(e, env, v, &result))
            return false;
        *out = result;
        return true;
    }
    return reject(e);
}
/* Allocated profile shares the lexical Node representation, expression carriers
 * and prefix-fenced environments. No source/AST access or final-state liveness
 * replay. New branch-local IDs are resolved only in their owned artifact. */
static bool range_value(const Env *env, NLBackingRegionId backing,
                        NLValueId value)
{
    NLSemanticValueView v;
    return nl_semantic_value_view(nl_checked_context(env->artifact), value,
                                  &v) &&
           v.occupancy.region == backing && v.occupancy.start == 0 &&
           v.occupancy.length == 24;
}
static bool heap_prefix(const Env *env)
{
    return env->parent &&
           (env->owner_prefix || env->artifact == env->parent->artifact ||
            (env->scalar_read_arm && env->scalar_prefix &&
             env->prefix == SIZE_MAX) ||
            (env->parent->heap_symbol &&
             env->parent->heap_symbol <= env->prefix));
}
static const Env *heap(const Env *env, const NLCheckedNodeView *v)
{
    if (env->heap_place == v->lifetime_place &&
        env->heap_incarnation == v->lifetime_incarnation &&
        env->heap_domain == v->lifetime_domain)
        return env;
    if (!heap_prefix(env))
        return NULL;
    return heap(env->parent, v);
}
/* A backing carrier is inherited only through a checked ancestor prefix.
 * Equal arm-local numeric IDs never search sibling environments. */
static const Env *region(const Env *env, NLBackingRegionId backing)
{
    if (backing != 0 && env->backing == backing)
        return env;
    if (!heap_prefix(env))
        return NULL;
    return region(env->parent, backing);
}
static const Env *domain_heap(const Env *env, NLDomainId domain)
{
    if (domain != 0 && env->heap_domain == domain)
        return env;
    if (!heap_prefix(env))
        return NULL;
    return domain_heap(env->parent, domain);
}
static bool stage(Emit *e, const Env *env, unsigned before, unsigned after)
{
    if (!e->two_heap)
        return true;
    if (env == NULL || env->region_slot > 1 ||
        e->lifecycle[env->region_slot].stage != before)
        return reject(e);
    e->lifecycle[env->region_slot].stage = after;
    return true;
}
static bool release_stage(Emit *e, const Env *env)
{
    const bool raw = e->owner_flow && env && env->region_slot < 2 &&
                     e->lifecycle[env->region_slot].stage == 1;
    return stage(e, env, raw ? 1u : 7u, 8);
}

/* Existing immutable captured-post certificate only. Closed claims select
 * ancestor carriers; they never generate implicit runtime cleanup. */
static bool closed_capture(Emit *e, const Env *env, const NLCheckedNodeView *v,
                           const NLSemanticContext *post)
{
    NLSemanticBackingView r;
    NLSemanticDomainView d;
    NLSemanticPlaceView p;
    NLSemanticBindingView a, life;
    NLSemanticSnapshot snapshot;
    NLSemanticValueView owner, domain;
    const Env *h =
        heap(env, &(NLCheckedNodeView){.lifetime_place = v->captured_root,
                                       .lifetime_incarnation =
                                           v->captured_incarnation,
                                       .lifetime_domain = v->captured_domain});
    const Local *allocation =
        post == NULL ? NULL
                     : local(env, v->captured_allocation,
                             nl_semantic_core_type(post, NL_TYPE_ALLOCATION));
    const Local *domain_carrier = post == NULL
                                      ? NULL
                                      : local(env, v->captured_domain_binding,
                                              nl_semantic_domain_type(post));
    if (h == NULL || h->region_slot > 1 || allocation == NULL ||
        domain_carrier == NULL)
        return false;
    const HeapLifecycle current = e->lifecycle[h->region_slot];
    return current.stage == 4 && current.owner_symbol == allocation->symbol &&
           current.owner_frame == allocation->frame &&
           current.domain_symbol == domain_carrier->symbol &&
           current.domain_frame == domain_carrier->frame && post != NULL &&
           nl_semantic_snapshot(post, &snapshot) &&
           v->match_binding_prefix == snapshot.bindings &&
           v->captured_frame_closed && !v->normal_frame_unchanged &&
           h->backing == v->captured_backing &&
           v->captured_allocation <= v->match_binding_prefix &&
           v->captured_domain_binding <= v->match_binding_prefix &&
           nl_semantic_backing_view(post, h->backing, &r) && !r.live &&
           nl_semantic_domain_view(post, h->heap_domain, &d) && !d.live &&
           nl_semantic_place_view(post, h->heap_place, &p) && !p.live &&
           p.incarnation == h->heap_incarnation && p.governing_domain == 0 &&
           p.placement.region == 0 &&
           nl_semantic_binding_view(post, v->captured_allocation, &a) &&
           nl_semantic_binding_view(post, v->captured_domain_binding, &life) &&
           a.availability == NL_CONSUMED && life.availability == NL_CONSUMED &&
           nl_semantic_value_view(post, a.value, &owner) &&
           owner.allocation_region == h->backing &&
           owner.dependencies == NL_DEPENDENCY_FREE &&
           owner.value_dependency_count == 0 &&
           nl_semantic_value_view(post, life.value, &domain) &&
           domain.domain == h->heap_domain;
}
static bool closed_raw_capture(const NLCheckedNodeView *v,
                               const NLSemanticContext *c)
{
    NLSemanticBackingView backing;
    return v->captured_frame_closed && !v->captured_root &&
           !v->captured_domain && !v->normal_frame_unchanged &&
           nl_semantic_backing_view(c, v->captured_backing, &backing) &&
           !backing.live;
}

static bool closed_arm(const NLCheckedNodeView *v, const NLSemanticContext *c)
{
    NLSemanticBackingView r;
    NLSemanticDomainView d;
    NLSemanticPlaceView p;
    NLSemanticBindingView a, life;
    NLSemanticValueView owner;
    return nl_semantic_backing_view(c, v->captured_backing, &r) && !r.live &&
           nl_semantic_domain_view(c, v->captured_domain, &d) && !d.live &&
           nl_semantic_place_view(c, v->captured_root, &p) && !p.live &&
           p.incarnation == v->captured_incarnation && p.current_value == 0 &&
           p.current_fact == 0 && p.placement.region == 0 &&
           p.governing_domain == 0 &&
           nl_semantic_binding_view(c, v->captured_allocation, &a) &&
           nl_semantic_binding_view(c, v->captured_domain_binding, &life) &&
           a.availability == NL_CONSUMED && life.availability == NL_CONSUMED &&
           nl_semantic_value_view(c, a.value, &owner) &&
           owner.dependencies == NL_DEPENDENCY_FREE &&
           owner.allocation_region == v->captured_backing;
}
/* Point-in-time certificates select carriers; final liveness is not replayed.
 * Historical child/parent identity is inspectable even after EndRoot. */
static bool heap_projection(Emit *e, const Env *env, const NLCheckedNodeView *v)
{
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    const NLCheckedField f = v->field;
    const NLCheckedNodeView *a = get(env, v->first_argument);
    NLSemanticTypeView pt, t;
    NLSemanticValueView p, r;
    NLSemanticPlaceView child;
    const bool scalar = f.type == e->u8;
    const bool observed =
        env->ptr_observation && f.type == e->option && f.index == 0 &&
        f.access == NL_ACCESS_READ &&
        f.parent == env->ptr_observation->lifetime_place &&
        f.parent_incarnation == env->ptr_observation->lifetime_incarnation;
    if (scalar &&
        (!e->scalar_issued || !e->two_heap || !env->scalar_observation ||
         f.index != 1 || f.access != NL_ACCESS_READ || f.parent_post_fact ||
         f.child_post_fact || f.new_value || f.payload_occurrence ||
         f.post_payload_occurrence ||
         env->scalar_observation->reference_result.place != f.parent ||
         env->scalar_observation->reference_result.incarnation !=
             f.parent_incarnation))
        return reject(e);
    if ((!scalar && !observed &&
         (!e->heap_link || (!e->two_heap && e->destroys != 0) ||
          f.type != e->option || f.index != 0 || f.old_value != e->link_value ||
          f.payload_occurrence != e->occurrence ||
          (e->root_fact != 0 && f.parent_fact != e->root_fact) ||
          (e->link_fact != 0 && f.child_fact != e->link_fact) ||
          (e->link_place != 0 &&
           (f.child != e->link_place ||
            f.child_incarnation != e->link_incarnation)))) ||
        !f.present || !f.dependency_compatible || f.nominal != e->node ||
        f.parent_fact == 0 || f.child_fact == 0 || heap(env, v) == NULL ||
        f.parent != v->lifetime_place ||
        f.parent_incarnation != v->lifetime_incarnation ||
        v->lifetime_domain != env->stability_domain ||
        v->lifetime_range.region != env->backing ||
        v->lifetime_range.start != 0 || v->lifetime_range.length != 24 ||
        !nl_semantic_place_view(c, f.child, &child) ||
        child.parent_aggregate != f.parent ||
        child.parent_incarnation != f.parent_incarnation ||
        child.parent_field_index != f.index || child.type != f.type ||
        child.incarnation != f.child_incarnation ||
        child.governing_domain != v->lifetime_domain ||
        v->argument_count != 1 || a == NULL || a->next_argument != 0 ||
        a->kind != NL_CHECKED_IDENTIFIER || a->symbol != f.base ||
        a->value_use != NL_VALUE_COPIED ||
        local(env, a->symbol, a->type) == NULL ||
        !nl_semantic_type_view(c, a->type, &pt) || pt.kind != NL_TYPE_REF ||
        pt.is_exclusive || pt.target != e->node || pt.access != f.access ||
        !nl_semantic_type_view(c, v->type, &t) || t.kind != NL_TYPE_REF ||
        t.is_exclusive || t.target != f.type || t.access != f.access ||
        !selected_reference(env, a, &p) ||
        !nl_semantic_value_view(c, v->results[0].value, &r) ||
        p.dependencies != NL_DEPENDENCY_FREE ||
        r.dependencies != p.dependencies || p.value_dependency_count != 0 ||
        r.value_dependency_count != 0 || p.reference_count != 0 ||
        r.reference_count != 0 || p.reference.place != f.parent ||
        p.reference.incarnation != f.parent_incarnation ||
        p.reference.scope != env->stability_scope ||
        p.reference.provenance != NL_PROVENANCE_VALID ||
        !p.reference.readable ||
        p.reference.writable != (f.access == NL_ACCESS_WRITE) ||
        r.reference.place != f.child ||
        r.reference.incarnation != f.child_incarnation ||
        r.reference.scope != p.reference.scope ||
        r.reference.provenance != p.reference.provenance ||
        r.reference.readable != p.reference.readable ||
        r.reference.writable != p.reference.writable ||
        r.reference.occurrence_dependency !=
            p.reference.occurrence_dependency ||
        !v->has_reference_result ||
        !same_reference(v->reference_result, r.reference))
        return reject(e);
    if (!scalar && !observed) {
        e->link_place = f.child;
        e->link_incarnation = f.child_incarnation;
        e->root_fact = f.parent_fact;
        e->link_fact = f.child_fact;
    }
    return true;
}
static bool heap_link_expr(Emit *e, Env *env, const NLCheckedNodeView *v,
                           Value *out)
{
    if (e->qualified_unchecked && env->artifact == e->qualified_owner) {
        if (v == get(env, e->qualified_read.projection))
            return qualified_projection(e, env, v, out);
        if (v == get(env, e->qualified_read.read))
            return qualified_load(e, env, v, out);
    }
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    const bool scalar = v->field.type == e->u8;
    const bool observed = env->ptr_observation && v->field.type == e->option;
    if (v->kind == NL_CHECKED_FIELD_REF) {
        Value parent = {0};
        if ((!scalar && !observed && e->projections >= 3) ||
            !heap_projection(e, env, v) ||
            !expr(e, env, v->first_argument, &parent))
            return reject(e);
        if (!scalar && !observed)
            ++e->projections;
        out->temp = ++e->temp;
        return put(e,
                   "%s nl_v_%zu = &nl_v_%zu->f%zu;\n"
                   "NL_HEAP_FIELD(nl_v_%zu,nl_v_%zu,%u,%zu,%zu,%zu,%zu,%zu);\n",
                   scalar ? "const uint8_t *" : ctype(e, env, v->type),
                   out->temp, parent.temp, v->field.index, parent.temp,
                   out->temp, v->field.access == NL_ACCESS_WRITE ? 1u : 0u,
                   v->field.nominal, v->field.index, v->field.child,
                   v->field.child_incarnation, v->reference_result.scope);
    }
    const NLCheckedNodeView *ref = get(env, v->first_argument);
    if (ref == NULL || ref->kind != NL_CHECKED_FIELD_REF ||
        v->type != (scalar ? e->u8 : e->option) || v->result_count != 1 ||
        (!scalar && !observed && v->field.old_value != e->link_value) ||
        (scalar && (!e->scalar_issued || v->kind != NL_CHECKED_LINK_READ)) ||
        ref->field.old_value != v->field.old_value || !v->field.present ||
        !v->field.dependency_compatible ||
        ref->field.nominal != v->field.nominal ||
        ref->field.type != v->field.type ||
        ref->field.index != v->field.index ||
        ref->field.access != v->field.access ||
        ref->field.parent_incarnation != v->field.parent_incarnation ||
        ref->field.child_incarnation != v->field.child_incarnation ||
        ref->field.parent_fact != v->field.parent_fact ||
        ref->field.child_fact != v->field.child_fact ||
        ref->field.payload_occurrence != v->field.payload_occurrence ||
        ref->field.parent != v->field.parent ||
        ref->field.child != v->field.child || ref->field.base != v->field.base)
        return reject(e);
    Value projected = {0};
    if (!expr(e, env, v->first_argument, &projected))
        return false;
    if (v->kind == NL_CHECKED_LINK_READ) {
        NLSemanticValueView original, copy, p, q;
        if (observed) {
            if ((!ptr_copy_enabled(e) && !e->scalar_control) ||
                ++e->ptr_reads != 1 || v->argument_count != 1 ||
                ref->next_argument || v->value_use != NL_VALUE_COPIED ||
                v->field.access != NL_ACCESS_READ || v->field.index ||
                v->field.payload_occurrence ||
                !nl_semantic_value_view(c, v->field.old_value, &original) ||
                !nl_semantic_value_view(c, v->results[0].value, &copy) ||
                original.type != e->option || copy.type != e->option ||
                original.variant != 1 || copy.variant != 1 ||
                original.sum_payload || copy.sum_payload ||
                original.dependencies != NL_DEPENDENCY_FREE ||
                copy.dependencies != NL_DEPENDENCY_FREE ||
                original.value_dependency_count ||
                copy.value_dependency_count || original.reference_count ||
                copy.reference_count)
                return reject(e);
            out->temp = ++e->temp;
            return put(e,
                       "nl_node_option nl_v_%zu = *nl_v_%zu;\n"
                       "NL_HEAP_COPY(nl_v_%zu,&nl_v_%zu);\n",
                       out->temp, projected.temp, projected.temp, out->temp);
        }
        if (scalar) {
            if (e->direct_h && ++e->direct_payload_reads != 1)
                return reject(e);
            if (v->argument_count != 1 || ref->next_argument ||
                v->value_use != NL_VALUE_COPIED ||
                v->field.old_value == v->results[0].value ||
                !nl_semantic_value_view(c, v->field.old_value, &original) ||
                !nl_semantic_value_view(c, v->results[0].value, &copy) ||
                original.type != e->u8 || copy.type != e->u8 ||
                original.dependencies != NL_DEPENDENCY_FREE ||
                copy.dependencies != NL_DEPENDENCY_FREE ||
                original.value_dependency_count ||
                copy.value_dependency_count || original.reference_count ||
                copy.reference_count ||
                original.scalar_known != copy.scalar_known ||
                (original.scalar_known &&
                 original.scalar_value != copy.scalar_value))
                return reject(e);
            out->temp = ++e->temp;
            return put(e, "uint8_t nl_v_%zu = *nl_v_%zu;\n", out->temp,
                       projected.temp);
        }
        if (e->reads++ != 0 || e->link_updates != 1 || v->argument_count != 1 ||
            ref->next_argument != 0 || v->value_use != NL_VALUE_COPIED ||
            !nl_semantic_value_view(c, v->field.old_value, &original) ||
            !nl_semantic_value_view(c, v->results[0].value, &copy) ||
            original.variant != 2 || copy.variant != original.variant ||
            copy.type != e->option || copy.dependencies != NL_DEPENDENCY_FREE ||
            original.dependencies != NL_DEPENDENCY_FREE ||
            !nl_semantic_value_view(c, original.sum_payload, &p) ||
            !nl_semantic_value_view(c, copy.sum_payload, &q) ||
            original.sum_payload == copy.sum_payload || p.type != e->ptr ||
            q.type != e->ptr || !same_reference(p.reference, q.reference) ||
            q.reference.scope != 0 ||
            q.reference.provenance != NL_PROVENANCE_VALID ||
            p.reference_count != 0 || q.reference_count != 0 ||
            p.dependencies != NL_DEPENDENCY_FREE ||
            q.dependencies != NL_DEPENDENCY_FREE)
            return reject(e);
        out->temp = ++e->temp;
        return put(e,
                   "nl_node_option nl_v_%zu = *nl_v_%zu;\n"
                   "NL_HEAP_COPY(nl_v_%zu,&nl_v_%zu);\n",
                   out->temp, projected.temp, projected.temp, out->temp);
    }
    const NLCheckedField f = v->field;
    const NLCheckedNodeView *next = get(env, ref->next_argument);
    NLSemanticOccurrenceView occurrence;
    NLSemanticValueView old;
    if (v->kind != NL_CHECKED_REPLACE || v->argument_count != 2 ||
        f.access != NL_ACCESS_WRITE || ref->field.access != NL_ACCESS_WRITE ||
        !f.dependency_compatible || f.nominal != e->node || f.index != 0 ||
        f.parent_fact != e->root_fact || f.child_fact != e->link_fact ||
        f.parent_incarnation != ref->field.parent_incarnation ||
        f.child_incarnation != ref->field.child_incarnation ||
        f.payload_occurrence != e->occurrence || f.parent_post_fact == 0 ||
        f.child_post_fact == 0 || f.parent_post_fact == f.parent_fact ||
        f.child_post_fact == f.child_fact ||
        f.old_value != v->results[0].value || next == NULL ||
        next->kind != NL_CHECKED_SUM_CONSTRUCTOR || next->next_argument != 0 ||
        next->results[0].value != f.new_value || e->link_updates >= 2 ||
        next->variant != (e->link_updates == 0 ? 2u : 1u) ||
        !nl_semantic_value_view(c, f.old_value, &old) ||
        old.variant != (e->link_updates == 0 ? 1u : 2u) ||
        (e->link_updates == 0 ? f.post_payload_occurrence == 0
                              : f.post_payload_occurrence != 0) ||
        (e->link_updates == 1 && e->reads != 1) ||
        !nl_semantic_occurrence_view(c,
                                     e->link_updates == 0
                                         ? f.post_payload_occurrence
                                         : f.payload_occurrence,
                                     &occurrence) ||
        occurrence.root != f.child || occurrence.variant != 2)
        return reject(e);
    Value replacement = {0};
    if (!expr(e, env, ref->next_argument, &replacement))
        return false;
    if (e->link_updates == 0) {
        e->attach_issuer = env->artifact;
        e->initial_attach = v;
    }
    e->link_value = f.new_value;
    e->root_fact = f.parent_post_fact;
    e->link_fact = f.child_post_fact;
    e->occurrence = f.post_payload_occurrence;
    ++e->link_updates;
    out->temp = ++e->temp;
    return put(e,
               "nl_node_option nl_v_%zu = *nl_v_%zu;\n"
               "*nl_v_%zu = nl_v_%zu;\n"
               "NL_HEAP_CHANGE(nl_v_%zu,&nl_v_%zu,%zu);\n",
               out->temp, projected.temp, projected.temp, replacement.temp,
               projected.temp, out->temp, e->link_updates);
}
static bool allocated_body(Emit *e, Env *env, NLCheckedNodeId id, Value *out)
{
    const NLCheckedNodeView *body = get(env, id);
    if (body == NULL || body->kind != NL_CHECKED_BLOCK || body->terminates ||
        body->result_count > 1 || env->depth >= C_DEPTH)
        return reject(e);
    NLCheckedNodeId item = body->first_item;
    for (size_t i = 0; i < body->item_count; ++i) {
        const NLCheckedNodeView *op = get(env, item);
        Value ignored = {0};
        if (op == NULL || !expr(e, env, item, &ignored))
            return reject(e);
        if (ignored.temp != 0 && !put(e, "(void)nl_v_%zu;\n", ignored.temp))
            return false;
        item = op->next_item;
    }
    return item == 0 && expr(e, env, body->tail, out) &&
           out->type == body->type;
}
/* The normal replay is a block just like the raw or typed caller body.
 * A terminal replay only emits its checked Return operand and never walks a
 * normal tail. No generated C return exits the inlined caller. */
static bool owner_body(Emit *e, Env *env, NLCheckedNodeId id, Value *out)
{
    const NLCheckedNodeView *body = get(env, id);
    if (!body || body->kind != NL_CHECKED_BLOCK || env->depth >= C_DEPTH)
        return reject(e);
    NLCheckedNodeId item = body->first_item;
    ++env->depth;
    for (size_t i = 0; i < body->item_count; ++i) {
        const NLCheckedNodeView *op = get(env, item);
        Value ignored = {0};
        if (!op || !expr(e, env, item, &ignored))
            return reject(e);
        NLOwnerReplay replay;
        const NLCheckedNodeView *step =
            nl_h_owner_replay(env->artifact, item, &replay)
                ? get(env, replay.body)
                : op;
        if (!step)
            return reject(e);
        item = op->next_item;
        if (step->terminates) {
            --env->depth;
            *out = ignored;
            return i + 1 == body->item_count && !item && !body->tail &&
                   body->terminates && ignored.type == body->returned.type;
        }
        if (ignored.temp && !put(e, "(void)nl_v_%zu;\n", ignored.temp))
            return false;
    }
    --env->depth;
    if (item)
        return reject(e);
    if (body->tail)
        return expr(e, env, body->tail, out) &&
               out->type ==
                   (body->terminates ? body->returned.type : body->type);
    *out = (Value){.type = e->unit};
    return !body->terminates && body->type == e->unit && !body->result_count;
}

static bool owner_continuations(Emit *e, const Env *env, NLCheckedNodeId body,
                                const NLCheckedFragment *alternate, Value *out)
{
    /* Both fragments are sealed descendants of the same successful grant.
     * Render each using its own world. Share only the identical C prefix
     * through evaluation of the predicate; after it all values are local to
     * the chosen arm including the callee and the rest of the actual caller. */
    OwnerSplit split[2] = {{.arm = 0}, {.arm = 1}};
    Emit paths[2] = {*e, *e};
    Env branches[2] = {*env, *env};
    branches[1].artifact = alternate;
    const NLCheckedNodeId blocks[2] = {body, nl_checked_root(alternate)};
    for (size_t i = 0; i < 2; ++i) {
        paths[i].text = NULL;
        paths[i].used = 0;
        paths[i].owner_split = &split[i];
    }
    bool ok = false;
    for (size_t i = 0; i < 2; ++i) {
        paths[i].text = malloc(C_BYTES);
        if (!paths[i].text) {
            e->status = NL_NODE_C_OUT_OF_MEMORY;
            goto done;
        }
        if (!owner_body(&paths[i], &branches[i], blocks[i], out) ||
            out->type != e->unit || out->temp || !split[i].predicate ||
            paths[i].lifecycle[0].stage != 8 ||
            paths[i].lifecycle[1].stage != 8) {
            e->status = paths[i].status;
            goto done;
        }
    }
    if (split[0].predicate != split[1].predicate ||
        split[0].offset != split[1].offset ||
        memcmp(paths[0].text, paths[1].text, split[0].offset))
        goto done;
    ok = put(e, "%.*sif (nl_v_%zu) {\n%s} else {\n%s}\n", (int)split[0].offset,
             paths[0].text, split[0].predicate, paths[0].text + split[0].offset,
             paths[1].text + split[1].offset);
    if (ok) {
        const size_t max_temp =
            paths[0].temp > paths[1].temp ? paths[0].temp : paths[1].temp;
        const size_t max_frame = paths[0].frames > paths[1].frames
                                     ? paths[0].frames
                                     : paths[1].frames;
        e->temp = max_temp;
        e->frames = max_frame;
        e->steps = paths[1].steps + (paths[0].steps - e->steps);
        if (e->steps > C_STEPS) {
            e->status = NL_NODE_C_RESOURCE_LIMIT;
            ok = false;
        }
        /* Both paths have closed both original carriers. Nothing from the
         * isolated worlds survives this enclosing unit allocation case. */
        e->lifecycle[0] = (HeapLifecycle){.stage = 8};
        e->lifecycle[1] = (HeapLifecycle){.stage = 8};
    }
done:
    free(paths[0].text);
    free(paths[1].text);
    return ok;
}

static bool allocated_match(Emit *e, Env *env, NLCheckedNodeId id,
                            const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedNodeView *trial = get(env, v->initializer);
    const bool conditional = copy_conditional_at(e, env, id);
    const bool raw_capture = e->owner_flow && e->allocations == 1;
    const NLSemanticContext *captured =
        e->two_heap && e->allocations == 1
            ? nl_checked_captured_post(env->artifact, id)
            : NULL;
    Local *carrier = NULL;
    Local incoming_current = {0};
    if (conditional) {
        if (!copy_conditional_join(e, env->artifact, id) ||
            !(carrier = copy_conditional_local(env, &v->field)))
            return reject(e);
        incoming_current = *carrier;
    } else if (v->field.present)
        return reject(e);
    if (!e->allocated || e->allocations >= (e->two_heap ? 2u : 1u) ||
        trial == NULL || !trial->allocation_trial || trial->result_count != 0 ||
        trial->backing != 0 || trial->allocation_authority != 0 ||
        trial->storage_authority != 0 || trial->allocation_size != 24 ||
        trial->allocation_alignment != 8 ||
        !shape(e, env, trial->allocation_target) || v->item_count != 2 ||
        (v->normal_arms != 2 && v->normal_arms != 1) ||
        (e->two_heap && e->allocations == 1
             ? (raw_capture ? (!closed_raw_capture(v, captured) ||
                               env->backing != v->captured_backing)
                            : !closed_capture(e, env, v, captured))
             : ((!v->normal_frame_unchanged && !conditional) ||
                v->captured_frame_closed)) ||
        !match_result_shape(e, env->artifact, v))
        return reject(e);
    const size_t site = e->allocations++;
    const size_t result_temp = scalar_result_type(e, v->type) ? ++e->temp : 0;
    if (result_temp && !put(e, "uint8_t nl_v_%zu;\n", result_temp))
        return false;
    HeapLifecycle incoming[2] = {e->lifecycle[0], e->lifecycle[1]};
    const bool current_closing = e->current && !env->parent &&
                                 env->artifact == e->current->body &&
                                 e->current->heap_match == id;
    const bool closing =
        current_closing ||
        (e->copy_after_match == id && env->artifact == e->copy_issuer &&
         !env->parent) ||
        (e->copy_surviving_match == id &&
         env->artifact == e->copy_surviving_issuer && !env->parent) ||
        (conditional && env->artifact == e->copy_issuer && !env->parent);
    if (closing && (site || e->copy_h_closed || e->current_h_closed ||
                    env->backing || env->heap_place || env->heap_domain))
        return reject(e);
    if (e->two_heap &&
        ((site == 0 && incoming[0].stage != 0) ||
         (site == 1 && (incoming[0].stage != (raw_capture ? 1u : 4u) ||
                        incoming[1].stage != 0))))
        return reject(e);
    size_t allocation = ++e->temp;
    if (!put(e,
             "void *nl_heap_%zu = "
             "malloc(24);\nNL_HEAP_TRIAL(nl_heap_%zu,24,8);\n",
             allocation, allocation))
        return false;
    bool seen[2] = {false, false};
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm =
            nl_checked_match_arm(env->artifact, id, i);
        const NLCheckedNodeView *a =
            nl_checked_node_view(arm, nl_checked_root(arm));
        if (!nl_h_origin_edge(e->origin_root, env->artifact, id, i, arm))
            return reject(e);
        const bool terminal = allocated_unit_return_arm(e, arm, a);
        const bool conditional_arm =
            conditional && a && !a->terminates && v->normal_arms == 2 &&
            a->field.present == (a->variant == 2) &&
            (a->variant == 2
                 ? (!a->normal_frame_unchanged &&
                    copy_conditional_field(&a->field, &v->field))
                 : (a->normal_frame_unchanged == !v->captured_frame_closed)) &&
            (!v->captured_frame_closed ||
             closed_arm(v, nl_checked_context(arm)));
        if (a == NULL || a->kind != NL_CHECKED_MATCH_ARM || a->variant < 1 ||
            a->variant > 2 || seen[a->variant - 1] ||
            (a->terminates
                 ? (!terminal || v->normal_arms != 1)
                 : (a->type != v->type || !match_result_shape(e, arm, a) ||
                    (conditional
                         ? !conditional_arm
                         : (v->normal_frame_unchanged
                                ? !a->normal_frame_unchanged
                                : (a->normal_frame_unchanged ||
                                   !(raw_capture
                                         ? closed_raw_capture(v, arm->context)
                                         : closed_arm(v, arm->context))))))))
            return reject(e);
        seen[a->variant - 1] = true;
        const NLCheckedNodeView *grant =
            nl_checked_node_view(arm, a->initializer);
        if (grant == NULL || grant->kind != NL_CHECKED_TRY_ALLOCATE_ONE ||
            !grant->allocation_trial ||
            grant->allocation_success != (a->variant == 2) ||
            grant->allocation_target != e->node ||
            grant->allocation_size != 24 || grant->allocation_alignment != 8 ||
            grant->result_count != 1)
            return reject(e);
        e->lifecycle[0] = incoming[0];
        e->lifecycle[1] = incoming[1];
        Env branch = {.artifact = arm,
                      .region_slot = a->variant == 2 ? site : env->region_slot,
                      .frame = ++e->frames,
                      .parent = env,
                      .prefix = v->match_binding_prefix,
                      .depth = env->depth + 1,
                      .owner_prefix = raw_capture,
                      .unit_function_body =
                          terminal ? nl_checked_node_view(arm, a->tail) : NULL,
                      .backing =
                          a->variant == 2 ? grant->backing : env->backing};
        /* Fork serializer facts, not storage: frame/symbol still name the
         * same physical main-local T. Only the authenticated join's new
         * Unknown facts are projected back after both arms are emitted. */
        if (conditional) {
            if (branch.count == C_LOCALS)
                return reject(e);
            branch.locals[branch.count++] = incoming_current;
        }
        /* The authenticated terminal alternative has no normal result. Keep
         * its complement structurally exclusive so every continuing C path
         * initializes the sole-normal result, without a dummy value or a
         * second evaluation. The two-normal lane retains its existing C. */
        if (v->normal_arms == 1 && i == 1
                ? !put(e, "else {\nNL_HEAP_ARM(%zu);\n", a->variant)
                : !put(e, "if (nl_heap_%zu %s NULL) {\nNL_HEAP_ARM(%zu);\n",
                       allocation, a->variant == 2 ? "!=" : "==", a->variant))
            return false;
        if (a->variant == 2) {
            NLSemanticBindingView binder;
            NLAggregateField f0, f1;
            NLSemanticValueView owner, raw;
            if (a->symbol <= branch.prefix || grant->backing == 0 ||
                !nl_semantic_binding_view(nl_checked_context(arm), a->symbol,
                                          &binder) ||
                !nl_semantic_aggregate_field_view(nl_checked_context(arm),
                                                  binder.type, 0, &f0) ||
                !nl_semantic_aggregate_field_view(nl_checked_context(arm),
                                                  binder.type, 1, &f1) ||
                f0.type != nl_semantic_core_type(nl_checked_context(arm),
                                                 NL_TYPE_ALLOCATION) ||
                f1.type != nl_semantic_core_type(nl_checked_context(arm),
                                                 NL_TYPE_STORAGE) ||
                !nl_semantic_value_view(nl_checked_context(arm),
                                        grant->allocation_authority, &owner) ||
                owner.allocation_region != grant->backing ||
                !nl_semantic_value_view(nl_checked_context(arm),
                                        grant->storage_authority, &raw) ||
                raw.occupancy.region != grant->backing ||
                raw.occupancy.start != 0 || raw.occupancy.length != 24)
                return reject(e);
            if (e->two_heap && (site == 1 && grant->backing == env->backing))
                return reject(e);
            e->bundle = binder.type;
            if (!stage(e, &branch, 0, 1))
                return false;
            if (!(e->transport
                      ? consume_out(
                            e, &branch, a->symbol,
                            (NLCheckedResult){binder.type, binder.value}, 0)
                      : add_local(e, &branch, a->symbol, binder.type, false)) ||
                !put(e,
                     "nl_backing nl_b_%zu_%zu = { {nl_heap_%zu}, {(unsigned "
                     "char *)nl_heap_%zu,24} };\n",
                     branch.frame, a->symbol, allocation, allocation))
                return reject(e);
        } else if (a->symbol != 0 || grant->backing != 0 ||
                   grant->allocation_authority != 0 ||
                   grant->storage_authority != 0)
            return reject(e);
        Value result = {0};
        const NLCheckedFragment *alternate =
            raw_capture && a->variant == 2 ? nl_h_owner_alternate(arm) : NULL;
        const bool emitted =
            raw_capture && a->variant == 2
                ? (alternate && closed_raw_capture(v, alternate->context) &&
                   owner_continuations(e, &branch, a->tail, alternate, &result))
                : block(e, &branch, a->tail, &result);
        if (!emitted ||
            (e->two_heap &&
             ((site == 1 && e->lifecycle[0].stage != 8) ||
              (a->variant == 2 && e->lifecycle[site].stage != 8))) ||
            (!terminal &&
             !match_store_result(e, arm, a, a->tail, result, result_temp)) ||
            (terminal && (e->lifecycle[0].stage != (site ? 8u : 0u) ||
                          e->lifecycle[1].stage || e->pending_live ||
                          e->active_owner_call || e->active_owner_body ||
                          !put(e, "NL_HEAP_FINISH();\nreturn 0;\n"))) ||
            !put(e, "}\n"))
            return reject(e);
        if (closing &&
            (e->lifecycle[0].stage != (a->variant == 2 ? 8u : 0u) ||
             e->lifecycle[1].stage || e->lifecycle[0].owner_symbol ||
             e->lifecycle[0].domain_symbol || e->lifecycle[1].owner_symbol ||
             e->lifecycle[1].domain_symbol || e->pending_live ||
             e->active_owner_call || e->active_owner_body))
            return reject(e);
    }
    /* Both owned paths were separately validated, then project only the
     * common ancestor carrier lifecycle. No branch-local IDs escape. */
    e->lifecycle[0] = site == 1 ? (HeapLifecycle){.stage = 8} : incoming[0];
    e->lifecycle[1] = incoming[1];
    if (conditional) {
        carrier->copy_fact = v->field.parent_post_fact;
        carrier->copy_fact_child[v->field.index] = v->field.child_post_fact;
        carrier->copy_value[v->field.index] = v->field.new_value;
    }
    if (closing) {
        if (!seen[0] || !seen[1] || e->allocations != 2 ||
            e->producer_calls != (e->direct_h ? 0u : 1u) ||
            e->owner_calls != expected_owner_calls(e))
            return reject(e);
        if (current_closing)
            e->current_h_closed = true;
        else
            e->copy_h_closed = true;
    }
    out->type = v->type;
    out->temp = result_temp;
    return !e->scalar_control || v->type != e->boolean ||
           put(e, "NL_SCALAR_BOOL_RESULT(nl_v_%zu,1);\n", result_temp);
}
/* Omitting a target reloan/Some arm requires actual source-issued link/owner
 * evidence, not fewer counters. An optional effect-free link Copy is counted
 * separately; it grants no target authority. Bind this exact ref/projection
 * to one certified producer call and to the first emitted attach's current
 * Some/facts/occurrence. Remaining ref/scope/carrier checks still run below. */
static bool no_read_entry(Emit *e, Env *env, const NLCheckedNodeView *ref)
{
    if (!e->two_heap || !e->live_tail || e->custody || e->no_pre_read ||
        e->allocations != 2 || e->link_updates != 1 || e->reads > 1 ||
        (e->reads && !e->scalar_issued) || e->reloans != 1 + e->reads ||
        e->projections != 1 + e->reads || !e->occurrence || e->producer_calls ||
        e->owner_calls)
        return false;
    const NLCheckedFragment *f = env->artifact;
    NLCheckedNodeId origin = 0, found = 0;
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i)
        if (nl_checked_node_view(f, i) == ref)
            origin = i;
    if (!origin)
        return false;
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *call = nl_checked_node_view(f, i);
        if (!call->producer.entry_proved)
            continue;
        NLProducerLocalReturnView local_return;
        if (found ||
            /* The current plan also keeps T in main across this H fork.
             * Reuse the full producer validator for its direct RETURN;
             * the optional whole-local RETURN witness is not required. */
            ((e->scalar_issued || e->copy_after_match ||
              (e->current && e->current->post_count))
                 ? !producer_status(e, nl_producer_validate(f, i, true))
                 : (!nl_checked_producer_local_return_view(f, i,
                                                           &local_return) ||
                    !producer_status(e, nl_producer_local_return_validate(
                                            f, i, &local_return)))))
            return false;
        const NLCheckedNodeView *projection = get(env, call->first_argument),
                                *base =
                                    projection
                                        ? get(env, projection->first_argument)
                                        : NULL;
        if (!projection || projection->kind != NL_CHECKED_FIELD_REF ||
            projection->argument_count != 1 || !base ||
            base->kind != NL_CHECKED_IDENTIFIER || base->next_argument ||
            base->value_use != NL_VALUE_COPIED ||
            projection->field.base != base->symbol ||
            projection->field.access != NL_ACCESS_WRITE ||
            projection->field.parent != call->producer.head.parent ||
            projection->field.child != e->link_place ||
            projection->field.child_incarnation != e->link_incarnation ||
            call->producer.head.child != e->link_place ||
            call->producer.head.child_incarnation != e->link_incarnation ||
            call->producer.head.old_value != e->link_value ||
            call->producer.head.parent_fact != e->root_fact ||
            call->producer.head.child_fact != e->link_fact ||
            call->producer.head.payload_occurrence != e->occurrence ||
            ref->lifetime_place != call->producer.head.parent ||
            ref->lifetime_incarnation !=
                call->producer.head.parent_incarnation ||
            ref->lifetime_domain != call->producer.head_domain)
            return false;
        /* The semantic Some certificate alone is insufficient if a changed
         * checked operand could emit a different pointer. Revalidate the actual
         * first emitted Change and its constructor/Copy operand against the
         * issued Some payload and exact original tail, in this same issuer. */
        const NLCheckedNodeView *attach = e->initial_attach;
        const NLCheckedNodeView *field =
            attach ? get(env, attach->first_argument) : NULL;
        const NLCheckedNodeView *some =
            field ? get(env, field->next_argument) : NULL;
        const NLCheckedNodeView *payload =
            some ? get(env, some->initializer) : NULL;
        NLSemanticValueView actual, sum, semantic;
        const NLSemanticContext *c = nl_checked_context(f);
        const Env *tail = region(env, call->producer.range.region);
        const NLCheckedNodeView *pointer =
            projection ? get(env, projection->next_argument) : NULL;
        if (e->attach_issuer != f || !attach ||
            attach->kind != NL_CHECKED_REPLACE || attach->argument_count != 2 ||
            !field || field->kind != NL_CHECKED_FIELD_REF ||
            attach->field.parent != call->producer.head.parent ||
            attach->field.child != e->link_place ||
            attach->field.child_incarnation != e->link_incarnation ||
            attach->field.new_value != e->link_value ||
            attach->field.parent_post_fact != e->root_fact ||
            attach->field.child_post_fact != e->link_fact ||
            attach->field.post_payload_occurrence != e->occurrence || !some ||
            some->kind != NL_CHECKED_SUM_CONSTRUCTOR ||
            some->type != e->option || some->variant != 2 ||
            some->result_count != 1 ||
            some->results[0].value != e->link_value || !payload ||
            payload->next_argument || !tail || tail->region_slot != 1 ||
            !tail->heap_symbol || payload->symbol != tail->heap_symbol ||
            !pointer || pointer->kind != NL_CHECKED_IDENTIFIER ||
            pointer->symbol != tail->heap_symbol ||
            !selected_reference(env, payload, &actual) ||
            !nl_semantic_value_view(c, e->link_value, &sum) ||
            sum.variant != 2 || payload->results[0].value != sum.sum_payload ||
            !nl_semantic_value_view(c, sum.sum_payload, &semantic) ||
            !same_reference(actual.reference, semantic.reference) ||
            actual.reference.place != call->producer.root ||
            actual.reference.incarnation != call->producer.incarnation)
            return false;
        size_t declarations = 0;
        for (size_t j = 1; j <= nl_checked_node_count(f); ++j) {
            const NLCheckedNodeView *b = nl_checked_node_view(f, j);
            if (b->kind != NL_CHECKED_BINDING || b->symbol != base->symbol)
                continue;
            const NLCheckedNodeView *r = get(env, b->first_argument);
            if (b->initializer != origin || b->argument_count != 1 || !r ||
                r->kind != NL_CHECKED_RECEIVER || r->symbol != b->symbol ||
                r->next_argument || b->type != e->unit)
                return false;
            ++declarations;
        }
        if (declarations != 1)
            return false;
        found = i;
    }
    if (!found)
        return false;
    e->no_pre_read = true;
    e->no_read_copies = e->reads;
    e->no_read_issuer = f;
    e->no_read_call = found;
    return true;
}

/* A nonescaping unit borrow with an unused read reference has no topology
 * effect. Classify its actual body, not its spelling or source-arm number.
 * The ref itself still passes every ordinary scope/provenance/operand check. */
static const NLCheckedNodeView *unit_observation(const Emit *e, const Env *env,
                                                 NLCheckedNodeId id)
{
    const NLCheckedNodeView *b = get(env, id);
    const NLCheckedNodeView *n = b ? get(env, b->first_item) : NULL;
    const NLCheckedNodeView *tail = b ? get(env, b->tail) : NULL;
    const NLCheckedNodeView *ref = n ? get(env, n->initializer) : NULL;
    const NLCheckedNodeView *receiver = n ? get(env, n->first_argument) : NULL;
    /* The existing closed-main plan selects this normalization. Other H
     * consumers keep their topology/read protocol and emitted bytes intact;
     * this plan supplies no missing operand, liveness or ownership evidence. */
    const bool lane =
        (e->copy_after_match && e->two_heap && e->live_tail && !e->custody) ||
        (direct_receiver_body(e, env) && e->owner_read &&
         !e->direct_receiver_reads);
    return lane && b && b->kind == NL_CHECKED_BLOCK && !b->terminates &&
                   b->type == e->unit && !b->result_count &&
                   b->item_count == 1 && tail &&
                   tail->kind == NL_CHECKED_UNIT && n &&
                   n->kind == NL_CHECKED_BINDING && !n->next_item &&
                   n->argument_count == 1 && receiver &&
                   receiver->kind == NL_CHECKED_RECEIVER &&
                   receiver->symbol == n->symbol && !receiver->next_argument &&
                   ref && ref->kind == NL_CHECKED_REF_FROM_PTR &&
                   ref->has_reference_result && !ref->reference_result.writable
               ? ref
               : NULL;
}

/* One ordinary lexical read-ref binding followed by its scalar read. The
 * existing source-issued body seal authenticates this plan; its reloan uses
 * the common original/Domain/scope/range checks below. It does not participate
 * in the unrelated committed-link topology protocol. */
static const NLCheckedNodeView *
scalar_observation(const Emit *e, const Env *env, NLCheckedNodeId id)
{
    const NLCheckedNodeView *b = get(env, id);
    const NLCheckedNodeView *n = b ? get(env, b->first_item) : NULL;
    const NLCheckedNodeView *tail = b ? get(env, b->tail) : NULL;
    const NLCheckedNodeView *ref = n ? get(env, n->initializer) : NULL;
    return e->scalar_issued && e->two_heap && b &&
                   b->kind == NL_CHECKED_BLOCK && !b->terminates &&
                   b->type == e->u8 && b->item_count == 1 && n &&
                   n->kind == NL_CHECKED_BINDING && !n->next_item && ref &&
                   ref->kind == NL_CHECKED_REF_FROM_PTR &&
                   ref->has_reference_result &&
                   !ref->reference_result.writable && tail &&
                   tail->kind == NL_CHECKED_LINK_READ && tail->type == e->u8 &&
                   tail->field.index == 1 &&
                   tail->field.access == NL_ACCESS_READ &&
                   tail->field.base == n->symbol
               ? ref
               : NULL;
}

static bool allocated_expr(Emit *e, Env *env, const NLCheckedNodeView *v,
                           Value *out)
{
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    if (v->kind == NL_CHECKED_AGGREGATE_BINDING) {
        if (v->argument_count != 2 || e->bundle == 0)
            return reject(e);
        Value bundle = {0};
        if (!expr(e, env, v->initializer, &bundle) || bundle.type != e->bundle)
            return reject(e);
        NLCheckedNodeId id = v->first_argument;
        bool seen[2] = {false, false};
        for (size_t i = 0; i < 2; ++i) {
            const NLCheckedNodeView *r = get(env, id);
            NLTypeId expected = nl_semantic_core_type(
                c, i == 0 ? NL_TYPE_ALLOCATION : NL_TYPE_STORAGE);
            if (r == NULL || r->kind != NL_CHECKED_RECEIVER ||
                r->field_index >= 2 || seen[r->field_index])
                return reject(e);
            expected = nl_semantic_core_type(
                c, r->field_index == 0 ? NL_TYPE_ALLOCATION : NL_TYPE_STORAGE);
            if (r->type != expected ||
                !add_local(e, env, r->symbol, r->type, false))
                return reject(e);
            seen[r->field_index] = true;
            if (!put(e, "%s nl_b_%zu_%zu = nl_v_%zu.%s;\n(void)nl_b_%zu_%zu;\n",
                     ctype(e, env, r->type), env->frame, r->symbol, bundle.temp,
                     r->field_index == 0 ? "allocation" : "raw", env->frame,
                     r->symbol))
                return false;
            id = r->next_argument;
        }
        out->type = e->unit;
        return id == 0 && put(e, "nl_v_%zu = (nl_backing){0};\n", bundle.temp);
    }
    if (v->kind == NL_CHECKED_LOAN_HEADER) {
        const NLCheckedLoanPlan *l = &v->loan;
        NLSemanticBindingView binder;
        NLSemanticTypeView type;
        NLSemanticBindingView db;
        NLSemanticValueView dv, reference;
        const Local *src = local(env, l->source, nl_semantic_domain_type(c));
        if (src == NULL || l->domain == 0 || l->scope == 0 ||
            l->access != NL_ACCESS_READ || !l->body_nonescape_proved ||
            !l->normal_result_forwarded || !l->prevent_lifetime_end ||
            !nl_semantic_binding_view(c, l->ref_symbol, &binder) ||
            !nl_semantic_type_view(c, binder.type, &type) ||
            type.kind != NL_TYPE_REF ||
            type.target != nl_semantic_domain_type(c) ||
            type.is_exclusive != l->is_exclusive ||
            !nl_semantic_binding_view(c, l->source, &db) ||
            !nl_semantic_value_view(c, db.value, &dv) ||
            dv.domain != l->domain ||
            !nl_semantic_value_view(c, binder.value, &reference) ||
            reference.reference.place != db.place ||
            reference.reference.scope != l->scope)
            return reject(e);
        size_t result = 0;
        if (v->type != e->unit) {
            result = ++e->temp;
            if (ctype(e, env, v->type) == NULL ||
                !put(e, "%s nl_v_%zu;\n", ctype(e, env, v->type), result))
                return reject(e);
        }
        const Env *selected = domain_heap(env, l->domain);
        if (e->two_heap) {
            const HeapLifecycle h =
                e->lifecycle[selected == NULL ? env->region_slot
                                              : selected->region_slot];
            if (h.domain_frame != src->frame || h.domain_symbol != src->symbol)
                return reject(e);
        }
        const NLCheckedNodeView *unit =
            unit_observation(e, env, v->initializer);
        /* The direct receiver's optional operation only obtains/discards a
         * root ref and returns unit. Do not admit scalar/payload bodies here.
         */
        if (direct_receiver_body(e, env) && !l->is_exclusive &&
            (!unit || v->type != e->unit ||
             l->domain != e->active_owner_call->owner_call.domain))
            return reject(e);
        Env body = {
            .artifact = env->artifact,
            .parent = env,
            .prefix = SIZE_MAX,
            .frame = ++e->frames,
            .depth = env->depth + 1,
            .backing = selected == NULL ? env->backing : selected->backing,
            .region_slot =
                selected == NULL ? env->region_slot : selected->region_slot,
            .stability_scope = l->scope,
            .stability_domain = l->domain,
            .stability_place = db.place,
            .unit_observation = unit,
            .scalar_observation = scalar_observation(e, env, v->initializer),
            .ptr_observation = ptr_copy_observation(e, env, v->initializer)};
        if (!add_local(e, &body, l->ref_symbol, binder.type, false) ||
            !put(e,
                 "{ const nl_domain *nl_b_%zu_%zu = "
                 "&nl_b_%zu_%zu;\n(void)nl_b_%zu_%zu;\n",
                 body.frame, l->ref_symbol, src->frame, src->symbol, body.frame,
                 l->ref_symbol))
            return reject(e);
        Value value = {0};
        if (!allocated_body(e, &body, v->initializer, &value) ||
            value.type != v->type)
            return reject(e);
        if (result != 0 &&
            !put(e, "nl_v_%zu = nl_v_%zu;\n", result, value.temp))
            return false;
        if (body.heap_place != 0) {
            env->heap_place = body.heap_place;
            env->heap_incarnation = body.heap_incarnation;
            env->heap_domain = body.heap_domain;
        }
        out->temp = result;
        if ((e->heap_link || body.unit_observation || body.scalar_observation ||
             body.ptr_observation) &&
            !l->is_exclusive && !put(e, "NL_HEAP_SCOPE_END(%zu);\n", l->scope))
            return false;
        return put(e, "}\n");
    }
    if (v->kind == NL_CHECKED_DOMAIN_CREATE) {
        NLSemanticValueView domain_value;
        if (!nl_semantic_value_view(c, v->results[0].value, &domain_value) ||
            domain_value.domain != v->lifetime_domain ||
            v->lifetime_domain == 0 || v->type != nl_semantic_domain_type(c) ||
            e->domains >= (e->two_heap ? 2u : 1u) || !stage(e, env, 2, 3))
            return reject(e);
        ++e->domains;
        out->temp = ++e->temp;
        return put(
            e, "nl_domain nl_v_%zu = {%zu};\nNL_HEAP_DOMAIN(nl_v_%zu.token);\n",
            out->temp, v->lifetime_domain, out->temp);
    }
    const NLCheckedNodeView *a = get(env, v->first_argument);
    if (a == NULL || a->kind != NL_CHECKED_IDENTIFIER || a->symbol == 0)
        return reject(e);
    if (v->kind == NL_CHECKED_REF_FROM_PTR) {
        if (e->qualified_unchecked && env->artifact == e->qualified_owner &&
            v == get(env, e->qualified_read.operation))
            return qualified_ref(e, env, v, out);
        const NLCheckedNodeView *st = get(env, a->next_argument);
        Value p = {0}, stable = {0};
        NLSemanticTypeView t;
        NLSemanticTypeView rt;
        NLSemanticValueView pv, rv, sv;
        NLSemanticBackingView backing;
        const bool write = v->reference_result.writable;
        const Env *target = heap(env, v);
        const bool role_lane = terminal_role_lane(e) && e->producer_calls;
        const bool role_read =
            role_lane && terminal_read_role(e, env, v, target);
        const bool observation =
            (!write && !role_read &&
             (env->unit_observation == v || env->scalar_observation == v)) ||
            env->ptr_observation == v;
        const bool direct_read = direct_receiver_body(e, env);
        if (direct_read &&
            (!e->owner_read || e->direct_receiver_reads || !observation ||
             env->unit_observation != v || !target ||
             target->region_slot != 1 ||
             v->lifetime_place != e->active_owner_call->owner_call.root ||
             v->lifetime_incarnation !=
                 e->active_owner_call->owner_call.incarnation ||
             v->lifetime_domain != e->active_owner_call->owner_call.domain))
            return reject(e);
        if ((role_lane && !role_read && !observation) ||
            (observation && (!target || target->region_slot >= 2 ||
                             e->lifecycle[target->region_slot].stage != 4)))
            return reject(e);
        if (!observation && e->reloans == 0)
            e->heap_link = write;
        if (write && e->two_heap && e->live_tail && !e->custody &&
            !e->transport && !e->no_pre_read && !e->producer_calls &&
            e->link_updates == 1 && e->reloans == 1 + e->reads &&
            !no_read_entry(e, env, v))
            return reject(e);
        if ((!e->two_heap && e->destroys != 0) ||
            (!e->transport && !role_read && !observation &&
             (e->reloans >= (e->two_heap ? 4u + (e->live_tail != 0 ? 1u : 0u) +
                                               (e->owner_read ? 1u : 0u) -
                                               (e->no_pre_read ? 2u : 0u) +
                                               e->no_read_copies
                             : e->heap_link ? 3u
                                            : 1u) ||
              (e->heap_link &&
               write !=
                   (e->custody ? e->reloans < 2
                    : e->two_heap
                        ? (e->reloans == 0 ||
                           e->reloans ==
                               (e->no_pre_read ? 1u + e->no_read_copies : 3u))
                        : e->reloans != 1)))) ||
            v->argument_count != 2 || a->value_use != NL_VALUE_COPIED ||
            a->type != e->ptr || st == NULL ||
            st->value_use != NL_VALUE_COPIED || st->next_argument != 0 ||
            !nl_semantic_type_view(c, st->type, &t) || t.kind != NL_TYPE_REF ||
            t.target != nl_semantic_domain_type(c) || t.is_exclusive ||
            !v->has_reference_result || heap(env, v) == NULL ||
            !nl_semantic_type_view(c, v->type, &rt) || rt.kind != NL_TYPE_REF ||
            rt.is_exclusive || rt.target != e->node ||
            rt.access != (write ? NL_ACCESS_WRITE : NL_ACCESS_READ) ||
            !selected_reference(env, a, &pv) ||
            !selected_reference(env, st, &sv) ||
            !nl_semantic_value_view(c, v->results[0].value, &rv) ||
            pv.dependencies != NL_DEPENDENCY_FREE || pv.reference_count != 0 ||
            sv.dependencies != NL_DEPENDENCY_FREE ||
            rv.dependencies != NL_DEPENDENCY_FREE ||
            pv.reference.provenance != NL_PROVENANCE_VALID ||
            !pv.reference.readable || (write && !pv.reference.writable) ||
            pv.reference.place != v->lifetime_place ||
            pv.reference.incarnation != v->lifetime_incarnation ||
            rv.reference.place != pv.reference.place ||
            rv.reference.incarnation != pv.reference.incarnation ||
            rv.reference.scope != env->stability_scope ||
            rv.reference.scope != sv.reference.scope ||
            sv.reference.place != env->stability_place ||
            rv.reference.scope != v->reference_result.scope ||
            v->lifetime_domain != env->stability_domain ||
            !rv.reference.readable || rv.reference.writable != write ||
            rv.reference.provenance != NL_PROVENANCE_VALID ||
            !same_reference(v->reference_result, rv.reference) ||
            !nl_semantic_backing_view(c, target == NULL ? 0 : target->backing,
                                      &backing) ||
            !backing.ordinary_read || backing.size != 24 ||
            v->lifetime_range.region != target->backing ||
            v->lifetime_range.start != 0 || v->lifetime_range.length != 24 ||
            (write && (!backing.ordinary_write || backing.alignment < 8 ||
                       v->lifetime_range.region != target->backing ||
                       v->lifetime_range.start != 0 ||
                       v->lifetime_range.length != 24)) ||
            !expr(e, env, v->first_argument, &p) ||
            !expr(e, env, a->next_argument, &stable))
            return reject(e);
        if (!observation)
            ++e->reloans;
        if (direct_read)
            ++e->direct_receiver_reads;
        if (role_read) {
            if (e->owner_calls)
                ++e->receiver_tail_reads;
            else {
                ++e->caller_tail_reads;
                e->caller_tail_read = v;
            }
        }
        out->temp = ++e->temp;
        if (e->heap_link || observation)
            return put(
                e,
                "%s nl_v_%zu = %snl_v_%zu;\n"
                "NL_HEAP_ROOT(nl_v_%zu,nl_v_%zu->token,%u,%zu,%zu,%zu);\n"
                "(void)nl_v_%zu;\n",
                ctype(e, env, v->type), out->temp, write ? "(nl_node *)" : "",
                p.temp, out->temp, stable.temp, write ? 1u : 0u,
                v->lifetime_place, v->lifetime_incarnation, rv.reference.scope,
                stable.temp);
        return put(e,
                   "const nl_node *nl_v_%zu = "
                   "nl_v_%zu;\nNL_HEAP_RELOAN(nl_v_%zu,nl_v_%zu->token);\n("
                   "void)nl_v_%zu;\n",
                   out->temp, p.temp, out->temp, stable.temp, stable.temp);
    }
    if (v->kind == NL_CHECKED_INITIALIZE) {
        const NLCheckedNodeView *n = get(env, a->next_argument),
                                *st = n == NULL ? NULL
                                                : get(env, n->next_argument);
        Value slot = {0}, node = {0}, stable = {0};
        NLSemanticTypeView t;
        NLSemanticValueView pointer, stability;
        if (!v->has_reference_result ||
            !nl_semantic_value_view(c, v->results[0].value, &pointer) ||
            !same_reference(pointer.reference, v->reference_result) ||
            pointer.reference.place != v->lifetime_place ||
            pointer.reference.incarnation != v->lifetime_incarnation ||
            pointer.reference.provenance != NL_PROVENANCE_VALID ||
            pointer.reference.scope != 0 ||
            pointer.dependencies != NL_DEPENDENCY_FREE ||
            v->argument_count != 3 || n == NULL || st == NULL ||
            st->next_argument != 0 ||
            !selected_reference(env, st, &stability) ||
            stability.reference.scope != env->stability_scope ||
            stability.reference.place != env->stability_place ||
            !nl_semantic_type_view(c, a->type, &t) || t.kind != NL_TYPE_SLOT ||
            t.target != e->node ||
            !range_value(env, env->backing, a->results[0].value) ||
            v->type != e->ptr || v->backing != env->backing ||
            v->lifetime_range.region != env->backing ||
            v->lifetime_range.length != 24 || v->lifetime_range.start != 0 ||
            v->lifetime_domain == 0 ||
            v->lifetime_domain != env->stability_domain ||
            v->lifetime_place == 0 || v->lifetime_incarnation == 0 ||
            ++e->roots > 2 || env->heap_place != 0 ||
            !expr(e, env, v->first_argument, &slot) ||
            !expr(e, env, a->next_argument, &node) || node.type != e->node ||
            !expr(e, env, n->next_argument, &stable))
            return reject(e);
        env->heap_place = v->lifetime_place;
        env->heap_incarnation = v->lifetime_incarnation;
        env->heap_domain = v->lifetime_domain;
        NLSemanticValueView initial;
        if (!nl_semantic_value_view(c, n->results[0].value, &initial) ||
            initial.field_count != 2)
            return reject(e);
        if (!e->two_heap || env->region_slot == 0)
            e->link_value = initial.fields[0];
        if (!stage(e, env, 3, 4))
            return false;
        out->temp = ++e->temp;
        return put(e,
                   "*(nl_node *)nl_v_%zu.bytes = nl_v_%zu;\nconst nl_node "
                   "*nl_v_%zu = (nl_node "
                   "*)nl_v_%zu.bytes;\nNL_HEAP_INITIALIZE(nl_v_%zu,nl_v_%zu->"
                   "token);\n(void)nl_v_%zu;\n",
                   slot.temp, node.temp, out->temp, slot.temp, out->temp,
                   stable.temp, stable.temp);
    }
    if (v->kind == NL_CHECKED_DESTROY) {
        const NLCheckedNodeView *ending = get(env, a->next_argument);
        Value p = {0};
        NLSemanticValueView pointer;
        NLSemanticTypeView ending_type;
        NLSemanticBindingView ending_binding;
        NLSemanticValueView ending_value;
        const Local *authority =
            ending == NULL ? NULL : local(env, ending->symbol, ending->type);
        if (v->argument_count != 2 || ending == NULL ||
            ending->next_argument != 0 ||
            ending->value_use != NL_VALUE_REBORROWED || authority == NULL ||
            a->type != e->ptr || heap(env, v) == NULL ||
            !selected_reference(env, a, &pointer) ||
            pointer.reference.place != v->lifetime_place ||
            pointer.reference.incarnation != v->lifetime_incarnation ||
            pointer.reference.provenance != NL_PROVENANCE_VALID ||
            v->lifetime_domain != env->stability_domain ||
            v->lifetime_range.region != heap(env, v)->backing ||
            v->lifetime_range.start != 0 || v->lifetime_range.length != 24 ||
            !range_value(env, heap(env, v)->backing, v->results[0].value) ||
            !nl_semantic_type_view(c, ending->type, &ending_type) ||
            ending_type.kind != NL_TYPE_REF || !ending_type.is_exclusive ||
            ending_type.target != nl_semantic_domain_type(c) ||
            ending_type.access != NL_ACCESS_READ ||
            !nl_semantic_binding_view(c, ending->symbol, &ending_binding) ||
            !nl_semantic_value_view(c, ending_binding.value, &ending_value) ||
            ending_value.reference.scope != env->stability_scope ||
            ending_value.reference.place != env->stability_place ||
            ending_value.dependencies != NL_DEPENDENCY_FREE ||
            (!e->two_heap && (e->link_updates != 2 || e->destroys != 0)) ||
            !stage(e, heap(env, v), 4, 5) ||
            !expr(e, env, v->first_argument, &p))
            return reject(e);
        ++e->destroys;
        out->temp = ++e->temp;
        return put(e,
                   "NL_HEAP_END(nl_v_%zu,nl_b_%zu_%zu->token);\nnl_slot "
                   "nl_v_%zu = {(unsigned char *)nl_v_%zu,24};\n",
                   p.temp, authority->frame, authority->symbol, out->temp,
                   p.temp);
    }
    if (v->kind == NL_CHECKED_INTO_SLOT || v->kind == NL_CHECKED_ERASE_SLOT) {
        Value raw = {0};
        NLSemanticTypeView t;
        NLSemanticValueView source;
        if (!nl_semantic_value_view(c, a->results[0].value, &source))
            return reject(e);
        const Env *r = region(env, source.occupancy.region);
        if (r == NULL ||
            (!e->two_heap &&
             (v->kind == NL_CHECKED_INTO_SLOT ? e->slots != 0
                                              : e->erased != 0)) ||
            !stage(e, r, v->kind == NL_CHECKED_INTO_SLOT ? 1u : 5u,
                   v->kind == NL_CHECKED_INTO_SLOT ? 2u : 6u))
            return reject(e);
        NLTypeId slot = v->kind == NL_CHECKED_INTO_SLOT ? v->type : a->type;
        if (v->argument_count != 1 || a->next_argument != 0 ||
            !nl_semantic_type_view(c, slot, &t) || t.kind != NL_TYPE_SLOT ||
            t.target != e->node ||
            !range_value(env, r->backing, a->results[0].value) ||
            !expr(e, env, v->first_argument, &raw))
            return reject(e);
        if (v->kind == NL_CHECKED_INTO_SLOT) {
            ++e->slots;
            if (e->owner_flow) {
                /* The selected original may be the outer allocation. Its
                 * checked raw operand supplies the carrier for typed use. */
                env->backing = r->backing;
                env->region_slot = r->region_slot;
            }
        } else
            ++e->erased;
        out->temp = ++e->temp;
        return put(e,
                   "%s nl_v_%zu = "
                   "{nl_v_%zu.bytes,nl_v_%zu.length};\nNL_HEAP_%s(nl_v_%zu."
                   "bytes,nl_v_%zu.length);\n",
                   ctype(e, env, v->type), out->temp, raw.temp, raw.temp,
                   v->kind == NL_CHECKED_INTO_SLOT ? "SLOT" : "RAW", out->temp,
                   out->temp);
    }
    if (v->kind == NL_CHECKED_DOMAIN_FINALIZE) {
        Value domain = {0};
        NLSemanticValueView d;
        if (!nl_semantic_value_view(c, a->results[0].value, &d))
            return reject(e);
        const Env *r = domain_heap(env, d.domain);
        if ((!e->two_heap && (e->finalized != 0 || e->destroys != 1)) ||
            !stage(e, r, 6, 7) || v->argument_count != 1 ||
            a->next_argument != 0 || a->type != nl_semantic_domain_type(c) ||
            !expr(e, env, v->first_argument, &domain))
            return reject(e);
        ++e->finalized;
        return put(e, "NL_HEAP_FINALIZE(nl_v_%zu.token);\n(void)nl_v_%zu;\n",
                   domain.temp, domain.temp);
    }
    if (v->kind == NL_CHECKED_DEALLOCATE) {
        const NLCheckedNodeView *raw = get(env, a->next_argument);
        NLSemanticValueView owner;
        Value allocation = {0}, storage = {0};
        if (v->argument_count != 2 || raw == NULL || raw->next_argument != 0 ||
            !nl_semantic_value_view(c, a->results[0].value, &owner) ||
            region(env, owner.allocation_region) == NULL ||
            !range_value(env, owner.allocation_region, raw->results[0].value) ||
            (!e->two_heap && (e->destroys != 1 || e->releases != 0)) ||
            !release_stage(e, region(env, owner.allocation_region)) ||
            !expr(e, env, v->first_argument, &allocation) ||
            !expr(e, env, a->next_argument, &storage))
            return reject(e);
        ++e->releases;
        return put(e,
                   "NL_HEAP_RELEASE(nl_v_%zu.handle,nl_v_%zu.bytes,nl_v_%zu."
                   "length);\nfree(nl_v_%zu.handle);\nnl_v_%zu.handle=NULL;"
                   "\nnl_v_%zu.bytes=NULL;\n(void)nl_v_%zu;\n",
                   allocation.temp, storage.temp, storage.temp, allocation.temp,
                   allocation.temp, storage.temp, storage.temp);
    }
    return reject(e);
}

/* Exact direct-result or source-certified whole-local producer body. Its
 * scope/relational certificate is checked
 * first; this traversal validates each actual operand and emits in checked
 * source order. It is deliberately not a general aggregate/return backend. */
/* Consume the checked producer actuals in source order. The keep-side
 * lifecycle handoff and native observations are shared with the older mixed
 * H/Copy consumer. Only the body result uses the transport walker. */
static bool producer_actuals(Emit *e, Env *env, const NLCheckedNodeView *v,
                             Value args[4], const Local *donors[4])
{
    NLCheckedNodeId arg = v->first_argument;
    for (size_t i = 0; i < 4; ++i) {
        const NLCheckedNodeView *a = get(env, arg);
        if (!a || a->result_count != 1 ||
            a->results[0].value != v->producer.inputs[i])
            return reject(e);
        if (i == 0) {
            if (a->kind != NL_CHECKED_FIELD_REF ||
                a->field.child != v->producer.head.child ||
                a->field.parent != v->producer.head.parent ||
                !a->reference_result.scope)
                return reject(e);
        } else {
            if (a->kind != NL_CHECKED_IDENTIFIER ||
                a->symbol != v->producer.donor[i])
                return reject(e);
            donors[i] = local(env, a->symbol, a->type);
        }
        if (!expr(e, env, arg, &args[i]))
            return false;
        arg = a->next_argument;
    }
    return arg == 0 && donors[2] && donors[3];
}

static bool producer_header(Emit *e, Env *callee, const NLCheckedNodeView *v,
                            const Value args[4])
{
    if (!put(e, "static nl_live_tail nl_producer_%zu(", v->function))
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (!put(e, "%s%s nl_b_%zu_%zu", i == 0 ? "" : ",",
                 ctype(e, callee, args[i].type), callee->frame,
                 v->producer.parameters[i]))
            return false;
    return put(e,
               ") {\n"
               "NL_LIVE_ENTER(nl_b_%zu_%zu,nl_b_%zu_%zu,nl_b_%zu_%zu."
               "handle,nl_b_%zu_%zu.token);\n",
               callee->frame, v->producer.parameters[0], callee->frame,
               v->producer.parameters[1], callee->frame,
               v->producer.parameters[2], callee->frame,
               v->producer.parameters[3]);
}

static bool producer_invoke(Emit *e, const NLCheckedNodeView *v,
                            const Value args[4], const Local *const donors[4],
                            Value *out)
{
    *out = (Value){.type = v->type, .temp = ++e->temp};
    return put(e,
               "NL_LIVE_SEND(nl_v_%zu,nl_v_%zu.handle,nl_v_%zu.token,&nl_b_%zu_"
               "%zu,&nl_b_%zu_%zu);\n"
               "nl_live_tail nl_v_%zu = "
               "nl_producer_%zu(nl_v_%zu,nl_v_%zu,nl_v_%zu,nl_v_%zu);\n"
               "NL_LIVE_RECEIVE(nl_v_%zu,&nl_b_%zu_%zu,&nl_b_%zu_%zu);\n",
               args[1].temp, args[2].temp, args[3].temp, donors[2]->frame,
               donors[2]->symbol, donors[3]->frame, donors[3]->symbol,
               out->temp, v->function, args[0].temp, args[1].temp, args[2].temp,
               args[3].temp, out->temp, donors[2]->frame, donors[2]->symbol,
               donors[3]->frame, donors[3]->symbol);
}

static bool transport_detach(Emit *e, Env *env, const NLCheckedNodeView *v,
                             Value *out)
{
    const NLCheckedNodeView *call = env->producer_change;
    const NLCheckedNodeView *ref = get(env, v->first_argument);
    const NLCheckedNodeView *none = ref ? get(env, ref->next_argument) : NULL;
    const NLCheckedField field = v->field, issued = call->producer.head;
    NLSemanticValueView projected;
    if (e->link_updates != 1 || v->argument_count != 2 ||
        v->type != e->option || !field.present || field.nominal != e->node ||
        field.index || !field.dependency_compatible ||
        field.access != NL_ACCESS_WRITE || field.parent != issued.parent ||
        field.child != issued.child ||
        field.parent_incarnation != issued.parent_incarnation ||
        field.child_incarnation != issued.child_incarnation ||
        field.parent_fact != e->root_fact || field.child_fact != e->link_fact ||
        field.old_value != e->link_value ||
        field.old_value != call->producer.head_before ||
        field.new_value != call->producer.head_after ||
        field.child_post_fact != call->producer.head_after_fact ||
        field.child_post_fact == field.child_fact || !field.parent_post_fact ||
        field.parent_post_fact == field.parent_fact ||
        field.payload_occurrence != e->occurrence ||
        field.post_payload_occurrence || v->result_count != 1 ||
        v->results[0].value != field.old_value || !ref ||
        ref->kind != NL_CHECKED_IDENTIFIER ||
        ref->value_use != NL_VALUE_COPIED ||
        !selected_reference(env, ref, &projected) ||
        projected.reference.place != field.child ||
        projected.reference.incarnation != field.child_incarnation ||
        !projected.reference.writable || !none || none->next_argument ||
        none->kind != NL_CHECKED_SUM_CONSTRUCTOR || none->variant != 1 ||
        none->result_count != 1 || none->results[0].value != field.new_value)
        return reject(e);
    Value pointer = {0}, replacement = {0};
    if (!expr(e, env, v->first_argument, &pointer) ||
        !expr(e, env, ref->next_argument, &replacement) ||
        replacement.type != e->option)
        return reject(e);
    e->link_value = field.new_value;
    e->root_fact = field.parent_post_fact;
    e->link_fact = field.child_post_fact;
    e->occurrence = 0;
    ++e->link_updates;
    out->temp = ++e->temp;
    return put(e,
               "nl_node_option nl_v_%zu = *nl_v_%zu;\n*nl_v_%zu = nl_v_%zu;\n"
               "NL_HEAP_CHANGE(nl_v_%zu,&nl_v_%zu,2);\n",
               out->temp, pointer.temp, pointer.temp, replacement.temp,
               pointer.temp, out->temp);
}

static bool transport_constructor(Emit *e, Env *env, const NLCheckedNodeView *v,
                                  Value *out)
{
    const NLCheckedNodeView *call = env->producer_change;
    NLSemanticValueView package;
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    if (!call || v->type != call->type || e->link_updates != 2 ||
        v->result_count != 1 || v->results[0].value != call->producer.result ||
        !nl_semantic_value_view(c, v->results[0].value, &package) ||
        package.type != v->type || package.field_count != v->argument_count)
        return reject(e);
    size_t fields[NL_SEMANTIC_MAX_FIELDS] = {0};
    NLCheckedNodeId item = v->first_argument;
    for (size_t i = 0; i < v->argument_count; ++i) {
        const NLCheckedNodeView *n = get(env, item);
        NLAggregateField member;
        Value value = {0};
        const NLCheckedNodeView *init = n ? get(env, n->initializer) : NULL;
        if (!n || n->kind != NL_CHECKED_AGGREGATE_FIELD ||
            n->field_index >= package.field_count || fields[n->field_index] ||
            !nl_semantic_aggregate_field_view(c, v->type, n->field_index,
                                              &member) ||
            !init || init->result_count != 1 ||
            init->results[0].value != package.fields[n->field_index] ||
            !expr(e, env, n->initializer, &value) || value.type != member.type)
            return reject(e);
        fields[n->field_index] = value.temp;
        item = n->next_argument;
    }
    out->temp = ++e->temp;
    if (item || !put(e, "%s nl_v_%zu = {", ctype(e, env, v->type), out->temp))
        return reject(e);
    for (size_t i = 0; i < v->argument_count; ++i)
        if (!put(e, "%snl_v_%zu", i ? "," : "", fields[i]))
            return false;
    return put(e, "};\n");
}

static bool transport_producer(Emit *e, Env *env, NLCheckedNodeId id,
                               const NLCheckedNodeView *v, Value *out)
{
    const Env *tail = region(env, v->producer.range.region);
    const NLCheckedFragment *body = nl_checked_call_body(env->artifact, id);
    if (!body || v->type != e->live_tail || e->producer_calls || !tail ||
        tail->region_slot != 1 || e->lifecycle[1].stage != 4 ||
        tail->heap_place != v->producer.root ||
        tail->heap_incarnation != v->producer.incarnation ||
        tail->heap_domain != v->producer.domain || e->link_updates != 1 ||
        !producer_status(e, nl_producer_validate(env->artifact, id, true)))
        return reject(e);
    Value args[4] = {0}, result = {0};
    const Local *donors[4] = {0};
    if (!producer_actuals(e, env, v, args, donors))
        return reject(e);
    Env callee = {.artifact = body,
                  .producer_change = v,
                  .frame = ++e->frames,
                  .backing = tail->backing,
                  .region_slot = tail->region_slot,
                  .heap_place = tail->heap_place,
                  .heap_incarnation = tail->heap_incarnation,
                  .heap_domain = tail->heap_domain};
    for (size_t i = 0; i < 4; ++i)
        if (!add_local(e, &callee, v->producer.parameters[i], args[i].type,
                       false))
            return false;
    e->producer = malloc(C_BYTES);
    if (!e->producer) {
        e->status = NL_NODE_C_OUT_OF_MEMORY;
        return false;
    }
    char *main_text = e->text;
    size_t main_used = e->used;
    e->text = e->producer;
    e->used = 0;
    ++e->producer_calls;
    const bool emitted =
        producer_header(e, &callee, v, args) &&
        transport_result(e, &callee, v->results[0], &result) &&
        e->link_updates == 2 && !e->lifecycle[1].owner_symbol &&
        !e->lifecycle[1].domain_symbol &&
        put(e, "NL_LIVE_RETURN(nl_v_%zu);\nreturn nl_v_%zu;\n}\n", result.temp,
            result.temp);
    e->producer_used = e->used;
    e->text = main_text;
    e->used = main_used;
    NLSemanticValueView package;
    if (!emitted ||
        !nl_semantic_value_view(nl_checked_producer_return(env->artifact, id),
                                v->producer.result, &package))
        return reject(e);
    for (size_t i = 0; i < package.field_count; ++i)
        e->returned_members[i] = package.fields[i];
    e->producer_issuer = env->artifact;
    e->producer_node = id;
    /* Discover the same-original profile in the producer's sealed fragment
     * before emitting its receivers. Each move still checks the consumed
     * donor place and its fresh receiver in this world. */
    if (e->transport_if)
        for (NLCheckedNodeId site = 1;
             site <= nl_checked_node_count(env->artifact); ++site)
            if (same_live_tail_edges(env, site, get(env, site),
                                     v->results[0])) {
                e->same_live_tail = v->results[0];
                break;
            }
    return producer_invoke(e, v, args, donors, out);
}

static bool producer_call(Emit *e, Env *env, NLCheckedNodeId id,
                          const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedFragment *f = nl_checked_call_body(env->artifact, id);
    const NLCheckedNodeView *body = nl_checked_node_view(f, nl_checked_root(f));
    const Env *tail = region(env, v->producer.range.region);
    if (!e->two_heap || e->live_tail == 0 || v->type != e->live_tail ||
        e->producer_calls != 0 || e->owner_calls != 0 ||
        !producer_status(e, nl_producer_validate(env->artifact, id, true)) ||
        !v->producer.head.dependency_compatible || tail == NULL ||
        tail->region_slot != 1 || e->lifecycle[1].stage != 4 ||
        tail->heap_place != v->producer.root ||
        tail->heap_incarnation != v->producer.incarnation ||
        tail->heap_domain != v->producer.domain || e->link_updates != 1 ||
        e->reloans != (e->custody       ? 2u
                       : e->no_pre_read ? 2u + e->no_read_copies
                                        : 4u) ||
        e->reads != (e->custody       ? 0u
                     : e->no_pre_read ? e->no_read_copies
                                      : 1u) ||
        e->projections != (e->custody       ? 1u
                           : e->no_pre_read ? 1u + e->no_read_copies
                                            : 2u) ||
        body == NULL || body->kind != NL_CHECKED_BLOCK || !body->terminates ||
        (body->item_count != 2 && body->item_count != 3) || body->tail != 0 ||
        body->returned.type != e->live_tail ||
        body->returned.value != v->producer.result)
        return reject(e);
    const NLCheckedNodeView *binding =
        nl_checked_node_view(f, body->first_item);
    NLProducerLocalReturnView local_return = {0};
    const bool local_result = body->item_count == 3;
    if (e->no_pre_read &&
        ((!e->scalar_issued && !e->copy_after_match &&
          !(e->current && e->current->post_count) && !local_result) ||
         e->no_read_issuer != env->artifact || e->no_read_call != id))
        return reject(e);
    if (local_result &&
        (!nl_checked_producer_local_return_view(env->artifact, id,
                                                &local_return) ||
         !producer_status(e, nl_producer_local_return_validate(
                                 env->artifact, id, &local_return))))
        return reject(e);
    const NLCheckedNodeView *ret =
        local_result      ? nl_checked_node_view(f, local_return.return_node)
        : binding == NULL ? NULL
                          : nl_checked_node_view(f, binding->next_item);
    const NLCheckedNodeView *replace =
        binding == NULL ? NULL : nl_checked_node_view(f, binding->initializer);
    const NLCheckedNodeView *aggregate =
        local_result  ? nl_checked_node_view(f, local_return.construction)
        : ret == NULL ? NULL
                      : nl_checked_node_view(f, ret->initializer);
    if (binding == NULL || binding->kind != NL_CHECKED_BINDING ||
        binding->argument_count != 1 || ret == NULL ||
        ret->kind != NL_CHECKED_RETURN || !ret->terminates ||
        ret->next_item != 0 || ret->returned.type != e->live_tail ||
        ret->returned.value != v->producer.result || replace == NULL ||
        replace->kind != NL_CHECKED_REPLACE || replace->argument_count != 2 ||
        replace->type != e->option || replace->result_count != 1 ||
        aggregate == NULL || aggregate->kind != NL_CHECKED_AGGREGATE ||
        aggregate->type != e->live_tail || aggregate->argument_count != 3 ||
        aggregate->result_count != 1 ||
        aggregate->results[0].value != v->producer.result)
        return reject(e);
    const NLCheckedNodeView *receiver =
        nl_checked_node_view(f, binding->first_argument);
    if (receiver == NULL || receiver->kind != NL_CHECKED_RECEIVER ||
        receiver->symbol != binding->symbol || receiver->type != e->option ||
        receiver->next_argument != 0 || binding->type != e->unit)
        return reject(e);
    NLSemanticValueView package;
    if (!nl_semantic_value_view(nl_checked_producer_return(env->artifact, id),
                                v->producer.result, &package) ||
        package.field_count != 3)
        return reject(e);
    const NLCheckedNodeView *ref =
        nl_checked_node_view(f, replace->first_argument);
    const NLCheckedNodeView *none =
        ref == NULL ? NULL : nl_checked_node_view(f, ref->next_argument);
    const NLCheckedField field = replace->field;
    if (ref == NULL || ref->kind != NL_CHECKED_IDENTIFIER ||
        ref->symbol != v->producer.parameters[0] ||
        ref->value_use != NL_VALUE_COPIED || none == NULL ||
        none->kind != NL_CHECKED_SUM_CONSTRUCTOR || none->variant != 1 ||
        none->type != e->option || none->next_argument != 0 || !field.present ||
        !field.dependency_compatible || field.nominal != e->node ||
        field.type != e->option || field.index != 0 ||
        field.access != NL_ACCESS_WRITE ||
        field.parent != v->producer.head.parent ||
        field.child != v->producer.head.child ||
        field.parent_incarnation != v->producer.head.parent_incarnation ||
        field.child_incarnation != v->producer.head.child_incarnation ||
        field.parent_fact != e->root_fact || field.child_fact != e->link_fact ||
        field.old_value != e->link_value ||
        field.old_value != v->producer.head_before ||
        field.child_fact != v->producer.head_before_fact ||
        field.new_value != v->producer.head_after ||
        field.child_post_fact != v->producer.head_after_fact ||
        field.parent_post_fact == 0 ||
        field.parent_post_fact == field.parent_fact ||
        field.child_post_fact == field.child_fact ||
        field.payload_occurrence != e->occurrence ||
        field.post_payload_occurrence != 0 ||
        replace->results[0].value != field.old_value ||
        none->result_count != 1 || none->results[0].value != field.new_value)
        return reject(e);
    Value args[4] = {0};
    const Local *donors[4] = {0};
    if (!producer_actuals(e, env, v, args, donors) ||
        e->projections != (e->custody       ? 2u
                           : e->no_pre_read ? 2u + e->no_read_copies
                                            : 3u))
        return reject(e);
    Env callee = {.artifact = f,
                  .frame = ++e->frames,
                  .backing = tail->backing,
                  .region_slot = 1,
                  .heap_place = tail->heap_place,
                  .heap_incarnation = tail->heap_incarnation,
                  .heap_domain = tail->heap_domain};
    for (size_t i = 0; i < 4; ++i)
        if (!add_local(e, &callee, v->producer.parameters[i], args[i].type,
                       false))
            return false;
    e->producer = malloc(C_BYTES);
    if (e->producer == NULL) {
        e->status = NL_NODE_C_OUT_OF_MEMORY;
        return false;
    }
    char *main_text = e->text;
    size_t main_used = e->used;
    e->text = e->producer;
    e->used = 0;
    ++e->producer_calls;
    bool ok = producer_header(e, &callee, v, args);
    Value projected = {0}, replacement = {0};
    NLSemanticValueView selected, input;
    if (ok)
        ok =
            selected_reference(&callee, ref, &selected) &&
            nl_semantic_value_view(nl_checked_producer_entry(env->artifact, id),
                                   v->producer.inputs[0], &input) &&
            same_reference(selected.reference, input.reference) &&
            expr(e, &callee, replace->first_argument, &projected) &&
            expr(e, &callee, ref->next_argument, &replacement);
    size_t old = ++e->temp;
    if (ok)
        ok = put(e,
                 "nl_node_option nl_v_%zu = *nl_v_%zu;\n*nl_v_%zu = nl_v_%zu;\n"
                 "NL_HEAP_CHANGE(nl_v_%zu,&nl_v_%zu,2);\n(void)nl_v_%zu;\n",
                 old, projected.temp, projected.temp, replacement.temp,
                 projected.temp, old, old);
    Value values[3] = {0};
    bool seen[3] = {false, false, false};
    NLCheckedNodeId item = aggregate->first_argument;
    for (size_t i = 0; ok && i < 3; ++i) {
        const NLCheckedNodeView *field_node = nl_checked_node_view(f, item);
        const NLCheckedNodeView *a =
            field_node == NULL
                ? NULL
                : nl_checked_node_view(f, field_node->initializer);
        if (field_node == NULL ||
            field_node->kind != NL_CHECKED_AGGREGATE_FIELD ||
            field_node->field_index >= 3 || seen[field_node->field_index] ||
            a == NULL || a->kind != NL_CHECKED_IDENTIFIER ||
            a->symbol != v->producer.parameters[field_node->field_index + 1] ||
            a->result_count != 1 ||
            a->results[0].value != package.fields[field_node->field_index] ||
            field_node->type != a->type ||
            a->type != args[field_node->field_index + 1].type) {
            ok = reject(e);
            break;
        }
        seen[field_node->field_index] = true;
        ok = expr(e, &callee, field_node->initializer,
                  &values[field_node->field_index]);
        item = field_node->next_argument;
    }
    size_t packed = ++e->temp;
    if (ok)
        ok = item == 0 &&
             put(e, "nl_live_tail nl_v_%zu = {nl_v_%zu,nl_v_%zu,nl_v_%zu};\n",
                 packed, values[0].temp, values[1].temp, values[2].temp);
    if (ok && local_result) {
        /* The checked constructor is bound, then consumed at the issued
         * RETURN use. Only packet carriers move; the original H stays put. */
        size_t result = ++e->temp;
        ok = put(e,
                 "nl_live_tail nl_b_%zu_%zu = nl_v_%zu;\n"
                 "nl_v_%zu = (nl_live_tail){0};\n",
                 callee.frame, local_return.local, packed, packed);
        if (ok && e->copy_type)
            ok = put(e, "NL_MIXED_OWNER_LOCAL(&nl_b_%zu_%zu);\n", callee.frame,
                     local_return.local);
        if (ok)
            ok = put(e,
                     "nl_live_tail nl_v_%zu = nl_b_%zu_%zu;\n"
                     "nl_b_%zu_%zu = (nl_live_tail){0};\n",
                     result, callee.frame, local_return.local, callee.frame,
                     local_return.local);
        packed = result;
    }
    if (ok)
        ok = put(e, "NL_LIVE_RETURN(nl_v_%zu);\nreturn nl_v_%zu;\n}\n", packed,
                 packed);
    e->producer_used = e->used;
    e->text = main_text;
    e->used = main_used;
    if (!ok)
        return reject(e);
    for (size_t i = 0; i < 3; ++i)
        e->returned_members[i] = package.fields[i];
    e->producer_issuer = env->artifact;
    e->producer_node = id;
    e->link_value = field.new_value;
    e->root_fact = field.parent_post_fact;
    e->link_fact = field.child_post_fact;
    e->occurrence = 0;
    ++e->link_updates;
    return producer_invoke(e, v, args, donors, out);
}
/* Consume an existing source-issued returned packet through exactly one
 * ordinary caller local. These are backend carrier checks, not an issuer or
 * reconstruction of ownership from numeric IDs. */
static bool live_binding(Emit *e, Env *env, const NLCheckedNodeView *v,
                         Value value)
{
    const NLCheckedFragment *f = env->artifact;
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *loan = get(env, v->initializer),
                            *body = loan ? get(env, loan->initializer) : NULL,
                            *call = get(env, e->producer_node);
    NLSemanticBindingView binding;
    NLSemanticValueView packet;
    NLSemanticTypeView type;
    if (!e->copy_type || e->custody || e->pending_live ||
        e->producer_calls != 1 || e->producer_issuer != f ||
        value.type != e->live_tail || !loan ||
        loan->kind != NL_CHECKED_LOAN_HEADER || loan->type != e->live_tail ||
        !loan->loan.body_nonescape_proved ||
        !loan->loan.normal_result_forwarded || loan->result_count != 1 ||
        !body || body->kind != NL_CHECKED_BLOCK ||
        body->tail != e->producer_node || !call ||
        !call->producer.entry_proved ||
        !producer_status(e, nl_producer_validate(f, e->producer_node, true)) ||
        loan->results[0].value != call->producer.result ||
        !nl_semantic_binding_view(c, v->symbol, &binding) ||
        binding.availability != NL_CONSUMED || binding.type != e->live_tail ||
        binding.value != call->producer.result ||
        !nl_semantic_type_view(c, binding.type, &type) || type.is_copy ||
        type.is_discardable ||
        !nl_semantic_value_view(c, binding.value, &packet) ||
        packet.type != e->live_tail || packet.field_count != 3 ||
        memcmp(packet.fields, e->returned_members,
               sizeof(e->returned_members)) ||
        e->lifecycle[1].stage != 4 || e->lifecycle[1].owner_symbol ||
        e->lifecycle[1].domain_symbol)
        return reject(e);
    size_t uses = 0, destructures = 0;
    NLCheckedNodeId use = 0;
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *n = get(env, i);
        if (n->kind == NL_CHECKED_IDENTIFIER && n->symbol == v->symbol) {
            if (n->type != e->live_tail || n->value_use != NL_VALUE_CONSUMED ||
                n->result_count != 1 || n->results[0].value != binding.value)
                return reject(e);
            ++uses;
            use = i;
        }
    }
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *n = get(env, i);
        if (n->kind == NL_CHECKED_AGGREGATE_BINDING && n->initializer == use &&
            n->argument_count == 3)
            ++destructures;
    }
    if (uses != 1 || destructures != 1)
        return reject(e);
    e->pending_live = v->symbol;
    e->pending_frame = env->frame;
    e->pending_value = binding.value;
    if (!put(e,
             "nl_live_tail nl_b_%zu_%zu = nl_v_%zu;\n"
             "nl_v_%zu = (nl_live_tail){0};\n"
             "NL_NODE_BIND(%zu,%zu,4,&nl_b_%zu_%zu);\n",
             env->frame, v->symbol, value.temp, value.temp, env->frame,
             v->symbol, env->frame, v->symbol))
        return false;
    return true;
}
static bool live_destructure(Emit *e, Env *env, const NLCheckedNodeView *v,
                             Value *out)
{
    const NLCheckedNodeView *init = get(env, v->initializer);
    const bool held = e->copy_type && !e->custody && init &&
                      init->kind == NL_CHECKED_IDENTIFIER &&
                      init->type == e->live_tail;
    if (v->argument_count != 3 ||
        (held ? (e->custody || !e->pending_live || e->producer_calls != 1 ||
                 e->producer_issuer != env->artifact ||
                 init->symbol != e->pending_live)
              : (e->custody ? (!e->custody_authorized || e->producer_calls != 1)
                            : e->producer_calls != 0)))
        return reject(e);
    Value package = {0};
    e->taking_live = held;
    const bool evaluated = expr(e, env, v->initializer, &package);
    e->taking_live = false;
    if (!evaluated || package.type != e->live_tail || e->producer_calls != 1 ||
        e->pending_live)
        return reject(e);
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    const NLTypeId types[3] = {e->ptr,
                               nl_semantic_core_type(c, NL_TYPE_ALLOCATION),
                               nl_semantic_domain_type(c)};
    const char *members[3] = {"ptr", "allocation", "domain"};
    bool seen[3] = {false, false, false};
    NLCheckedNodeId id = v->first_argument;
    for (size_t i = 0; i < 3; ++i) {
        const NLCheckedNodeView *r = get(env, id);
        if (r == NULL || r->kind != NL_CHECKED_RECEIVER ||
            r->field_index >= 3 || seen[r->field_index] ||
            r->type != types[r->field_index] ||
            !add_local(e, env, r->symbol, r->type, false))
            return reject(e);
        NLSemanticBindingView binding;
        if (!nl_semantic_binding_view(c, r->symbol, &binding) ||
            binding.value != e->returned_members[r->field_index])
            return reject(e);
        seen[r->field_index] = true;
        if (!put(e, "%s nl_b_%zu_%zu = nl_v_%zu.%s;\n(void)nl_b_%zu_%zu;\n",
                 ctype(e, env, r->type), env->frame, r->symbol, package.temp,
                 members[r->field_index], env->frame, r->symbol))
            return false;
        id = r->next_argument;
    }
    out->type = e->unit;
    return id == 0 && put(e, "nl_v_%zu = (nl_live_tail){0};\n", package.temp);
}

/* This gate consumes only the existing §18.1a proof. A separate parameter
 * placement never supplies a heap root or an allocation handle. */
static bool owner_evidence(Emit *e, Env *env, NLCheckedNodeId id,
                           const NLCheckedNodeView *v, const Env **target)
{
    const NLSemanticContext *post = nl_checked_context(env->artifact),
                            *entry = nl_checked_owner_entry(env->artifact, id);
    const NLCheckedFragment *body = nl_checked_call_body(env->artifact, id);
    NLTypedOwnerDefinition definition;
    NLSemanticSnapshot snap;
    NLSemanticPlaceView before, after;
    NLSemanticBackingView r, dead_r;
    NLSemanticDomainView d, dead_d;
    const Env *h = region(env, v->owner_call.range.region);
    const bool direct = e->direct_h &&
                        e->direct_receiver_issuer == env->artifact &&
                        e->direct_receiver_call == id;
    const bool topology_bad =
        e->transport ? e->link_updates != 2
        : direct
            ? (e->lifecycle[0].stage != 4 || e->direct_payload_reads != 1 ||
               e->reloans || e->link_updates || e->projections || e->reads ||
               e->producer_calls || e->live_tail || e->custody ||
               e->direct_receiver_reads)
            : ((terminal_role_lane(e)
                    ? !terminal_sequence(e, env, v)
                    : e->reloans != (e->custody
                                         ? 2u
                                         : 4u + (e->live_tail != 0 ? 1u : 0u) -
                                               (e->no_pre_read ? 2u : 0u) +
                                               e->no_read_copies)) ||
               e->link_updates != 2 ||
               e->projections != (e->custody       ? 2u
                                  : e->no_pre_read ? 2u + e->no_read_copies
                                                   : 3u) ||
               e->reads != (e->custody       ? 0u
                            : e->no_pre_read ? e->no_read_copies
                                             : 1u));
    if (!e->two_heap || e->pending_live || e->owner_calls != 0 ||
        e->allocations != 2 || (e->direct_h && !direct) || topology_bad ||
        h == NULL || h->region_slot != 1 ||
        v->kind != NL_CHECKED_REGISTERED_CALL || !v->body_backed ||
        v->argument_count != 3 || v->type != e->unit || v->result_count != 0 ||
        !v->owner_call.entry_proved || !v->owner_call.post_proved ||
        entry == NULL || body == NULL || nl_checked_context(body) != post ||
        !nl_semantic_function_applicability(post, v->function, &definition) ||
        !definition.definition_checked || definition.target != e->node ||
        definition.requirements != NL_OWNER_ALL_REQUIREMENTS ||
        definition.step_count < 4 || definition.step_count > 5 ||
        definition.definition_checked !=
            v->owner_call.definition.definition_checked ||
        definition.target != v->owner_call.definition.target ||
        definition.requirements != v->owner_call.definition.requirements ||
        definition.step_count != v->owner_call.definition.step_count ||
        h->heap_place != v->owner_call.root ||
        h->heap_incarnation != v->owner_call.incarnation ||
        h->heap_domain != v->owner_call.domain ||
        v->owner_call.range.start != 0 || v->owner_call.range.length != 24 ||
        e->lifecycle[1].stage != 4 || !nl_semantic_snapshot(entry, &snap) ||
        !nl_semantic_place_view(entry, h->heap_place, &before) ||
        !before.live || !before.independent_root || before.type != e->node ||
        before.parent_aggregate != 0 || before.parent_sum != 0 ||
        before.incarnation != h->heap_incarnation ||
        before.governing_domain != h->heap_domain ||
        before.current_value == 0 || before.current_fact == 0 ||
        before.placement.region != h->backing || before.placement.start != 0 ||
        before.placement.length != 24 ||
        !nl_semantic_place_view(post, h->heap_place, &after) || after.live ||
        after.incarnation != before.incarnation || after.current_value != 0 ||
        after.current_fact != 0 || after.placement.region != 0 ||
        after.governing_domain != 0 ||
        !nl_semantic_backing_view(entry, h->backing, &r) || !r.live ||
        r.size != 24 || r.alignment < 8 || !r.ordinary_read ||
        !r.ordinary_write ||
        !nl_semantic_backing_view(post, h->backing, &dead_r) || dead_r.live ||
        !nl_semantic_domain_view(entry, h->heap_domain, &d) || !d.live ||
        d.value != v->owner_call.inputs[2] ||
        !nl_semantic_domain_view(post, h->heap_domain, &dead_d) || dead_d.live)
        return reject(e);
    for (size_t i = 0; i < definition.step_count; ++i)
        if (definition.steps[i] !=
                (NLTypedOwnerStep)(i + (definition.step_count == 4)) ||
            definition.steps[i] != v->owner_call.definition.steps[i])
            return reject(e);
    /* This closed backend requires all source loans ended at transfer. An
     * unsupported surviving unrelated loan is not a new language error. */
    for (NLScopeId s = 1; s <= snap.scopes; ++s) {
        NLSemanticScopeView scope;
        if (!nl_semantic_scope_view(entry, s, &scope) || scope.active)
            return reject(e);
    }
    size_t roots = 0;
    for (NLPlaceId p = 1; p <= snap.places; ++p) {
        NLSemanticPlaceView place;
        if (!nl_semantic_place_view(entry, p, &place))
            return reject(e);
        if (place.live && place.placement.region == h->backing) {
            if (p != h->heap_place)
                return reject(e);
            ++roots;
        }
        if (place.live && place.independent_root &&
            place.governing_domain == h->heap_domain && p != h->heap_place)
            return reject(e);
    }
    if (roots != 1)
        return reject(e);
    for (NLValueId i = 1; i <= snap.values; ++i) {
        NLSemanticValueView value;
        if (!nl_semantic_value_view(entry, i, &value))
            return reject(e);
        if (value.carrier == NL_CARRIER_ENDED)
            continue;
        if (value.dependencies != NL_DEPENDENCY_FREE ||
            value.value_dependency_count != 0 ||
            value.occupancy.region == h->backing ||
            (value.allocation_region == h->backing &&
             i != v->owner_call.inputs[1]) ||
            (value.domain == h->heap_domain && i != v->owner_call.inputs[2]))
            return reject(e);
    }
    const NLTypeId types[] = {e->ptr,
                              nl_semantic_core_type(post, NL_TYPE_ALLOCATION),
                              nl_semantic_domain_type(post)};
    NLCheckedNodeId arg_id = v->first_argument;
    for (size_t i = 0; i < 3; ++i) {
        const NLCheckedNodeView *arg = get(env, arg_id);
        NLSemanticBindingView donor, parameter;
        NLSemanticValueView a, b;
        if (arg == NULL || arg->kind != NL_CHECKED_IDENTIFIER ||
            arg->type != types[i] || arg->symbol != v->owner_call.donor[i] ||
            arg->result_count != 1 ||
            arg->results[0].value != v->owner_call.inputs[i] ||
            arg->results[0].type != types[i] ||
            arg->value_use != (i == 0 ? NL_VALUE_COPIED : NL_VALUE_CONSUMED) ||
            local(env, arg->symbol, arg->type) == NULL ||
            v->owner_call.parameters[i] <= snap.bindings ||
            !nl_semantic_binding_view(entry, arg->symbol, &donor) ||
            donor.type != types[i] ||
            !nl_semantic_binding_view(post, v->owner_call.parameters[i],
                                      &parameter) ||
            parameter.type != types[i] ||
            parameter.value != v->owner_call.inputs[i] ||
            parameter.place == donor.place ||
            parameter.place == h->heap_place ||
            !nl_semantic_value_view(entry, v->owner_call.inputs[i], &a) ||
            a.type != types[i] ||
            !nl_semantic_value_view(post, parameter.value, &b) ||
            b.type != types[i] || a.dependencies != NL_DEPENDENCY_FREE ||
            a.value_dependency_count != 0 ||
            b.dependencies != NL_DEPENDENCY_FREE ||
            b.value_dependency_count != 0)
            return reject(e);
        if (i == 0) {
            NLSemanticValueView original;
            if (!selected_reference(env, arg, &original) ||
                !same_reference(a.reference, b.reference) ||
                a.reference_count != 0 || a.reference.place != h->heap_place ||
                a.reference.incarnation != h->heap_incarnation ||
                a.reference.provenance != NL_PROVENANCE_VALID ||
                !a.reference.readable || a.reference.scope != 0 ||
                a.reference.occurrence_dependency != 0)
                return reject(e);
        } else if (donor.availability != NL_CONSUMED ||
                   parameter.availability != NL_CONSUMED ||
                   donor.value != v->owner_call.inputs[i] ||
                   a.carrier != NL_CARRIER_LOOSE ||
                   b.carrier != NL_CARRIER_ENDED ||
                   (i == 1 ? (a.allocation_region != h->backing ||
                              b.allocation_region != h->backing)
                           : (a.domain != h->heap_domain ||
                              b.domain != h->heap_domain)))
            return reject(e);
        arg_id = arg->next_argument;
    }
    if (arg_id != 0)
        return reject(e);
    *target = h;
    return true;
}
static bool owner_call(Emit *e, Env *env, NLCheckedNodeId id,
                       const NLCheckedNodeView *v, Value *out)
{
    const Env *target = NULL;
    if (!owner_evidence(e, env, id, v, &target))
        return false;
    const Local *donors[3];
    Value args[3] = {0};
    NLCheckedNodeId arg = v->first_argument;
    for (size_t i = 0; i < 3; ++i) {
        const NLCheckedNodeView *a = get(env, arg);
        donors[i] = local(env, a->symbol, a->type);
        if (!expr(e, env, arg, &args[i]))
            return false;
        arg = a->next_argument;
    }
    const HeapLifecycle head = e->lifecycle[0];
    const NLCheckedFragment *body = nl_checked_call_body(env->artifact, id);
    Env receiver = {.artifact = body,
                    .unit_function_body =
                        e->copy_after_match
                            ? nl_checked_node_view(body, nl_checked_root(body))
                            : NULL,
                    .frame = ++e->frames,
                    .region_slot = 1,
                    .backing = target->backing,
                    .heap_place = target->heap_place,
                    .heap_incarnation = target->heap_incarnation,
                    .heap_domain = target->heap_domain,
                    .heap_symbol = v->owner_call.parameters[0]};
    for (size_t i = 0; i < 3; ++i)
        if (!add_local(e, &receiver, v->owner_call.parameters[i], args[i].type,
                       false))
            return false;
    if (e->receiver == NULL)
        e->receiver = malloc(C_BYTES);
    if (e->receiver == NULL) {
        e->status = NL_NODE_C_OUT_OF_MEMORY;
        return false;
    }
    char *main_text = e->text;
    size_t main_used = e->used;
    e->text = e->receiver;
    e->used = e->receiver_used;
    ++e->owner_calls;
    e->owner_read = v->owner_call.definition.step_count == 5;
    if (terminal_role_lane(e) || e->direct_h) {
        e->active_owner_call = v;
        e->active_owner_body = body;
        e->active_owner_id = id;
    }
    bool ok = put(e, "static void nl_owner_%zu", v->function) &&
              (!(e->custody || e->transport_fork) ||
               put(e, "_%zu", receiver.frame)) &&
              put(e,
                  "(const nl_node *nl_b_%zu_%zu,nl_allocation "
                  "nl_b_%zu_%zu,nl_domain nl_b_%zu_%zu) {\n"
                  "NL_HEAP_RECEIVER_ENTER(nl_b_%zu_%zu,nl_b_%zu_%zu.handle,nl_"
                  "b_%zu_%zu."
                  "token,%zu,%zu,%zu,%zu,&nl_b_%zu_%zu,&nl_b_%zu_%zu);\n",
                  receiver.frame, v->owner_call.parameters[0], receiver.frame,
                  v->owner_call.parameters[1], receiver.frame,
                  v->owner_call.parameters[2], receiver.frame,
                  v->owner_call.parameters[0], receiver.frame,
                  v->owner_call.parameters[1], receiver.frame,
                  v->owner_call.parameters[2], receiver.frame,
                  v->owner_call.parameters[0], v->owner_call.parameters[1],
                  v->owner_call.parameters[2], receiver.frame,
                  v->owner_call.parameters[1], receiver.frame,
                  v->owner_call.parameters[2]);
    Value result = {0};
    if (ok)
        ok = block(e, &receiver, nl_checked_root(body), &result) &&
             result.type == e->unit && e->lifecycle[1].stage == 8 &&
             e->lifecycle[1].owner_symbol == 0 &&
             e->lifecycle[1].domain_symbol == 0 &&
             head.stage == e->lifecycle[0].stage &&
             head.owner_frame == e->lifecycle[0].owner_frame &&
             head.owner_symbol == e->lifecycle[0].owner_symbol &&
             head.domain_frame == e->lifecycle[0].domain_frame &&
             head.domain_symbol == e->lifecycle[0].domain_symbol &&
             (!terminal_role_lane(e) ||
              e->receiver_tail_reads == (e->owner_read ? 1u : 0u)) &&
             (!e->direct_h ||
              e->direct_receiver_reads == (e->owner_read ? 1u : 0u)) &&
             put(e, "NL_HEAP_RECEIVER_EXIT();\n}\n");
    e->active_owner_call = NULL;
    e->active_owner_body = NULL;
    e->active_owner_id = 0;
    e->receiver_used = e->used;
    e->text = main_text;
    e->used = main_used;
    if (!ok)
        return reject(e);
    out->type = e->unit;
    const bool emitted =
        put(e,
            "NL_HEAP_HANDOFF(nl_v_%zu,nl_v_%zu.handle,nl_v_%zu.token,&nl_b_%"
            "zu_%zu,&nl_b_%zu_%zu);\n"
            "nl_owner_%zu",
            args[0].temp, args[1].temp, args[2].temp, donors[1]->frame,
            donors[1]->symbol, donors[2]->frame, donors[2]->symbol,
            v->function) &&
        (!(e->custody || e->transport_fork) ||
         put(e, "_%zu", receiver.frame)) &&
        put(e,
            "(nl_v_%zu,nl_v_%zu,nl_v_%zu);\n"
            "NL_HEAP_RETURNED(&nl_b_%zu_%zu,&nl_b_%zu_%zu);\n",
            args[0].temp, args[1].temp, args[2].temp, donors[1]->frame,
            donors[1]->symbol, donors[2]->frame, donors[2]->symbol);
    if (emitted && !e->custody) {
        e->terminal_issuer = env->artifact;
        e->terminal_node = id;
    }
    return emitted;
}

/* §18.1c only. The complete owned certificate authorizes the finite world
 * mapping; every reachable policy arm and its own continuation is emitted.
 * These are compile-time carrier maps, never an ownership runtime. */
static bool custody_loan(Emit *e, Env *env, const NLCheckedNodeView *v,
                         Value *out)
{
    const NLCheckedLoanPlan l = v->loan;
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    const Local *src = local(env, l.source, e->custody_type);
    NLSemanticBindingView b;
    NLSemanticTypeView t;
    if (!e->custody_authorized || src == NULL || !l.implicit_local ||
        l.is_exclusive || l.from_ptr || l.access != NL_ACCESS_WRITE ||
        l.scope == 0 || !l.body_nonescape_proved ||
        !l.normal_result_forwarded || !l.prevent_lifetime_end ||
        !nl_semantic_binding_view(c, l.ref_symbol, &b) ||
        !nl_semantic_type_view(c, b.type, &t) || t.kind != NL_TYPE_REF ||
        t.target != e->custody_type || t.is_exclusive ||
        t.access != NL_ACCESS_WRITE)
        return reject(e);
    Env body = {.artifact = env->artifact,
                .parent = env,
                .prefix = SIZE_MAX,
                .frame = ++e->frames,
                .depth = env->depth + 1};
    if (!add_local(e, &body, l.ref_symbol, b.type, false))
        return false;
    size_t result = 0;
    if (v->type != e->unit) {
        if (v->type != e->custody_type)
            return reject(e);
        result = ++e->temp;
        if (!put(e, "nl_custody nl_v_%zu;\n", result))
            return false;
    }
    if (!put(e, "{ nl_custody *nl_b_%zu_%zu = &nl_b_%zu_%zu;\n", body.frame,
             l.ref_symbol, src->frame, src->symbol))
        return false;
    if (!put(e, "NL_CUSTODY_LOAN(nl_b_%zu_%zu,%zu,1);\n", body.frame,
             l.ref_symbol, l.scope))
        return false;
    Value value = {0};
    if (!allocated_body(e, &body, v->initializer, &value) ||
        value.type != v->type ||
        (result && !put(e, "nl_v_%zu = nl_v_%zu;\n", result, value.temp)) ||
        !put(e, "NL_CUSTODY_LOAN(nl_b_%zu_%zu,%zu,0);\n}\n", body.frame,
             l.ref_symbol, l.scope))
        return reject(e);
    *out = (Value){.type = v->type, .temp = result};
    return true;
}
static bool custody_recipient(Emit *e, Env *env, NLCheckedNodeId id,
                              const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedFragment *f = nl_checked_call_body(env->artifact, id);
    const NLCheckedNodeView *body = nl_checked_node_view(f, nl_checked_root(f));
    const NLCheckedNodeView *ref = get(env, v->first_argument),
                            *packet = ref ? get(env, ref->next_argument) : NULL;
    NLSemanticValueView pv, sv;
    NLSemanticBindingView rb;
    NLSemanticTypeView rt;
    if (!e->custody_authorized || e->recipient_calls != 0 ||
        !v->custody_call.entry_proved || !v->custody_call.post_proved ||
        !v->body_backed || v->argument_count != 2 || v->type != e->unit ||
        v->custody_call.world != nl_checked_context(env->artifact) ||
        body == NULL || body->kind != NL_CHECKED_BLOCK ||
        body->item_count != 2 || body->terminates || ref == NULL ||
        packet == NULL || packet->next_argument != 0 ||
        ref->kind != NL_CHECKED_IDENTIFIER ||
        packet->kind != NL_CHECKED_IDENTIFIER || packet->type != e->live_tail ||
        packet->symbol != v->custody_call.donor ||
        packet->value_use != NL_VALUE_CONSUMED ||
        packet->results[0].value != v->custody_call.packet ||
        !nl_semantic_type_view(nl_checked_context(env->artifact), ref->type,
                               &rt) ||
        rt.kind != NL_TYPE_REF || rt.target != e->custody_type ||
        rt.is_exclusive || rt.access != NL_ACCESS_WRITE ||
        !nl_semantic_value_view(v->custody_call.entry_world,
                                packet->results[0].value, &pv) ||
        pv.field_count != 3 ||
        !nl_semantic_binding_view(v->custody_call.entry_world, ref->symbol,
                                  &rb) ||
        !nl_semantic_value_view(v->custody_call.entry_world, rb.value, &sv) ||
        sv.reference.place != v->custody_call.sink ||
        sv.reference.incarnation != v->custody_call.sink_incarnation ||
        sv.reference.scope == 0 ||
        sv.reference.provenance != NL_PROVENANCE_VALID ||
        !sv.reference.writable)
        return reject(e);
    for (size_t i = 0; i < 3; ++i)
        if (pv.fields[i] != e->returned_members[i])
            return reject(e);
    const Local *donor = local(env, packet->symbol, packet->type);
    Value args[2] = {0};
    if (donor == NULL || !expr(e, env, v->first_argument, &args[0]) ||
        !expr(e, env, ref->next_argument, &args[1]))
        return reject(e);
    Env callee = {.artifact = f, .frame = ++e->frames, .depth = env->depth + 1};
    for (size_t i = 0; i < 2; ++i)
        if (!(e->transport && i == 1
                  ? consume_out(
                        e, &callee, v->custody_call.parameters[i],
                        (NLCheckedResult){args[i].type, v->custody_call.packet},
                        0)
                  : add_local(e, &callee, v->custody_call.parameters[i],
                              args[i].type, false)))
            return false;
    e->recipient = malloc(C_BYTES);
    if (e->recipient == NULL) {
        e->status = NL_NODE_C_OUT_OF_MEMORY;
        return false;
    }
    char *main_text = e->text;
    size_t main_used = e->used;
    e->text = e->recipient;
    e->used = 0;
    ++e->recipient_calls;
    bool ok = put(e,
                  "static void nl_recipient_%zu(nl_custody *nl_b_%zu_%zu,"
                  "nl_live_tail nl_b_%zu_%zu) {\n"
                  "NL_CUSTODY_ENTER(nl_b_%zu_%zu,nl_b_%zu_%zu);\n",
                  v->function, callee.frame, v->custody_call.parameters[0],
                  callee.frame, v->custody_call.parameters[1], callee.frame,
                  v->custody_call.parameters[0], callee.frame,
                  v->custody_call.parameters[1]);
    e->custody_active_call = v;
    /* Source-body traversal, not a fabricated recipient builtin. */
    Value result = {0};
    if (ok)
        ok = block(e, &callee, nl_checked_root(f), &result) &&
             result.type == e->unit &&
             put(e, "NL_CUSTODY_STORED(nl_b_%zu_%zu,&nl_b_%zu_%zu);\n}\n",
                 callee.frame, v->custody_call.parameters[0], callee.frame,
                 v->custody_call.parameters[1]);
    e->custody_active_call = NULL;
    e->recipient_used = e->used;
    e->text = main_text;
    e->used = main_used;
    if (!ok)
        return reject(e);
    *out = (Value){.type = e->unit};
    return put(e,
               "nl_recipient_%zu(nl_v_%zu,nl_v_%zu);\n"
               "NL_CUSTODY_RETURNED(nl_v_%zu,&nl_b_%zu_%zu);\n",
               v->function, args[0].temp, args[1].temp, args[0].temp,
               donor->frame, donor->symbol);
}
static bool custody_expr(Emit *e, Env *env, NLCheckedNodeId id,
                         const NLCheckedNodeView *v, Value *out)
{
    if (v->custody_call.entry_proved)
        return custody_recipient(e, env, id, v, out);
    if (v->kind == NL_CHECKED_LOAN_HEADER)
        return custody_loan(e, env, v, out);
    if (v->kind == NL_CHECKED_SUM_CONSTRUCTOR) {
        if (v->type != e->custody_type || v->result_count != 1 ||
            v->results[0].type != e->custody_type || v->variant < 1 ||
            v->variant > 2)
            return reject(e);
        out->type = e->custody_type;
        out->temp = ++e->temp;
        if (v->variant == 1)
            return v->initializer == 0 &&
                   put(e, "nl_custody nl_v_%zu = {0};\n", out->temp);
        Value payload = {0};
        if (!e->custody_authorized || !expr(e, env, v->initializer, &payload) ||
            payload.type != e->live_tail)
            return reject(e);
        return put(e, "nl_custody nl_v_%zu = {1,nl_v_%zu};\n", out->temp,
                   payload.temp);
    }
    const NLCheckedNodeView *a = get(env, v->first_argument),
                            *b = a ? get(env, a->next_argument) : NULL;
    if (v->kind != NL_CHECKED_REPLACE || !e->custody_authorized ||
        v->type != e->custody_type || v->argument_count != 2 || a == NULL ||
        b == NULL || b->next_argument != 0 ||
        b->kind != NL_CHECKED_SUM_CONSTRUCTOR || b->type != e->custody_type ||
        (v->custody_extraction.present &&
         (b->variant != 1 ||
          b->results[0].value != v->custody_extraction.new_sum ||
          v->results[0].value != v->custody_extraction.old_sum)))
        return reject(e);
    if (!v->custody_extraction.present) {
        const NLCheckedNodeView *call = e->custody_active_call;
        const NLCheckedNodeView *payload = get(env, b->initializer);
        if (call == NULL || a->kind != NL_CHECKED_IDENTIFIER ||
            a->symbol != call->custody_call.parameters[0] || b->variant != 2 ||
            payload == NULL || payload->kind != NL_CHECKED_IDENTIFIER ||
            payload->symbol != call->custody_call.parameters[1] ||
            payload->results[0].value != call->custody_call.packet ||
            v->results[0].value != call->custody_call.old_none ||
            b->results[0].value != call->custody_call.new_some)
            return reject(e);
    }
    Value ref = {0}, replacement = {0};
    if (!expr(e, env, v->first_argument, &ref) ||
        !expr(e, env, a->next_argument, &replacement))
        return reject(e);
    out->type = e->custody_type;
    out->temp = ++e->temp;
    return put(e,
               "nl_custody nl_v_%zu = *nl_v_%zu;\n"
               "*nl_v_%zu = nl_v_%zu;\n",
               out->temp, ref.temp, ref.temp, replacement.temp) &&
           (!v->custody_extraction.present ||
            put(e, "NL_CUSTODY_EXTRACT(nl_v_%zu,nl_v_%zu);\n", ref.temp,
                out->temp));
}
static bool custody_match(Emit *e, Env *env, NLCheckedNodeId id,
                          const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedFragment *suffix0 =
        nl_checked_custody_continuation(env->artifact, id, 0);
    if (suffix0 != NULL) {
        if (e->custody_authorized ||
            !nl_checked_custody_valid(env->artifact, id) ||
            v->normal_frame_unchanged || v->normal_arms != 2 ||
            v->item_count != 2)
            return reject(e);
        e->custody_authorized = true;
        Value scrutinee = {0};
        if (!expr(e, env, v->initializer, &scrutinee) ||
            scrutinee.type != e->option ||
            !put(e, "switch(nl_v_%zu.tag) {\n", scrutinee.temp))
            return reject(e);
        HeapLifecycle incoming[2] = {e->lifecycle[0], e->lifecycle[1]};
        size_t starting_reloans = e->reloans;
        bool seen[2] = {false, false};
        for (size_t i = 0; i < 2; ++i) {
            const NLCheckedFragment *f = nl_checked_match_arm(env->artifact, id,
                                                              i),
                                    *suffix = nl_checked_custody_continuation(
                                        env->artifact, id, i);
            const NLCheckedNodeView *a =
                nl_checked_node_view(f, nl_checked_root(f));
            if (suffix == NULL || a == NULL ||
                a->kind != NL_CHECKED_MATCH_ARM || a->variant < 1 ||
                a->variant > 2 || seen[a->variant - 1])
                return reject(e);
            seen[a->variant - 1] = true;
            e->lifecycle[0] = incoming[0];
            e->lifecycle[1] = incoming[1];
            e->owner_calls = 0;
            e->reloans = starting_reloans;
            Env arm = {.artifact = f,
                       .parent = env,
                       .prefix = v->match_binding_prefix,
                       .frame = ++e->frames,
                       .depth = env->depth + 1};
            if (!put(e, "case %zu: {\nNL_CUSTODY_POLICY(%zu);\n",
                     a->variant - 1, a->variant))
                return false;
            if (a->variant == 2 &&
                (!add_local(e, &arm, a->symbol, e->ptr, false) ||
                 !put(e,
                      "const nl_node *nl_b_%zu_%zu = nl_v_%zu.ptr;\n"
                      "(void)nl_b_%zu_%zu;\n",
                      arm.frame, a->symbol, scrutinee.temp, arm.frame,
                      a->symbol)))
                return reject(e);
            Value ignored = {0};
            if (!block(e, &arm, a->initializer, &ignored))
                return reject(e);
            /* Prefix refers to parent public carriers; never sibling numeric
             * IDs. suffix is owned by this arm's certificate, independently
             * checked. */
            Env continuation = {.artifact = suffix,
                                .parent = env,
                                .prefix = v->match_binding_prefix,
                                .frame = ++e->frames,
                                .depth = env->depth + 1};
            if (!block(e, &continuation, nl_checked_root(suffix), &ignored) ||
                e->lifecycle[0].stage != 8 || e->lifecycle[1].stage != 8 ||
                e->owner_calls != 1 ||
                (!e->transport && e->reloans != starting_reloans + 1) ||
                !put(e, "break; }\n"))
                return reject(e);
        }
        e->reloans =
            starting_reloans + 2; /* count both emitted receiver bodies */
        e->lifecycle[0] = (HeapLifecycle){.stage = 8};
        e->lifecycle[1] = (HeapLifecycle){.stage = 8};
        *out = (Value){.type = e->unit};
        return put(e, "}\n");
    }
    if (!e->custody_authorized || v->type != e->unit || v->result_count != 0)
        return reject(e);
    Value scrutinee = {0};
    if (!expr(e, env, v->initializer, &scrutinee) ||
        scrutinee.type != e->custody_type)
        return reject(e);
    *out = (Value){.type = e->unit};
    if (v->custody_none_site) {
        if (v->item_count != 1 ||
            (v->custody_none_site != 1 && v->custody_none_site != 2))
            return reject(e);
        /* Only the source-proven exact None is erased. There is no runtime
         * cleanup or runtime test supplying the omitted-arm proof. */
        return put(e, "NL_CUSTODY_NONE(%u,nl_v_%zu);\n(void)nl_v_%zu;\n",
                   v->custody_none_site, scrutinee.temp, scrutinee.temp) &&
               block(e, env,
                     v->custody_none_site == 1 ? v->tail : v->first_item, out);
    }
    const NLCheckedNodeView *edge = get(env, v->first_item);
    if (v->item_count != 2 || !edge || edge->kind != NL_CHECKED_MATCH_ARM ||
        edge->variant < 1 || edge->variant > 2 ||
        edge->variant != v->custody_selected_variant)
        return reject(e);
    if (!put(e, "if(nl_v_%zu.tag == %zu) {\n", scrutinee.temp,
             edge->variant - 1))
        return false;
    if (edge->variant == 2) {
        NLSemanticBindingView binding;
        if (!nl_semantic_binding_view(nl_checked_context(env->artifact),
                                      edge->symbol, &binding) ||
            binding.type != e->live_tail ||
            !(e->transport
                  ? consume_out(e, env, edge->symbol,
                                (NLCheckedResult){binding.type, binding.value},
                                0)
                  : add_local(e, env, edge->symbol, binding.type, false)) ||
            !put(e,
                 "nl_live_tail nl_b_%zu_%zu = nl_v_%zu.packet;\n"
                 "nl_v_%zu.packet = (nl_live_tail){0};\n",
                 env->frame, edge->symbol, scrutinee.temp, scrutinee.temp))
            return reject(e);
    }
    return block(e, env, edge->initializer, out) && put(e, "}\n");
}

static bool two_profile(const NLCheckedFragment *f, size_t depth)
{
    if (depth >= C_DEPTH)
        return false;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, i);
        if (n->kind != NL_CHECKED_MATCH)
            continue;
        if (n->item_count > 2)
            return false;
        if (n->captured_frame_closed)
            return true;
        for (size_t a = 0; a < n->item_count; ++a) {
            const NLCheckedFragment *arm = nl_checked_match_arm(f, i, a);
            if (arm != NULL && two_profile(arm, depth + 1))
                return true;
        }
    }
    return false;
}

static bool return_profile(Emit *e, const NLCheckedFragment *f, size_t depth)
{
    if (depth >= C_DEPTH)
        return reject(e);
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, i);
        if (v->kind == NL_CHECKED_MATCH &&
            nl_checked_custody_continuation(f, i, 0) != NULL) {
            if (e->custody || !nl_checked_custody_valid(f, i))
                return reject(e);
            e->custody = true;
            const NLCheckedFragment *suffix =
                nl_checked_custody_continuation(f, i, 0);
            for (NLCheckedNodeId n = 1; n <= nl_checked_node_count(suffix);
                 ++n) {
                const NLCheckedNodeView *op = nl_checked_node_view(suffix, n);
                if (op->custody_extraction.present)
                    e->custody_type = op->type;
            }
            if (e->custody_type == 0)
                return reject(e);
        }
        if (v->producer.entry_proved) {
            if (e->live_tail != 0 ||
                !producer_status(e, nl_producer_validate(f, i, true)))
                return reject(e);
            e->live_tail = v->type;
        }
        const NLCheckedFragment *b = nl_checked_call_body(f, i);
        if (b != NULL && !return_profile(e, b, depth + 1))
            return false;
        if (v->kind == NL_CHECKED_MATCH)
            for (size_t a = 0; a < v->item_count; ++a)
                if (!return_profile(e, nl_checked_match_arm(f, i, a),
                                    depth + 1))
                    return false;
    }
    return true;
}

NLTypeId nl_checked_transport_entry(const NLCheckedFragment *entry)
{
    const NLCheckedNodeId id = nl_checked_root(entry);
    const NLCheckedNodeView *call = nl_checked_node_view(entry, id);
    const NLCheckedFragment *body = nl_checked_call_body(entry, id);
    if (!call || !body || call->kind != NL_CHECKED_REGISTERED_CALL ||
        call->argument_count || call->result_count || call->terminates ||
        body->linear_breaks ||
        nl_checked_proof_class(entry) != NL_CHECKED_MACHINE_PROVED)
        return 0;
    const NLTypeId packet =
        nl_transport_entry(nl_checked_context(body), call->function);
    return packet && two_profile(body, 0) ? packet : 0;
}

static bool transport_has_if(const NLCheckedFragment *f, NLTypeId type,
                             size_t depth)
{
    if (!f || depth == C_DEPTH)
        return false;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, id);
        if (n->kind == NL_CHECKED_IF && n->type == type)
            return true;
        if (n->kind == NL_CHECKED_MATCH)
            for (size_t arm = 0; arm < n->item_count; ++arm)
                if (transport_has_if(nl_checked_match_arm(f, id, arm), type,
                                     depth + 1))
                    return true;
    }
    return false;
}

static bool owner_graph(const NLCheckedFragment *f, size_t depth)
{
    if (!f || depth >= C_DEPTH)
        return false;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, i);
        if (v->kind != NL_CHECKED_MATCH || v->item_count != 2)
            continue;
        for (size_t a = 0; a < v->item_count; ++a) {
            const NLCheckedFragment *arm = nl_checked_match_arm(f, i, a);
            if ((v->captured_frame_closed && !v->captured_root &&
                 nl_h_owner_alternate(arm)) ||
                owner_graph(arm, depth + 1))
                return true;
        }
    }
    return false;
}

NLNodeCStatus nl_checked_c_node(const NLCheckedFragment *entry, char **out,
                                size_t *length)
{
    if (entry == NULL || out == NULL || length == NULL || *out != NULL)
        return NL_NODE_C_UNSUPPORTED;
    if (entry->h_origin && !nl_h_custody_validate(entry))
        return NL_NODE_C_UNSUPPORTED;
    const NLCheckedProofClass proof_class = nl_checked_proof_class(entry);
    /* Machine-only consumers keep their established routes.  A local author
     * premise is admitted only after qualified_prepare authenticates the one
     * finite source graph below. */
    if (nl_h_unchecked_present(entry) &&
        proof_class != NL_CHECKED_AUTHOR_PREMISE)
        return NL_NODE_C_UNSUPPORTED;
    if (nl_h_origin_has_sites(entry) && !nl_h_origin_validate(entry))
        return NL_NODE_C_UNSUPPORTED;
    const NLCheckedNodeId call = nl_checked_root(entry);
    const NLCheckedNodeView *v = nl_checked_node_view(entry, call);
    const NLCheckedFragment *body = nl_checked_call_body(entry, call);
    if (v == NULL || v->kind != NL_CHECKED_REGISTERED_CALL || !v->body_backed ||
        v->argument_count != 0 || v->terminates || v->result_count != 0 ||
        body == NULL || nl_control_requires_copy_emitter(body, 0))
        return NL_NODE_C_UNSUPPORTED;
    /* A retained loop may have ordinary prefix calls. Authenticate their
     * current allocation origins before the older profile walkers inspect
     * any caller/body contents. This borrows the existing CHECK proof. */
    if (body->linear_breaks) {
        const NLCheckStatus status = nl_linear_break_owner_validate(body);
        if (status != NL_CHECK_OK)
            return status == NL_CHECK_OUT_OF_MEMORY ? NL_NODE_C_OUT_OF_MEMORY
                   : status == NL_CHECK_RESOURCE_LIMIT
                       ? NL_NODE_C_RESOURCE_LIMIT
                       : NL_NODE_C_UNSUPPORTED;
    }
    const NLSemanticContext *c = nl_checked_context(body);
    for (size_t i = 1; i <= nl_checked_node_count(body); ++i) {
        const NLCheckedNodeView *op = nl_checked_node_view(body, i);
        NLSemanticTypeView h;
        if (op->kind == NL_CHECKED_TRY_ALLOCATE_ONE &&
            nl_semantic_type_view(c, op->allocation_target, &h) &&
            h.field_count == 4) {
            if (v->type != nl_semantic_unit_type(c))
                return NL_NODE_C_UNSUPPORTED;
            return nl_checked_c_five(body, out, length);
        }
    }
    Emit e = {.origin_root = entry,
              .scalar_issued = nl_h_custody_result_valid(entry, call),
              .unit = nl_semantic_unit_type(c),
              .boolean = nl_semantic_core_type(c, NL_TYPE_BOOL),
              .usize = nl_semantic_core_type(c, NL_TYPE_USIZE),
              .u8 = nl_semantic_core_type(c, NL_TYPE_U8)};
    if (v->type != e.unit)
        return NL_NODE_C_UNSUPPORTED;
    e.text = malloc(C_BYTES);
    if (e.text == NULL)
        return NL_NODE_C_OUT_OF_MEMORY;
    Env env = {.artifact = body};
    e.two_heap = two_profile(body, 0);
    const NLTypeId packet = nl_checked_transport_entry(entry);
    if (e.two_heap && owner_graph(body, 0)) {
        if (packet || proof_class != NL_CHECKED_MACHINE_PROVED ||
            !e.scalar_issued ||
            !nl_h_custody_result_world_present(entry, call) ||
            !nl_h_origin_has_sites(entry)) {
            free(e.text);
            return NL_NODE_C_UNSUPPORTED;
        }
        e.owner_flow = true;
        e.transport = true;
        e.transport_if = true;
    } else if (packet) {
        if (!e.scalar_issued ||
            !nl_h_custody_result_world_present(entry, call) ||
            !nl_h_origin_has_sites(entry)) {
            free(e.text);
            return NL_NODE_C_UNSUPPORTED;
        }
        e.transport = true;
        e.live_tail = packet;
        e.transport_if = transport_has_if(body, packet, 0);
        for (NLTypeId type = 1; type <= c->type_count; ++type)
            if (c->types[type - 1].option_target == packet)
                e.custody_type = type;
        e.custody = e.custody_type != 0;
    } else if (!return_profile(&e, body, 0)) {
        free(e.text);
        return e.status;
    }
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(body); ++i) {
        const NLCheckedNodeView *op = get(&env, i);
        if (op->kind == NL_CHECKED_TRY_ALLOCATE_ONE && op->result_count == 0) {
            e.allocated = true;
            if (!shape(&e, &env, op->allocation_target)) {
                free(e.text);
                return e.status;
            }
        }
    }
    if (proof_class == NL_CHECKED_AUTHOR_PREMISE &&
        !qualified_prepare(&e, entry)) {
        free(e.text);
        return NL_NODE_C_UNSUPPORTED;
    }
    if (proof_class == NL_CHECKED_MACHINE_PROVED && e.scalar_issued &&
        !e.transport && !scalar_control_prepare(&e, body)) {
        free(e.text);
        return e.status;
    }
    NLPhysicalCurrent current = {0};
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
        const NLCheckedNodeView *op = nl_checked_node_view(body, id);
        if (op->kind != NL_CHECKED_LOOP)
            continue;
        const NLCheckStatus status =
            physical_current_prepare(entry, body, &current);
        if (status != NL_CHECK_OK || !e.allocated || !e.two_heap ||
            !e.live_tail || e.custody) {
            free(e.text);
            return status == NL_CHECK_OUT_OF_MEMORY ? NL_NODE_C_OUT_OF_MEMORY
                   : status == NL_CHECK_RESOURCE_LIMIT
                       ? NL_NODE_C_RESOURCE_LIMIT
                       : NL_NODE_C_UNSUPPORTED;
        }
        e.current = &current;
        break;
    }
    if (e.scalar_control && e.current) {
        free(e.text);
        return NL_NODE_C_UNSUPPORTED;
    }
    if (!copy_prepare(&e, body)) {
        free(e.text);
        return e.status;
    }
    /* Only the exact calls authenticated by the current plan bypass the
     * independent Copy lane. Other mixed stateful calls still fail closed. */
    if (e.current && e.copy_type) {
        free(e.text);
        return NL_NODE_C_UNSUPPORTED;
    }
    if (e.copy_after_match)
        env.unit_function_body = get(&env, nl_checked_root(body));
    if (e.copy_type &&
        (!e.allocated || !e.two_heap || (!e.live_tail && !e.direct_h))) {
        free(e.text);
        return NL_NODE_C_UNSUPPORTED;
    }
    if (!e.allocated) {
        NLNodeLinksView links;
        if (nl_checked_node_links_view(body, &links)) {
            const NLCheckStatus status =
                nl_checked_node_links_validate(body, &links);
            if (status != NL_CHECK_OK) {
                free(e.text);
                return status == NL_CHECK_OUT_OF_MEMORY
                           ? NL_NODE_C_OUT_OF_MEMORY
                       : status == NL_CHECK_RESOURCE_LIMIT
                           ? NL_NODE_C_RESOURCE_LIMIT
                           : NL_NODE_C_UNSUPPORTED;
            }
            e.three_lexical_links = true;
        }
    }
    (void)put(
        &e, NL_C17_GCC_VERSION_GUARD
        "/* Bounded Checked-C representation, not a NewLang ABI. */\n"
        "#include <stdint.h>\n#include <stddef.h>\n#include "
        "<stdlib.h>\n" NL_C17_U8_TARGET_GUARD
        "typedef struct nl_node nl_node;\n"
        "typedef struct { unsigned tag; const nl_node *ptr; } nl_node_option;\n"
        "struct nl_node { nl_node_option f0; uint8_t f1; };\n"
        "#ifdef NEWLANG_NODE_OBSERVER\n#include NEWLANG_NODE_OBSERVER\n"
        "#else\n#define NL_NODE_BIND(...) ((void)0)\n"
        "#define NL_NODE_REPLACE(...) ((void)0)\n"
        "#define NL_NODE_ARM(...) ((void)0)\n"
        "#define NL_NODE_RELOAN(...) ((void)0)\n"
        "#define NL_NODE_FINISH() ((void)0)\n#endif\n"
        "");
    if (e.allocated) {
        (void)put(
            &e,
            "_Static_assert(sizeof(nl_node)==24 && _Alignof(nl_node)==8, "
            "\"checked H target layout\");\n"
            "_Static_assert(sizeof(void*)==8 && offsetof(nl_node,f0)==0 && "
            "offsetof(nl_node,f1)==16, \"private member plan\");\n"
            "_Static_assert(sizeof(nl_node_option)==16 && "
            "_Alignof(nl_node_option)==8 && "
            "_Generic(((nl_node *)0)->f0,nl_node_option:1,default:0) && "
            "_Generic(((nl_node *)0)->f1,uint8_t:1,default:0) && "
            "_Generic(((nl_node_option *)0)->ptr,const nl_node *:1,default:0), "
            "\"private member types\");\n"
            "typedef struct {void *handle;} nl_allocation;\n"
            "typedef struct {unsigned char *bytes;size_t length;} nl_storage;\n"
            "typedef struct {unsigned char *bytes;size_t length;} nl_slot;\n"
            "typedef struct {size_t token;} nl_domain;\n"
            "typedef struct {const nl_node *ptr;nl_allocation "
            "allocation;nl_domain domain;} nl_live_tail;\n"
            "typedef struct {unsigned tag;nl_live_tail packet;} nl_custody;\n"
            "typedef struct {nl_allocation allocation;nl_storage raw;} "
            "nl_backing;\n"
            "#ifdef NEWLANG_HEAP_OBSERVER\n#include "
            "NEWLANG_HEAP_OBSERVER\n#else\n"
            "#define NL_HEAP_TRIAL(...) ((void)0)\n#define NL_HEAP_ARM(...) "
            "((void)0)\n"
            "#define NL_HEAP_DOMAIN(...) ((void)0)\n#define NL_HEAP_SLOT(...) "
            "((void)0)\n"
            "#define NL_HEAP_INITIALIZE(...) ((void)0)\n#define "
            "NL_HEAP_RELOAN(...) ((void)0)\n"
            "#define NL_HEAP_ROOT(...) ((void)0)\n"
            "#define NL_HEAP_FIELD(...) ((void)0)\n"
            "#define NL_HEAP_COPY(...) ((void)0)\n"
            "#define NL_HEAP_CHANGE(...) ((void)0)\n"
            "#define NL_HEAP_SCOPE_END(...) ((void)0)\n"
            "#define NL_HEAP_END(...) ((void)0)\n#define NL_HEAP_RAW(...) "
            "((void)0)\n"
            "#define NL_HEAP_FINALIZE(...) ((void)0)\n#define "
            "NL_HEAP_RELEASE(...) ((void)0)\n"
            "#define NL_HEAP_FINISH() ((void)0)\n"
            "#define NL_HEAP_HANDOFF(...) ((void)0)\n"
            "#define NL_HEAP_RECEIVER_ENTER(...) ((void)0)\n"
            "#define NL_HEAP_RECEIVER_EXIT() ((void)0)\n"
            "#define NL_HEAP_RETURNED(...) ((void)0)\n"
            "#define NL_LIVE_SEND(...) ((void)0)\n"
            "#define NL_LIVE_ENTER(...) ((void)0)\n"
            "#define NL_LIVE_RETURN(...) ((void)0)\n"
            "#define NL_LIVE_RECEIVE(...) ((void)0)\n#endif\n"
            "#ifndef NL_CUSTODY_ENTER\n"
            "#define NL_CUSTODY_ENTER(...) ((void)0)\n"
            "#define NL_CUSTODY_STORED(...) ((void)0)\n"
            "#define NL_CUSTODY_RETURNED(...) ((void)0)\n"
            "#define NL_CUSTODY_EXTRACT(...) ((void)0)\n"
            "#define NL_CUSTODY_NONE(...) ((void)0)\n"
            "#define NL_CUSTODY_POLICY(...) ((void)0)\n"
            "#define NL_CUSTODY_LOAN(...) ((void)0)\n#endif\n");
    }
    if (!qualified_preamble(&e) || !scalar_control_preamble(&e)) {
        free(e.text);
        return e.status;
    }
    if (e.copy_type && !put(&e,
                            "typedef struct {uint8_t f0,f1;} nl_copy_record;\n"
                            "#ifndef NL_MIXED_OWNER_LOCAL\n#define "
                            "NL_MIXED_OWNER_LOCAL(...) ((void)0)\n#endif\n"
                            "#ifndef NL_MIXED_COPY_BIND\n#define "
                            "NL_MIXED_COPY_BIND(...) ((void)0)\n#endif\n"
                            "#ifndef NL_MIXED_COPY_STORE\n#define "
                            "NL_MIXED_COPY_STORE(...) ((void)0)\n#endif\n"
                            "#ifndef NL_MIXED_COPY_CALL\n#define "
                            "NL_MIXED_COPY_CALL(...) ((void)0)\n#endif\n"
                            "static uint8_t nl_copy_state_%zu(uint8_t "
                            "*target,uint8_t next){uint8_t "
                            "old=*target;*target=next;NL_MIXED_COPY_CALL("
                            "target,old,next);return old;}\n",
                            e.copy_function)) {
        free(e.text);
        return e.status;
    }
    if (e.copy_second_function &&
        !put(&e,
             "static uint8_t nl_copy_state_%zu(uint8_t *target,uint8_t "
             "next){uint8_t old=*target;*target=next;NL_MIXED_COPY_CALL("
             "target,old,next);return old;}\n",
             e.copy_second_function)) {
        free(e.text);
        return e.status;
    }
    if (e.current && !put(&e,
                          "typedef struct {uint8_t f0,f1;} nl_current_record;\n"
                          "_Static_assert(SIZE_MAX==UINTMAX_C(%zu),\"NewLang "
                          "usize target\");\n"
                          "#ifdef NEWLANG_CURRENT_LOOP_OBSERVER\n"
                          "#include NEWLANG_CURRENT_LOOP_OBSERVER\n#endif\n"
                          "#ifndef NL_CURRENT_PHASE\n#define "
                          "NL_CURRENT_PHASE(...) ((void)0)\n#endif\n"
                          "#ifndef NL_CURRENT_LOCAL\n#define "
                          "NL_CURRENT_LOCAL(...) ((void)0)\n#endif\n"
                          "#ifndef NL_CURRENT_RESULT\n#define "
                          "NL_CURRENT_RESULT(...) ((void)0)\n#endif\n"
                          "#ifndef NL_MIXED_COPY_BIND\n#define "
                          "NL_MIXED_COPY_BIND(...) ((void)0)\n#endif\n"
                          "#ifndef NL_MIXED_COPY_STORE\n#define "
                          "NL_MIXED_COPY_STORE(...) ((void)0)\n#endif\n"
                          "#ifndef NL_LOOP_READ\n#define NL_LOOP_READ(...) "
                          "((void)0)\n#endif\n",
                          SIZE_MAX)) {
        free(e.text);
        return e.status;
    }
    const size_t main_offset = e.used;
    (void)put(&e, "int main(void) {\n");
    Value result = {0};
    if (!block(&e, &env, nl_checked_root(body), &result) || e.pending_live ||
        ((!e.scalar_control || e.ptr_ifs || e.ptr_roundtrips) &&
         (e.ptr_ifs || e.ptr_roundtrips || e.ptr_reads) &&
         (!ptr_copy_enabled(&e) || e.ptr_ifs != 1 ||
          e.ptr_roundtrips != (e.qualified_unchecked ? 0u : 1u) ||
          e.ptr_reads != 1)) ||
        (e.scalar_control && (e.ptr_ifs || e.ptr_roundtrips ||
                              e.ptr_reads != e.scalar_none_expected)) ||
        !qualified_complete(&e) ||
        (e.current && (!e.current_h_closed || !e.current_emitted ||
                       e.current_post_used != e.current->post_count)) ||
        (!e.owner_flow && e.roots != (e.three_lexical_links ? 3u : 2u)) ||
        result.type != e.unit ||
        (e.copy_type && (!e.copy_roots || e.copy_roots > 2 ||
                         e.copy_calls != e.copy_expected_calls)) ||
        (e.direct_h &&
         (!e.copy_h_closed || e.copy_roots != 1 || e.producer_calls ||
          e.owner_calls != expected_owner_calls(&e) || e.live_tail ||
          e.custody || e.heap_link || e.projections || e.reads ||
          e.link_updates || e.direct_payload_reads != 1 ||
          e.direct_receiver_reads != (e.owner_read ? 1u : 0u) ||
          e.active_owner_call || e.active_owner_body || e.active_owner_id)) ||
        (e.copy_second_function && e.copy_roots != e.copy_expected_roots) ||
        (e.copy_surviving_issuer &&
         (!e.copy_h_closed ||
          e.copy_roots != (e.copy_prefix_call ? 1u : 2u))) ||
        (e.post_copy_issuer && e.copy_roots != 2) ||
        (e.no_pre_read && e.producer_calls != 1) ||
        (e.owner_flow && (e.allocations != 2 || e.producer_calls ||
                          e.link_updates || e.transport_fork)) ||
        (e.transport && !e.owner_flow &&
         (e.allocations != 2 || e.producer_calls != 1 || e.link_updates != 2 ||
          e.transport_fork)) ||
        (e.custody && (!e.custody_authorized || e.recipient_calls != 1)) ||
        (e.allocated && !e.transport &&
         (e.allocations != (e.two_heap ? 2u : 1u) ||
          e.destroys != (e.custody    ? 5u
                         : e.two_heap ? 3u
                                      : 1u) ||
          e.releases != (e.custody    ? 5u
                         : e.two_heap ? 3u
                                      : 1u) ||
          e.domains != (e.two_heap ? 2u : 1u) ||
          e.finalized != (e.custody    ? 5u
                          : e.two_heap ? 3u
                                       : 1u) ||
          e.slots != (e.two_heap ? 2u : 1u) ||
          e.erased != (e.custody    ? 5u
                       : e.two_heap ? 3u
                                    : 1u) ||
          (terminal_role_lane(&e)
               ? (e.active_owner_call || e.active_owner_body ||
                  e.caller_tail_reads > 1 ||
                  e.receiver_tail_reads != (e.owner_read ? 1u : 0u) ||
                  e.owner_calls != 1 ||
                  e.reloans != e.projections + e.reads - e.no_read_copies +
                                   e.caller_tail_reads + e.receiver_tail_reads)
               : e.reloans !=
                     (e.direct_h  ? 0u
                      : e.ptr_ifs ? 1u
                      : e.custody ? 4u
                      : e.two_heap
                          ? 4u + (e.live_tail != 0 ? 1u : 0u) +
                                (e.owner_read ? 1u : 0u) -
                                (e.no_pre_read ? 2u : 0u) + e.no_read_copies
                      : e.heap_link ? 3u
                                    : 1u)) ||
          (e.heap_link &&
           (e.projections != (e.ptr_ifs       ? 1u
                              : e.custody     ? 2u
                              : e.no_pre_read ? 2u + e.no_read_copies
                                              : 3u) ||
            e.reads != (e.ptr_ifs       ? 0u
                        : e.custody     ? 0u
                        : e.no_pre_read ? e.no_read_copies
                                        : 1u))) ||
          e.option_bindings !=
              (e.direct_h         ? 0u
               : e.ptr_ifs        ? 2u
               : e.live_tail != 0 ? (e.no_pre_read ? 1u + e.no_read_copies : 2u)
                                  : 3u) +
                  (e.scalar_control ? e.ptr_reads : 0u) ||
          e.link_updates != (e.direct_h  ? 0u
                             : e.ptr_ifs ? 1u
                                         : 2u))) ||
        !put(&e, e.allocated ? "NL_HEAP_FINISH();\nreturn 0;\n}\n"
                             : "NL_NODE_FINISH();\nreturn 0;\n}\n")) {
        if (e.status == NL_NODE_C_OK)
            e.status = NL_NODE_C_UNSUPPORTED;
        free(e.recipient);
        free(e.receiver);
        free(e.producer);
        free(e.text);
        return e.status;
    }
    if (e.producer != NULL) {
        if (e.producer_used >= C_BYTES - e.used) {
            free(e.recipient);
            free(e.receiver);
            free(e.producer);
            free(e.text);
            return NL_NODE_C_RESOURCE_LIMIT;
        }
        memmove(e.text + main_offset + e.producer_used, e.text + main_offset,
                e.used - main_offset + 1);
        memcpy(e.text + main_offset, e.producer, e.producer_used);
        e.used += e.producer_used;
        free(e.producer);
    }
    if (e.recipient != NULL) {
        if (e.recipient_used >= C_BYTES - e.used) {
            free(e.recipient);
            free(e.receiver);
            free(e.text);
            return NL_NODE_C_RESOURCE_LIMIT;
        }
        memmove(e.text + main_offset + e.recipient_used, e.text + main_offset,
                e.used - main_offset + 1);
        memcpy(e.text + main_offset, e.recipient, e.recipient_used);
        e.used += e.recipient_used;
        free(e.recipient);
        e.recipient = NULL;
    }
    if (e.receiver != NULL) {
        if (e.receiver_used >= C_BYTES - e.used) {
            free(e.recipient);
            free(e.receiver);
            free(e.text);
            return NL_NODE_C_RESOURCE_LIMIT;
        }
        memmove(e.text + main_offset + e.receiver_used, e.text + main_offset,
                e.used - main_offset + 1);
        memcpy(e.text + main_offset, e.receiver, e.receiver_used);
        e.used += e.receiver_used;
        free(e.recipient);
        free(e.receiver);
    }
    *out = e.text;
    *length = e.used;
    return NL_NODE_C_OK;
}
