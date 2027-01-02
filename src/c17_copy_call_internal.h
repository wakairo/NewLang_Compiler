#ifndef NEWLANG_C17_COPY_CALL_INTERNAL_H
#define NEWLANG_C17_COPY_CALL_INTERNAL_H

#include "c17_grant_internal.h"
#include "c17_map_internal.h"
#include "fixed_field_internal.h"
#include "unchecked_ref_internal.h"

/* The ordinary Copy lowering walks the actual CHECK-owned BODY and ARM at
 * each site. Its temporary plan does not issue semantic evidence. */
typedef struct {
    size_t id;
    const NLCheckedFragment *body;
    NLSymbolId first_formal;
    size_t instance; /* an actual body with a custody case, or zero */
} CopyCallFunction;

/* The check of a later entry replaces the tables of the shared context. */
static const NLFunctionEntry *copy_call_declaration(const CopyCallFunction *fn)
{
    return &fn->body->context->functions[fn->id - 1];
}

typedef struct {
    size_t count;
    NLSymbolId number[NL_SEMANTIC_MAX_ENTRIES + 1];
} CopyCallLocalNames;

typedef struct {
    NLSymbolId visible[NL_SEMANTIC_MAX_ENTRIES];
    size_t visible_count;
    CopyCallFunction functions[NL_SEMANTIC_MAX_ENTRIES];
    size_t count, entry_function, custody_sites;
    /* Called with the answer of a body that the walk has yet to meet. The
     * functions that need no declaration have numbers too. */
    bool awaited[NL_SEMANTIC_MAX_ENTRIES];
    bool needs_shared_body[NL_SEMANTIC_MAX_ENTRIES];
    NLTypeId sum_types[NL_SEMANTIC_MAX_ENTRIES];
    size_t sum_count;
    NLTypeId unit, u8, u16, byte, usize, boolean, address;
    const NLCheckedFragment *entry;
    bool uses_usize, uses_product, uses_sum, uses_array, uses_bool_layout;
    bool uses_heap, tries_heap, releases_heap;
    bool copies_elements, copies_raw_bytes;
    bool world_sealed;
    CopyCallLocalNames *local_names; /* optional function-local C numbering */
    bool uses_assertion, uses_division_trap, range_oom, uses_grants;
    bool assume_contracts;
    bool calls_foreign; /* section 31.2 */
    /* Called without the body, by function. Another entry has it. */
    bool told[NL_SEMANTIC_MAX_ENTRIES];
    bool recurses;
    NLPromises *promises;   /* borrowed: of the unit */
    const NLSource *source; /* of the unit */
    const char *library;    /* the leaf name of the C library, or NULL */
} CopyCallPlan;

typedef struct CopyCallLoan {
    const NLCheckedNodeView *node;
    const struct CopyCallLoan *outer;
    NLReferenceFacts payload;
    NLDomainId grant_domain;
} CopyCallLoan;

typedef struct CopyCallFrame {
    const NLCheckedFragment *fragment;
    const struct CopyCallFrame *outer;
    const struct CopyCallFrame *caller;
    const CopyCallFunction *function;
    const CopyCallLoan *loan;
    const CopyCallLoan *loop_loan; /* lexical boundary of the active loop */
    const NLScalarLoopView *loop;
    NLCheckedNodeId bound_trial;
    NLCheckedNodeId call; /* in the caller; it entered this function */
    size_t first_local, calls, arms, next_exit, breaks, continues, loop_returns;
    bool external; /* C passes the arguments of this entry's only call */
} CopyCallFrame;

/* A borrowed payload scope closes on every edge that leaves its arm. Only a
 * source loan bounds an explicit transfer of control. */
static const CopyCallLoan *copy_call_source_loan(const CopyCallLoan *loan)
{
    while (loan && loan->node->kind == NL_CHECKED_MATCH_ARM)
        loan = loan->outer;
    return loan;
}

/* Walking an arm verifies its actual terminators and consumes that arm's
 * complete exit sequence. Advance the parent by the issued projection.
 * Confined loop and allocation profiles retain their own exit accounting. */
static bool copy_call_consume_arm(CopyCallFrame *frame,
                                  const CopyCallFrame *arm,
                                  NLCheckedNodeId choice, size_t index,
                                  bool projected)
{
    if (arm->next_exit != nl_control_exits_count(arm->fragment->exits) ||
        arm->loop_returns !=
            nl_control_exits_count(arm->fragment->loop_returns))
        return false;
    if (projected) {
        if (arm->next_exit &&
            !nl_h_custody_consume_arm_exits(frame->fragment, choice, index,
                                            arm->fragment, &frame->next_exit))
            return false;
    } else {
        frame->next_exit += arm->next_exit;
    }
    frame->breaks += arm->breaks;
    frame->continues += arm->continues;
    frame->loop_returns += arm->loop_returns;
    return true;
}

static void copy_call_remember(CopyCallPlan *plan, NLSymbolId symbol)
{
    plan->visible[plan->visible_count++] = symbol;
}

static bool copy_call_ref_type(const NLSemanticContext *c, NLTypeId type,
                               NLSemanticTypeView *ref)
{
    return nl_semantic_type_view(c, type, ref) && ref->kind == NL_TYPE_REF &&
           !ref->is_exclusive &&
           (ref->access == NL_ACCESS_READ || ref->access == NL_ACCESS_WRITE);
}

static bool copy_call_storage_read_type(const NLSemanticContext *c,
                                        NLTypeId type)
{
    NLSemanticTypeView ref;
    return copy_call_ref_type(c, type, &ref) && ref.access == NL_ACCESS_READ &&
           ref.target == nl_semantic_core_type(c, NL_TYPE_STORAGE);
}

static bool copy_call_domain_read_type(const NLSemanticContext *c,
                                       NLTypeId type)
{
    NLSemanticTypeView ref;
    return copy_call_ref_type(c, type, &ref) && ref.access == NL_ACCESS_READ &&
           ref.target == nl_semantic_domain_type(c);
}

/* The authority to end what a Domain governs. */
static bool copy_call_ending_type(const NLSemanticContext *c, NLTypeId type)
{
    NLSemanticTypeView ref;
    return nl_semantic_type_view(c, type, &ref) && ref.kind == NL_TYPE_REF &&
           ref.is_exclusive && ref.access == NL_ACCESS_READ &&
           ref.target == nl_semantic_domain_type(c);
}

/* A checked Domain loan has no runtime representation. */
static bool copy_call_domain_token(const NLSemanticContext *c, NLTypeId type)
{
    return copy_call_domain_read_type(c, type) ||
           copy_call_ending_type(c, type);
}

static bool copy_call_context(const NLSemanticContext *c)
{
    return c && c->functions && c->types &&
           (!c->binding_count || c->bindings) &&
           (!c->value_count || c->values) &&
           c->binding_count <= NL_SEMANTIC_MAX_ENTRIES;
}

static const NLIntegerType *copy_call_integer_type(const NLSemanticContext *c,
                                                   NLTypeId type)
{
    NLSemanticTypeView view;
    const NLIntegerType *integer = nl_semantic_type_view(c, type, &view)
                                       ? nl_integer_kind(view.kind)
                                       : NULL;
    if (!nl_integer_representation(integer) ||
        (integer->kind != NL_TYPE_USIZE && integer->kind != NL_TYPE_U8 &&
         (!view.layout_known || view.size != integer->size ||
          view.alignment != integer->alignment)))
        return NULL;
    return integer;
}

/* The core type `uintptr`, a number that says where an address is. */
static bool copy_call_coordinate_type(const NLSemanticContext *c, NLTypeId type)
{
    return type && type == nl_semantic_core_type(c, NL_TYPE_UINTPTR);
}

static bool copy_call_scalar(const CopyCallPlan *plan,
                             const NLSemanticContext *context, NLTypeId type)
{
    return type &&
           (type == plan->byte || type == plan->boolean ||
            type == plan->address || copy_call_integer_type(context, type) ||
            copy_call_coordinate_type(context, type));
}

static bool copy_grant_bundle(const NLSemanticContext *c, NLTypeId type)
{
    return type && type <= c->type_count &&
           c->types[type - 1].one_backing_target;
}

/* Slot and authority values use the real backing handle inside an
 * authenticated allocation arm. */
static bool copy_grant_handle(const NLSemanticContext *c, NLTypeId type)
{
    NLSemanticTypeView t;
    return nl_semantic_type_view(c, type, &t) &&
           (t.kind == NL_TYPE_ALLOCATION || t.kind == NL_TYPE_STORAGE ||
            (t.kind == NL_TYPE_SLOT && nl_allocated_copy_type(c, t.target)));
}

static bool copy_grant_package(const NLSemanticContext *c,
                               const NLCheckedNodeView *node,
                               NLSemanticValueView *value)
{
    return node->result_count == 1 && node->results[0].type == node->type &&
           nl_semantic_value_view(c, node->results[0].value, value) &&
           value->type == node->type;
}

static bool copy_grant_owner_actual(const CopyCallPlan *plan,
                                    const NLSemanticContext *c,
                                    const NLCheckedNodeView *node)
{
    if (!plan->world_sealed || (node->kind == NL_CHECKED_IDENTIFIER &&
                                node->value_use != NL_VALUE_CONSUMED))
        return false;
    NLSemanticValueView value;
    if (!copy_grant_package(c, node, &value))
        return false;
    if (copy_grant_bundle(c, node->type))
        return value.field_count == 2;
    if (node->type == nl_semantic_core_type(c, NL_TYPE_ALLOCATION))
        return value.allocation_region &&
               value.allocation_region <= c->region_count;
    return node->type == nl_semantic_domain_type(c) && value.domain &&
           value.domain <= c->domain_count;
}

static const CopyCallLoan *
copy_call_payload_domain_loan(const CopyCallFrame *frame, NLReferenceFacts ref)
{
    if (!ref.occurrence_dependency || ref.writable)
        return NULL;
    for (; frame; frame = frame->outer ? frame->outer : frame->caller)
        for (const CopyCallLoan *loan = frame->loan; loan; loan = loan->outer)
            if (loan->grant_domain && loan->payload.scope == ref.scope &&
                loan->payload.occurrence_dependency ==
                    ref.occurrence_dependency)
                return loan;
    return NULL;
}

/* The Domain that the caller of an entry lends. A function whose definition
 * tells all that it takes for granted is such an entry, for its C. */
static NLDomainId copy_call_external_domain(const CopyCallFrame *frame,
                                            NLScopeId scope)
{
    while (frame->outer || frame->caller)
        frame = frame->outer ? frame->outer : frame->caller;
    const NLCheckedFragment *const f = frame->fragment;
    const NLSemanticContext *const c = f->context;
    if (!frame->external || !c->premises_given)
        return 0;
    for (NLCheckedNodeId arg = nl_checked_node_view(f, f->root)->first_argument;
         arg;) {
        const NLCheckedNodeView *const node = nl_checked_node_view(f, arg);
        NLSemanticValueView value, held;
        NLSemanticPlaceView place;
        if (copy_grant_package(c, node, &value) && value.reference.place &&
            value.reference.scope == scope &&
            nl_semantic_place_view(c, value.reference.place, &place) &&
            place.type == nl_semantic_domain_type(c) &&
            nl_semantic_value_view(c, place.current_value, &held))
            return held.domain;
        arg = node->next_argument;
    }
    return 0;
}

/* A formal can carry an ordinary Domain loan across several calls. Locate
 * the source extent by the checked place, incarnation and scope of the
 * actual capability, including through the caller of the current function. */
static NLDomainId copy_call_domain_witness(const CopyCallFrame *frame,
                                           const NLCheckedNodeView *node)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticValueView value;
    if (!node || node->kind != NL_CHECKED_IDENTIFIER ||
        node->value_use != NL_VALUE_COPIED ||
        !copy_call_domain_read_type(c, node->type) ||
        !copy_grant_package(c, node, &value) || value.reference_count ||
        value.reference.provenance != NL_PROVENANCE_VALID ||
        !value.reference.readable)
        return 0;
    const NLReferenceFacts ref = value.reference;
    const NLDomainId given = copy_call_external_domain(frame, ref.scope);
    if (given)
        return given;
    if (ref.occurrence_dependency) {
        const CopyCallLoan *loan = copy_call_payload_domain_loan(frame, ref);
        return loan && loan->payload.place == ref.place &&
                       loan->payload.incarnation == ref.incarnation
                   ? loan->grant_domain
                   : 0;
    }
    for (; frame; frame = frame->outer ? frame->outer : frame->caller)
        for (const CopyCallLoan *loan = frame->loan; loan; loan = loan->outer) {
            const NLCheckedLoanPlan *plan = &loan->node->loan;
            if (loan->grant_domain && !plan->is_exclusive &&
                plan->place == ref.place &&
                plan->incarnation == ref.incarnation &&
                plan->scope == ref.scope)
                return loan->grant_domain;
        }
    return 0;
}

/* An ending authority is a child of the exclusive loan that it came from, or of
 * another child of that loan (§12.1). */
static NLDomainId copy_call_ending_witness(const CopyCallFrame *frame,
                                           const NLCheckedNodeView *node)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticValueView value;
    if (!node || node->kind != NL_CHECKED_IDENTIFIER ||
        (node->value_use != NL_VALUE_REBORROWED &&
         node->value_use != NL_VALUE_CONSUMED) ||
        !copy_call_ending_type(c, node->type) ||
        !copy_grant_package(c, node, &value) || value.reference_count ||
        value.reference.provenance != NL_PROVENANCE_VALID ||
        value.reference.occurrence_dependency)
        return 0;
    const NLReferenceFacts ref = value.reference;
    for (; frame; frame = frame->outer ? frame->outer : frame->caller)
        for (const CopyCallLoan *loan = frame->loan; loan; loan = loan->outer) {
            const NLCheckedLoanPlan *plan = &loan->node->loan;
            if (!loan->grant_domain || !plan->is_exclusive ||
                plan->place != ref.place ||
                plan->incarnation != ref.incarnation)
                continue;
            NLSemanticScopeView scope;
            for (NLScopeId at = ref.scope;
                 at && nl_semantic_scope_view(c, at, &scope); at = scope.parent)
                if (at == plan->scope)
                    return loan->grant_domain;
        }
    return 0;
}

static NLDomainId copy_call_grant_scope(const CopyCallFrame *frame,
                                        NLReferenceFacts ref,
                                        NLSemanticPlaceView root)
{
    if (root.implicit_local)
        return 0;
    const NLDomainId given = copy_call_external_domain(frame, ref.scope);
    if (given)
        return !root.live || root.incarnation != ref.incarnation ||
                       root.unreached || root.governing_domain == given
                   ? given
                   : 0;
    if (ref.occurrence_dependency) {
        const CopyCallLoan *loan = copy_call_payload_domain_loan(frame, ref);
        return loan && root.live && !root.unreached &&
                       root.incarnation == ref.incarnation &&
                       root.governing_domain == loan->grant_domain
                   ? loan->grant_domain
                   : 0;
    }
    for (; frame; frame = frame->outer ? frame->outer : frame->caller)
        for (const CopyCallLoan *loan = frame->loan; loan; loan = loan->outer)
            if (loan->grant_domain && loan->node->loan.scope == ref.scope &&
                (!root.live || root.incarnation != ref.incarnation ||
                 root.unreached || root.governing_domain == loan->grant_domain))
                return loan->grant_domain;
    return 0;
}

/* Climb from a place inside products to the root that holds them all. */
static bool copy_call_product_root(const NLSemanticContext *c,
                                   NLReferenceFacts *ref,
                                   NLSemanticPlaceView *root)
{
    if (!nl_semantic_place_view(c, ref->place, root))
        return false;
    for (size_t depth = 0; root->parent_aggregate; ++depth) {
        if (depth >= NL_SEMANTIC_MAX_DEPTH || root->parent_sum ||
            (root->live && root->incarnation != ref->incarnation))
            return false;
        ref->place = root->parent_aggregate;
        ref->incarnation = root->parent_incarnation;
        if (!nl_semantic_place_view(c, ref->place, root))
            return false;
    }
    return !root->parent_sum;
}

static NLDomainId copy_call_link_read_domain(const CopyCallFrame *frame,
                                             const NLCheckedNodeView *node,
                                             NLSemanticValueView *value)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticTypeView type;
    if (!node || !copy_call_ref_type(c, node->type, &type) ||
        type.access != NL_ACCESS_READ || !copy_grant_package(c, node, value) ||
        value->reference_count < 2 ||
        !nl_list_holds(value->references, value->reference_count) ||
        value->dependencies != NL_DEPENDENCY_FREE ||
        value->value_dependency_count || value->reference.place)
        return 0;
    NLDomainId domain = 0;
    for (size_t i = 0; i < value->reference_count; ++i) {
        NLReferenceFacts ref = value->references[i];
        NLSemanticPlaceView place;
        if (!ref.scope || ref.scope != value->references[0].scope ||
            ref.provenance != NL_PROVENANCE_VALID || !ref.readable ||
            ref.writable || ref.occurrence_dependency ||
            !nl_semantic_place_view(c, ref.place, &place) ||
            place.type != type.target || place.parent_sum ||
            (place.live && place.incarnation != ref.incarnation))
            return 0;
        if (!copy_call_product_root(c, &ref, &place) || !ref.incarnation ||
            !place.independent_root || place.implicit_local ||
            place.unreached || !nl_allocated_copy_type(c, place.type))
            return 0;
        const NLDomainId actual = copy_call_grant_scope(frame, ref, place);
        if (!actual || (domain && actual != domain))
            return 0;
        domain = actual;
    }
    return domain;
}

/* A lexical block may carry the same checked reference in its result. Its
 * incarnation is the one at the use. The final world can already have
 * destroyed that root and cleared its governing domain. */
static NLDomainId copy_grant_ref_domain(const CopyCallFrame *frame,
                                        const NLCheckedNodeView *node)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticTypeView type;
    NLSemanticValueView value;
    if (!node || !copy_call_ref_type(c, node->type, &type) ||
        !nl_allocated_copy_type(c, type.target) ||
        !copy_grant_package(c, node, &value) || value.reference_count)
        return 0;
    NLReferenceFacts ref = value.reference;
    NLSemanticPlaceView root;
    if (!ref.scope || !ref.incarnation ||
        ref.provenance != NL_PROVENANCE_VALID || !ref.readable ||
        ref.writable != (type.access == NL_ACCESS_WRITE) ||
        !nl_semantic_place_view(c, ref.place, &root) ||
        root.type != type.target || !copy_call_product_root(c, &ref, &root) ||
        !root.independent_root || root.implicit_local)
        return 0;
    return copy_call_grant_scope(frame, ref, root);
}

static bool copy_call_root_loan(const CopyCallFrame *,
                                const NLReferenceFacts *);
static bool copy_call_array_loan(const CopyCallFrame *,
                                 const NLReferenceFacts *);
static bool copy_call_lexical_loan(const CopyCallFrame *,
                                   const NLReferenceFacts *, bool);
static bool copy_call_borrowed_payload(const CopyCallFrame *, NLReferenceFacts);
static bool copy_call_value_product(const NLSemanticContext *, NLTypeId);

/* The nearest Array around a place, at any depth. */
static NLPlaceId copy_call_enclosing_array(const NLSemanticContext *c,
                                           NLPlaceId id)
{
    NLSemanticPlaceView child, parent;
    if (!nl_semantic_place_view(c, id, &child))
        return 0;
    for (size_t depth = 0;
         child.parent_aggregate && depth <= NL_SEMANTIC_MAX_DEPTH; ++depth) {
        id = child.parent_aggregate;
        if (!nl_semantic_place_view(c, id, &parent) ||
            child.parent_incarnation != parent.incarnation)
            return 0;
        if (nl_fixed_array_type(c, parent.type))
            return id;
        child = parent;
    }
    return 0;
}

/* A loan of a place lends everything inside it. Climb from the referent to the
 * place that a loan, a formal or a grant names. */
static bool copy_call_lent_place(const CopyCallFrame *frame,
                                 NLReferenceFacts ref)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticPlaceView place;
    for (size_t depth = 0; depth <= NL_SEMANTIC_MAX_DEPTH; ++depth) {
        if (!nl_semantic_place_view(c, ref.place, &place))
            return false;
        if (place.parent_sum)
            return copy_call_borrowed_payload(frame, ref);
        if (!ref.occurrence_dependency &&
            (nl_fixed_array_type(c, place.type)
                 ? copy_call_array_loan(frame, &ref)
                 : copy_call_lexical_loan(frame, &ref, true)))
            return true;
        if (!place.parent_aggregate)
            return place.independent_root &&
                   copy_call_grant_scope(frame, ref, place) != 0;
        if (place.incarnation != ref.incarnation)
            return false;
        ref.place = place.parent_aggregate;
        ref.incarnation = place.parent_incarnation;
    }
    return false;
}

/* Every referent of the ref is lent. An index that is not a constant leaves
 * several of them. */
static bool copy_call_lent_referents(const CopyCallFrame *frame,
                                     NLTypeId ref_type,
                                     NLSemanticValueView capability)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticTypeView type;
    if (!copy_call_ref_type(c, ref_type, &type))
        return false;
    for (size_t i = 0; i < nl_sem_ref_count(capability); ++i) {
        const NLReferenceFacts ref = nl_sem_ref_fact(capability, i);
        NLSemanticPlaceView place;
        if (!nl_semantic_place_view(c, ref.place, &place) ||
            place.type != type.target || place.incarnation != ref.incarnation ||
            !place.parent_aggregate || ref.provenance != NL_PROVENANCE_VALID ||
            !ref.readable ||
            (type.access == NL_ACCESS_WRITE && !ref.writable) ||
            !copy_call_lent_place(frame, ref))
            return false;
    }
    return true;
}

/* A callee's exact formal carries the original scoped capability. A product
 * can also use its fixed child or an existing grant-backed root. */
static bool copy_call_aggregate_reference(const CopyCallFrame *frame,
                                          const NLCheckedNodeView *node,
                                          NLSemanticValueView *value)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticTypeView type;
    NLSemanticPlaceView place, root;
    if (!node || !copy_call_ref_type(c, node->type, &type) ||
        !copy_grant_package(c, node, value) || value->reference_count)
        return false;
    NLReferenceFacts ref = value->reference;
    if (!ref.scope || !ref.incarnation ||
        ref.provenance != NL_PROVENANCE_VALID || !ref.readable ||
        (type.access == NL_ACCESS_WRITE && !ref.writable) ||
        !nl_semantic_place_view(c, ref.place, &place) ||
        place.type != type.target)
        return false;
    if (place.parent_sum)
        return copy_call_borrowed_payload(frame, ref);
    if (place.parent_aggregate)
        return (nl_ordinary_copy_member_type(c, place.type) ||
                nl_fixed_array_type(c, place.type)) &&
               copy_call_lent_referents(frame, node->type, *value);
    root = place;
    if (!root.independent_root)
        return false;
    if (ref.occurrence_dependency)
        return copy_call_grant_scope(frame, ref, root) != 0;
    if (copy_call_value_product(c, root.type))
        return copy_call_lexical_loan(frame, &ref, true) ||
               copy_call_grant_scope(frame, ref, root);
    if (copy_call_storage_read_type(c, node->type))
        return copy_call_root_loan(frame, &ref);
    return copy_call_grant_scope(frame, ref, root) ||
           (root.implicit_local &&
            (nl_ordinary_copy_sum_type(c, root.type) ||
             nl_custody_sum_type(c, root.type) ||
             (type.access == NL_ACCESS_READ &&
              nl_ordinary_sum_type(c, root.type)) ||
             nl_fixed_array_type(c, root.type) ||
             nl_local_pointer_slot(c, root) ||
             nl_ordinary_scalar_loan_type(c, root.type)) &&
            copy_call_root_loan(frame, &ref));
}

static bool copy_call_scoped_value(const CopyCallFrame *frame,
                                   const NLCheckedNodeView *node,
                                   NLSemanticValueView *value)
{
    return copy_call_aggregate_reference(frame, node, value) ||
           ((copy_grant_ref_domain(frame, node) ||
             copy_call_domain_witness(frame, node) ||
             copy_call_ending_witness(frame, node)) &&
            copy_grant_package(frame->fragment->context, node, value));
}

static bool copy_call_read_adaptation(const NLSemanticContext *c,
                                      const NLCheckedNodeView *actual)
{
    NLSemanticTypeView from, to;
    return actual->contextually_weakened &&
           copy_call_ref_type(c, actual->type, &from) &&
           copy_call_ref_type(c, actual->parameter_type, &to) &&
           from.access == NL_ACCESS_WRITE && to.access == NL_ACCESS_READ &&
           from.target == to.target;
}

static bool copy_call_span_adaptation(const NLSemanticContext *c,
                                      const NLCheckedNodeView *actual)
{
    NLSemanticTypeView from, to;
    return actual->contextually_weakened &&
           nl_semantic_type_view(c, actual->type, &from) &&
           nl_semantic_type_view(c, actual->parameter_type, &to) &&
           from.kind == NL_TYPE_SPAN && to.kind == NL_TYPE_SPAN &&
           from.access == NL_ACCESS_WRITE && to.access == NL_ACCESS_READ &&
           from.target == to.target;
}

/* A checked pointer to an explicit typed root carries the grant handle.
 * The root's identity remains in the world after its lifetime ends. */
static bool copy_grant_pointer(const NLCheckedFragment *f,
                               const NLCheckedNodeView *node)
{
    NLSemanticTypeView type;
    NLSemanticValueView value;
    if (!nl_semantic_type_view(f->context, node->type, &type) ||
        type.kind != NL_TYPE_PTR ||
        !nl_allocated_copy_type(f->context, type.target) ||
        !copy_grant_package(f->context, node, &value))
        return false;
    for (size_t i = 0; i < nl_sem_ref_count(value); ++i) {
        NLReferenceFacts ref = nl_sem_ref_fact(value, i);
        NLSemanticPlaceView root;
        if (ref.provenance != NL_PROVENANCE_VALID ||
            !nl_semantic_place_view(f->context, ref.place, &root) ||
            root.type != type.target ||
            !copy_call_product_root(f->context, &ref, &root) ||
            !root.independent_root || root.implicit_local)
            return false;
    }
    return true;
}

static bool copy_call_layout(const NLSemanticContext *c, NLTypeId type,
                             NLNominalLayout *layout)
{
    if (nl_nominal_instance(c, type))
        return nominal_c17_type(c, type, layout);
    const NLTypeEntry *t = &c->types[type - 1];
    return nl_nominal_layout(c, t->field_types, t->view.field_count, layout) &&
           (!t->view.layout_known || (layout->size == t->view.size &&
                                      layout->alignment == t->view.alignment));
}

/* A declared product. The core grant keeps its own C representation. */
static bool copy_call_owner_product(const NLSemanticContext *c, NLTypeId type)
{
    return nl_owner_product_type(c, type) && !copy_grant_bundle(c, type);
}

/* An owning product carries these members beside its Copy values. */
static bool copy_call_owner_member(const NLSemanticContext *c, NLTypeId type)
{
    return nl_product_owner_member(c, type) ||
           c->types[type - 1].view.kind == NL_TYPE_PTR;
}

static bool copy_call_value_product(const NLSemanticContext *c, NLTypeId type)
{
    return nl_ordinary_copy_product_type(c, type) ||
           copy_call_owner_product(c, type);
}

static bool copy_call_aggregate_member(const NLSemanticContext *c, NLValueId id,
                                       NLValueId parent)
{
    NLSemanticValueView owner;
    if (!nl_semantic_value_view(c, parent, &owner) ||
        !nl_list_holds(owner.fields, owner.field_count))
        return false;
    for (size_t i = 0; i < owner.field_count; ++i)
        if (owner.fields[i] == id)
            return true;
    return false;
}

/* The ordinary by-value product is a set of exact checked member packages.
 * This inspects the existing world and never reconstructs a runtime value. */
static bool copy_call_package(const NLSemanticContext *c, NLTypeId type,
                              NLValueId id, size_t depth,
                              NLSemanticValueView *value)
{
    if (depth >= NL_SEMANTIC_MAX_DEPTH ||
        !nl_semantic_value_view(c, id, value) || value->type != type)
        return false;
    const bool owning = nl_owner_product_type(c, type);
    const bool product = owning || nl_ordinary_copy_product_type(c, type) ||
                         nl_fixed_array_type(c, type);
    if (value->field_count !=
        (product ? c->types[type - 1].view.field_count : 0))
        return false;
    NLSemanticValueView plain = *value;
    plain.aggregate_owner = 0;
    plain.field_count = 0;
    plain.length_value = 0;
    NLSemanticValueView length;
    if (nl_heap_array_type(c, type)
            ? !nl_semantic_value_view(c, value->length_value, &length) ||
                  length.type != nl_semantic_core_type(c, NL_TYPE_USIZE)
            : c->types[type - 1].view.kind != NL_TYPE_SPAN &&
                  value->length_value)
        return false;
    if (nl_ordinary_sum_type(c, type))
        return nl_ordinary_sum_package(c, type, id) ||
               nl_custody_sum_cases(c, id, NULL, NULL);
    if (value->aggregate_owner &&
        !copy_call_aggregate_member(c, id, value->aggregate_owner))
        return false;
    if (nl_root_pointer_type(c, type)) {
        plain = *value;
        plain.aggregate_owner = 0;
        return nl_link_pointer_package(c, type, plain);
    }
    if (copy_call_owner_member(c, type))
        return !value->sum_owner;
    if (value->sum_owner) {
        NLSemanticValueView owner;
        if (!nl_semantic_value_view(c, value->sum_owner, &owner) ||
            !(nl_ordinary_copy_sum_type(c, owner.type) ||
              (nl_custody_sum_type(c, owner.type) &&
               (owning ||
                (owner.variant &&
                 owner.variant <= c->types[owner.type - 1].view.variant_count &&
                 c->types[owner.type - 1].variant_types[owner.variant - 1] ==
                     type &&
                 nl_custody_copy_payload(c, type, id))))) ||
            owner.sum_payload != id)
            return false;
        plain.sum_owner = 0;
    }
    if (!owning && !copy_if_plain(plain, type))
        return false;
    for (size_t i = 0; i < value->field_count; ++i) {
        NLSemanticValueView field;
        if (!copy_call_package(c, c->types[type - 1].field_types[i],
                               value->fields[i], depth + 1, &field) ||
            (value->carrier != NL_CARRIER_ENDED && field.aggregate_owner &&
             field.aggregate_owner != id))
            return false;
    }
    return true;
}

static bool copy_call_product(const NLSemanticContext *c, NLTypeId type,
                              NLValueId id, NLSemanticValueView *product)
{
    return copy_call_value_product(c, type) &&
           copy_call_package(c, type, id, 0, product);
}

static bool copy_call_same_owner(const NLSemanticContext *a, NLValueId left,
                                 const NLSemanticContext *b, NLValueId right)
{
    NLSemanticValueView x, y;
    size_t fields[3];
    if (!nl_semantic_value_view(a, left, &x) ||
        !nl_semantic_value_view(b, right, &y) || x.type != y.type ||
        !nl_custody_owner_fields(a, x.type, fields) ||
        x.field_count != a->types[x.type - 1].view.field_count ||
        y.field_count != x.field_count)
        return false;
    const NLValueId *from = x.fields, *to = y.fields;
    return from[fields[1]] == to[fields[1]] &&
           from[fields[2]] == to[fields[2]] &&
           nl_same_reference(a->values[from[fields[0]] - 1].reference,
                             b->values[to[fields[0]] - 1].reference) &&
           a->values[from[fields[1]] - 1].allocation_region ==
               b->values[to[fields[1]] - 1].allocation_region &&
           a->values[from[fields[2]] - 1].domain ==
               b->values[to[fields[2]] - 1].domain;
}

static bool copy_call_same_closed_sum(const NLSemanticContext *a,
                                      NLValueId left,
                                      const NLSemanticContext *b,
                                      NLValueId right, NLTypeId type)
{
    if (!nl_ordinary_sum_package(a, type, left) ||
        !nl_ordinary_sum_package(b, type, right))
        return false;
    const NLSemanticValueView x = a->values[left - 1], y = b->values[right - 1];
    return x.variant && x.variant == y.variant &&
           nl_custody_same_copy_payload(
               a, x.sum_payload, b, y.sum_payload,
               a->types[type - 1].variant_types[x.variant - 1]);
}

/* The owner `id` of one world has ended in another one. The world that
 * `post` comes from has its values up to `prefix`, so an owner that got a new
 * Domain after that is judged there by its Allocation alone. Nothing can still
 * be placed in the backing, whatever place the owner used last. Its Domain can
 * go on as the one of the owner `heir` that the other world hands on. */
static bool copy_call_closed_owner_beside(const NLSemanticContext *original,
                                          NLValueId id,
                                          const NLSemanticContext *post,
                                          size_t prefix, NLValueId heir)
{
    const NLSemanticValueView payload = original->values[id - 1];
    size_t fields[3];
    if (!nl_custody_owner_fields(original, payload.type, fields))
        return false;
    const NLValueId allocation = payload.fields[fields[1]];
    const NLValueId authority = payload.fields[fields[2]];
    const NLDomainId domain = original->values[authority - 1].domain;
    const NLBackingRegionId backing =
        original->values[allocation - 1].allocation_region;
    if (!domain || !backing || backing > post->region_count ||
        allocation > prefix || allocation > post->value_count ||
        post->regions[backing - 1].view.live ||
        post->values[allocation - 1].carrier != NL_CARRIER_ENDED)
        return false;
    size_t roles[3];
    const bool inherited =
        heir &&
        nl_custody_owner_fields(post, post->values[heir - 1].type, roles) &&
        post->values[heir - 1].fields[roles[2]] == authority;
    if (authority <= prefix && !inherited &&
        (authority > post->value_count || domain > post->domain_count ||
         post->domains[domain - 1].live ||
         post->domains[domain - 1].value != authority ||
         post->values[authority - 1].carrier != NL_CARRIER_ENDED))
        return false;
    for (size_t i = 0; i < post->place_count; ++i)
        if (post->places[i].placement.region == backing)
            return false;
    return true;
}

static bool copy_call_closed_owner(const NLSemanticContext *original,
                                   NLValueId id, const NLSemanticContext *post,
                                   size_t prefix)
{
    return copy_call_closed_owner_beside(original, id, post, prefix, 0);
}

/* The owner product of a result, which can be a sum that carries one. */
static NLValueId copy_call_carried_owner(const NLSemanticContext *c,
                                         NLCheckedResult result,
                                         size_t fields[3])
{
    NLSemanticValueView value;
    if (!nl_semantic_value_view(c, result.value, &value) ||
        value.type != result.type)
        return 0;
    if (nl_custody_owner_fields(c, value.type, fields))
        return result.value;
    return nl_custody_sum_type(c, value.type) && value.sum_payload &&
                   nl_custody_owner_fields(
                       c, c->values[value.sum_payload - 1].type, fields)
               ? value.sum_payload
               : 0;
}

static bool copy_call_same_allocation(const NLSemanticContext *a,
                                      NLValueId left,
                                      const NLSemanticContext *b,
                                      NLValueId right)
{
    size_t x[3], y[3];
    return nl_custody_owner_fields(a, a->values[left - 1].type, x) &&
           nl_custody_owner_fields(b, b->values[right - 1].type, y) &&
           a->values[left - 1].fields[x[1]] ==
               b->values[right - 1].fields[y[1]];
}

static bool copy_call_closed_owner_exits(const NLSemanticContext *original,
                                         NLValueId id,
                                         const NLControlExits *exits)
{
    for (size_t i = 0; i < nl_control_exits_count(exits); ++i) {
        const NLControlExitView *edge = nl_control_exit_view(exits, i);
        if (!edge)
            return false;
        const NLSemanticContext *post =
            nl_control_state_context((NLControlState *)edge->state);
        if (!post)
            return false;
        if (edge->kind == NL_EXIT_RETURN && post->unreached_return)
            continue;
        /* The state of a Continue holds the next owner of a parameter as that
         * parameter, and the checker settled the one before. */
        bool kept = false;
        for (size_t j = 0; !kept && j < edge->count; ++j) {
            size_t fields[3];
            const NLValueId owner =
                copy_call_carried_owner(post, edge->values[j], fields);
            kept =
                owner && copy_call_same_allocation(original, id, post, owner);
        }
        if (kept)
            continue;
        if (!copy_call_closed_owner(original, id, post, original->value_count))
            return false;
    }
    return true;
}

/* One edge of a join: its world, the values that it shares with the others,
 * and what it hands on. */
typedef struct {
    const NLSemanticContext *world;
    size_t prefix;
    NLCheckedResult given;
} CopyCallEdge;

static CopyCallEdge copy_call_arm_edge(const NLCheckedFragment *arm,
                                       const NLCheckedNodeView *root)
{
    return (CopyCallEdge){arm->context, arm->branch_value_prefix,
                          root->result_count == 1 ? root->results[0]
                                                  : (NLCheckedResult){0}};
}

static bool copy_call_closed_owner_arm(const NLSemanticContext *original,
                                       NLValueId id,
                                       const NLCheckedFragment *arm,
                                       bool terminates)
{
    /* A terminating nested arm retains a representative pre-exit context.
     * The checked exit records own the post-states of each actual path. */
    return (terminates || copy_call_closed_owner(original, id, arm->context,
                                                 original->value_count)) &&
           copy_call_closed_owner_exits(original, id, arm->exits) &&
           copy_call_closed_owner_exits(original, id, arm->loop_returns);
}

static bool copy_call_scalar_value(const NLCheckedFragment *f,
                                   const NLCheckedNodeView *node,
                                   NLSemanticValueView *out)
{
    if (predicate_value(f, node, out))
        return true;
    /* An actual constructor member may still belong to its retained parent.
     * The complete world seal and constructor's ordered member check are
     * separately required. Here we check just the exact scalar package. */
    return node->result_count == 1 && node->results[0].type == node->type &&
           copy_call_package(f->context, node->type, node->results[0].value, 0,
                             out) &&
           (out->aggregate_owner || out->sum_owner) &&
           (!node->has_scalar_result ||
            (node->scalar_result.type == node->type &&
             node->scalar_result.known == out->scalar_known &&
             node->scalar_result.value == out->scalar_value));
}

static bool copy_call_same_package(const NLSemanticContext *c, NLValueId left,
                                   NLValueId right, size_t depth)
{
    NLSemanticValueView a, b;
    if (depth >= NL_SEMANTIC_MAX_DEPTH || left == right ||
        !nl_semantic_value_view(c, left, &a) ||
        !nl_semantic_value_view(c, right, &b) || a.type != b.type ||
        a.field_count != b.field_count ||
        !nl_list_holds(a.fields, a.field_count) ||
        a.scalar_known != b.scalar_known || a.scalar_value != b.scalar_value ||
        a.variant != b.variant ||
        (nl_root_pointer_type(c, a.type) &&
         (a.reference.place != b.reference.place ||
          a.reference.incarnation != b.reference.incarnation ||
          a.reference.provenance != b.reference.provenance)) ||
        ((a.sum_payload == 0) != (b.sum_payload == 0)))
        return false;
    if (c->types[a.type - 1].view.kind == NL_TYPE_SPAN ||
        (nl_root_pointer_type(c, a.type) &&
         (a.reference_count || b.reference_count))) {
        b.carrier = a.carrier;
        b.owner_place = a.owner_place;
        b.sum_owner = a.sum_owner;
        return nl_node_value_same(a, b);
    }
    if (nl_pointer_sum_type(c, a.type) && !a.variant &&
        (a.absent_variants != b.absent_variants ||
         a.payload_bounds != b.payload_bounds))
        return false;
    if (a.sum_payload &&
        !copy_call_same_package(c, a.sum_payload, b.sum_payload, depth + 1))
        return false;
    for (size_t i = 0; i < a.field_count; ++i)
        if (!copy_call_same_package(c, a.fields[i], b.fields[i], depth + 1))
            return false;
    return true;
}

static bool copy_call_scalar_root(const NLSemanticContext *c, NLPlaceId place,
                                  NLTypeId type, NLSemanticPlaceView *root)
{
    return nl_ordinary_scalar_loan_type(c, type) &&
           nl_semantic_place_view(c, place, root) && root->type == type &&
           root->implicit_local && root->independent_root &&
           root->incarnation && !root->parent_sum && !root->parent_aggregate &&
           !root->governing_domain && !root->placement.region;
}

static bool copy_call_reference_copy(NLSemanticValueView original,
                                     NLSemanticValueView copy)
{
    copy.carrier = original.carrier;
    copy.owner_place = original.owner_place;
    return nl_node_value_same(original, copy);
}

/* The link that an arm takes. An arm that no execution enters may have given it
 * a root to lead to. */
static bool copy_call_arm_link(const NLSemanticContext *c,
                               NLSemanticValueView original,
                               NLSemanticValueView copy)
{
    NLSemanticPlaceView root;
    if (original.reference.provenance == NL_PROVENANCE_UNKNOWN &&
        nl_semantic_place_view(c, copy.reference.place, &root) &&
        root.unreached)
        copy.reference = original.reference;
    return copy_call_reference_copy(original, copy);
}

/* What CHECK binds for a span that the caller passes. */
static bool copy_call_formal_span(const NLSemanticContext *c,
                                  NLSemanticValueView given,
                                  NLSemanticValueView bound)
{
    nl_formal_span(c, &given);
    if (!given.span_length) {
        /* No element of the empty Array can be selected through this. */
        NLSemanticPlaceView root;
        if (!nl_semantic_place_view(c, bound.reference.place, &root) ||
            !c->types[root.type - 1].view.unknown_extent ||
            c->types[root.type - 1].view.target !=
                c->types[given.type - 1].view.target ||
            bound.reference.writable !=
                (c->types[given.type - 1].view.access == NL_ACCESS_WRITE))
            return false;
        given.reference = bound.reference;
        given.span_length = bound.span_length;
    }
    return copy_call_reference_copy(given, bound);
}

/* The C of a function names the type of each parameter and value, and what it
 * points to, also where the function does nothing with it. */
static void copy_call_name_type(CopyCallPlan *plan, const NLSemanticContext *c,
                                NLTypeId type)
{
    for (; type; type = c->types[type - 1].view.target) {
        plan->uses_usize |= type == plan->usize;
        plan->uses_heap |= nl_heap_array_type(c, type);
        plan->uses_product |= copy_call_value_product(c, type);
        plan->uses_array |= nl_fixed_array_type(c, type) ||
                            c->types[type - 1].view.kind == NL_TYPE_SPAN;
        plan->uses_sum |=
            nl_ordinary_sum_type(c, type) || nl_span_option_type(c, type);
    }
}

static bool copy_call_value(const CopyCallPlan *plan,
                            const CopyCallFrame *frame,
                            const NLCheckedNodeView *node)
{
    const NLCheckedFragment *f = frame->fragment;
    NLSemanticValueView view;
    if (!node || node->terminates)
        return false;
    if (plan->world_sealed && (copy_call_scoped_value(frame, node, &view) ||
                               copy_call_link_read_domain(frame, node, &view)))
        return true;
    if ((copy_grant_bundle(f->context, node->type) ||
         copy_grant_handle(f->context, node->type) ||
         copy_grant_pointer(f, node) ||
         node->type == nl_semantic_domain_type(f->context)))
        return copy_grant_package(f->context, node, &view);
    if (node->type == plan->unit && !node->result_count)
        return !node->results[0].value;
    if (node->type == plan->unit)
        return copy_call_scalar_value(f, node, &view) && !view.scalar_known &&
               !view.scalar_value;
    if (copy_call_scalar(plan, f->context, node->type)) {
        const NLIntegerType *integer =
            copy_call_integer_type(f->context, node->type);
        return copy_call_scalar_value(f, node, &view) &&
               (!integer || view.scalar_value <= nl_integer_mask(integer));
    }
    if (nl_ordinary_sum_type(f->context, node->type) ||
        nl_root_pointer_type(f->context, node->type))
        return plan->world_sealed && node->result_count == 1 &&
               node->results[0].type == node->type &&
               copy_call_package(f->context, node->type, node->results[0].value,
                                 0, &view);
    if (nl_fixed_array_type(f->context, node->type))
        return plan->world_sealed && node->result_count == 1 &&
               node->results[0].type == node->type &&
               copy_call_package(f->context, node->type, node->results[0].value,
                                 0, &view);
    if (node->type && node->type <= f->context->type_count &&
        f->context->types[node->type - 1].view.kind == NL_TYPE_SPAN)
        return plan->world_sealed && node->result_count == 1 &&
               node->results[0].type == node->type &&
               nl_semantic_value_view(f->context, node->results[0].value,
                                      &view) &&
               view.type == node->type;
    return node->result_count == 1 && node->results[0].type == node->type &&
           copy_call_product(f->context, node->type, node->results[0].value,
                             &view);
}

static bool copy_call_same_result(NLCheckedResult a, NLCheckedResult b)
{
    return a.type == b.type && a.value == b.value;
}

static bool copy_call_empty_result(NLCheckedResult result, NLTypeId unit)
{
    return !result.value && (!result.type || result.type == unit);
}

static bool copy_call_expression(CopyCallPlan *, CopyCallFrame *,
                                 NLCheckedNodeId, size_t);

static bool copy_call_reference(const CopyCallPlan *, const CopyCallFrame *,
                                const NLCheckedNodeView *,
                                NLSemanticValueView *);
static bool copy_call_span_operation(CopyCallPlan *, CopyCallFrame *,
                                     NLCheckedNodeId, size_t);
static bool copy_call_named_element(const CopyCallPlan *, const CopyCallFrame *,
                                    const NLCheckedNodeView *,
                                    NLSemanticValueView *);
static bool copy_call_element_field(const CopyCallPlan *, const CopyCallFrame *,
                                    const NLCheckedNodeView *,
                                    NLSemanticValueView *);

static bool copy_call_sum_local(const NLSemanticContext *c, NLPlaceId id,
                                NLTypeId type, NLSemanticPlaceView *place)
{
    return nl_ordinary_sum_type(c, type) &&
           nl_semantic_place_view(c, id, place) && place->type == type &&
           place->implicit_local && place->independent_root &&
           place->incarnation && !place->parent_sum &&
           !place->parent_aggregate && !place->governing_domain &&
           !place->placement.region;
}

static bool copy_call_borrowed_payload(const CopyCallFrame *frame,
                                       NLReferenceFacts ref)
{
    if (!ref.occurrence_dependency)
        return false;
    /* As for a source loan, an exact formal carries the open arm's payload
     * capability into the callee. */
    for (; frame; frame = frame->outer ? frame->outer : frame->caller) {
        for (const CopyCallLoan *active = frame->loan; active;
             active = active->outer) {
            if (!active->payload.scope)
                continue;
            const NLReferenceFacts issued = active->payload;
            if (issued.place == ref.place &&
                issued.incarnation == ref.incarnation &&
                issued.scope == ref.scope &&
                issued.occurrence_dependency == ref.occurrence_dependency &&
                issued.readable == ref.readable &&
                (issued.writable || !ref.writable))
                return true;
        }
    }
    return false;
}

static bool copy_call_written(const NLCheckedFragment *f, NLSymbolId symbol)
{
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, i);
        if (n->kind == NL_CHECKED_LOAN_HEADER && n->loan.implicit_local &&
            !n->loan.from_ptr && n->loan.access == NL_ACCESS_WRITE &&
            n->loan.source == symbol)
            return true;
    }
    for (size_t i = 0; i < f->arm_count; ++i)
        if (copy_call_written(f->arms[i].artifact, symbol))
            return true;
    return false;
}

/* An arm or iteration can read its surrounding lexical frame through the
 * prefix of the genuine forked world. A function starts a new frame. */
static const NLCheckedFragment *copy_call_visible(const CopyCallPlan *plan,
                                                  const CopyCallFrame *frame,
                                                  NLSymbolId symbol)
{
    size_t last = plan->visible_count;
    for (; frame; frame = frame->outer) {
        for (size_t i = frame->first_local; i < last; ++i)
            if (plan->visible[i] == symbol)
                return frame->fragment;
        last = frame->first_local;
    }
    return NULL;
}

static bool copy_call_local_value(const NLSemanticContext *c, NLSymbolId symbol,
                                  NLTypeId type, NLSemanticPlaceView *root)
{
    NLSemanticBindingView binding;
    return nl_semantic_binding_view(c, symbol, &binding) &&
           binding.type == type &&
           (copy_call_scalar_root(c, binding.place, type, root) ||
            (nl_semantic_place_view(c, binding.place, root) &&
             root->type == type && root->incarnation &&
             nl_local_pointer_slot(c, *root)));
}

/* A changed pointer local names the same slot in both worlds. A new package
 * outside the inherited prefix must come from a write in this world. */
static bool copy_call_written_pointer_slot(const NLCheckedFragment *f,
                                           const NLCheckedFragment *owner,
                                           NLSymbolId symbol, NLTypeId type,
                                           NLValueId input)
{
    NLSemanticPlaceView actual, declared;
    return copy_call_local_value(f->context, symbol, type, &actual) &&
           copy_call_local_value(owner->context, symbol, type, &declared) &&
           actual.incarnation == declared.incarnation &&
           copy_call_written(owner, symbol) &&
           (owner == f || input <= f->branch_value_prefix ||
            copy_call_written(f, symbol));
}

/* A later move can take the value that the whole-sum loan installed in the
 * same lexical place. The frame still proves where that place was declared. */
static bool copy_call_written_custody(const NLCheckedFragment *f,
                                      const NLCheckedFragment *owner,
                                      NLSymbolId symbol, NLTypeId type,
                                      NLPlaceId place, NLValueId value)
{
    NLSemanticPlaceView current, declared;
    return nl_custody_sum_type(f->context, type) &&
           copy_call_sum_local(f->context, place, type, &current) &&
           copy_call_sum_local(owner->context, place, type, &declared) &&
           current.incarnation == declared.incarnation &&
           copy_call_written(owner, symbol) &&
           (owner == f || value <= f->branch_value_prefix ||
            copy_call_written(f, symbol));
}

static bool copy_call_copy(const CopyCallPlan *plan, const CopyCallFrame *frame,
                           const NLCheckedNodeView *node)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLSymbolId symbol = node->symbol;
    if (node->value_use != NL_VALUE_COPIED || !symbol ||
        symbol > c->binding_count)
        return false;
    const NLBindingEntry *binding = &c->bindings[symbol - 1];
    const NLValueId original = binding->view.value;
    const NLCheckedFragment *owner = copy_call_visible(plan, frame, symbol);
    if (!owner || symbol > owner->context->binding_count)
        return false;
    const NLBindingEntry *decl = &owner->context->bindings[symbol - 1];
    NLSemanticValueView before, after, declared;
    /* A copy is a new value. The binding can end with it when a write loan
     * stored the copy back into the same local. */
    if (binding->view.type != node->type ||
        (original == node->results[0].value &&
         !copy_call_written(owner, symbol)) ||
        decl->view.type != node->type ||
        decl->view.place != binding->view.place ||
        !predicate_name(f, node->name, decl->name) ||
        !predicate_name(f, node->name, binding->name))
        return false;
    /* The enclosing invocation consumes the sealed CHECK world for products.
     * It binds the copied result, never numeric equality or an origin place. */
    if (nl_ordinary_copy_product_type(c, node->type))
        return plan->world_sealed &&
               copy_call_product(c, node->type, node->results[0].value, &after);
    if (nl_fixed_array_type(c, node->type))
        return plan->world_sealed &&
               copy_call_package(c, node->type, node->results[0].value, 0,
                                 &after) &&
               copy_call_package(c, node->type, node->copied_from, 0,
                                 &before) &&
               copy_call_same_package(c, node->copied_from,
                                      node->results[0].value, 0);
    if (nl_root_pointer_type(c, node->type)) {
        const bool written = copy_call_written_pointer_slot(
            f, owner, symbol, node->type, node->copied_from);
        const NLValueId input = written ? node->copied_from : original;
        return plan->world_sealed &&
               (written || decl->view.value == original) &&
               copy_call_package(c, node->type, input, 0, &before) &&
               /* An old immutable pointer may have no recorded input. */
               (node->copied_from == input ||
                (!before.reference_count && !node->copied_from)) &&
               copy_call_same_package(c, input, node->results[0].value, 0);
    }
    if (c->types[node->type - 1].view.kind == NL_TYPE_SPAN) {
        if (!plan->world_sealed || decl->view.value != original ||
            node->copied_from != original ||
            !nl_semantic_value_view(c, original, &before) ||
            !nl_semantic_value_view(c, node->results[0].value, &after) ||
            !copy_call_array_loan(frame, &before.reference))
            return false;
        before.carrier = after.carrier;
        before.owner_place = after.owner_place;
        return nl_node_value_same(before, after);
    }
    if (nl_ordinary_copy_sum_type(c, node->type)) {
        NLSemanticPlaceView root, declared_root;
        const bool written =
            copy_call_sum_local(c, binding->view.place, node->type, &root) &&
            copy_call_sum_local(owner->context, decl->view.place, node->type,
                                &declared_root) &&
            root.incarnation == declared_root.incarnation &&
            copy_call_written(owner, symbol);
        return plan->world_sealed &&
               copy_call_package(c, node->type, node->results[0].value, 0,
                                 &after) &&
               (written ||
                (decl->view.value == original &&
                 (owner == f || original <= f->branch_value_prefix) &&
                 copy_call_package(c, node->type, original, 0, &before) &&
                 copy_call_same_package(c, original, node->results[0].value,
                                        0)));
    }
    NLSemanticPlaceView root, declared_root;
    if (plan->world_sealed &&
        copy_call_local_value(c, symbol, node->type, &root) &&
        copy_call_local_value(owner->context, symbol, node->type,
                              &declared_root) &&
        root.incarnation == declared_root.incarnation &&
        copy_call_written(owner, symbol))
        /* The sealed Copy belongs to this read, possibly before a later
         * write. The final binding's number is not its value at that point. */
        return copy_call_scalar_value(f, node, &after);
    return decl->view.value == original &&
           (owner == f || original <= f->branch_value_prefix) &&
           nl_semantic_value_view(owner->context, original, &declared) &&
           nl_semantic_value_view(c, original, &before) &&
           copy_if_plain(declared, node->type) &&
           copy_if_plain(before, node->type) &&
           copy_call_scalar_value(f, node, &after) &&
           declared.scalar_known == before.scalar_known &&
           declared.scalar_value == before.scalar_value &&
           before.scalar_known == after.scalar_known &&
           before.scalar_value == after.scalar_value;
}

static const NLCheckedFragment *copy_call_iteration(const NLCheckedFragment *f)
{
    for (size_t depth = 0; f && depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        if (f->scalar_loop_header)
            return f;
        NLCheckedNodeId site;
        size_t arm;
        const NLCheckedFragment *parent =
            nl_integer_guard_parent(f, &site, &arm);
        /* Ownership arms contribute no integer predicate, but may carry a
         * real loop exit. Follow only their committed exit projection. */
        if (!parent && f->result_match_parent) {
            const NLCheckedFragment *owner = f->result_match_parent;
            const NLCheckedNodeView *match =
                nl_checked_node_view(owner, f->result_match_node);
            const NLCheckedNodeView *input =
                match ? nl_checked_node_view(owner, match->initializer) : NULL;
            size_t first;
            if (input && !match->borrowed_match &&
                nl_custody_sum_type(owner->context, input->type) &&
                nl_h_custody_arm_exit_projection(owner, f->result_match_node,
                                                 f->result_match_arm_index, f,
                                                 &first))
                parent = owner;
        }
        f = parent;
    }
    return NULL;
}

static bool copy_call_exits_end_binding(const CopyCallFrame *frame,
                                        NLSymbolId symbol)
{
    const NLScalarLoopView *loop = frame->loop;
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    if (!root || !root->terminates)
        return false;
    const NLControlExits *exits = f->exits;
    const bool iteration = loop && copy_call_iteration(f) == loop->body &&
                           symbol >= loop->parameter + loop->count;
    const bool returning =
        frame->function && nl_control_exits_only_return(
                               exits, frame->function->body->function_target);
    if (!iteration && !returning)
        return false;
    /* A terminating fork retains the pre-branch bindings. Each actual
     * exit has to close the local before control leaves. */
    const size_t count = nl_control_exits_count(exits);
    for (size_t i = 0; i < count; ++i) {
        const NLControlExitView *edge = nl_control_exit_view(exits, i);
        const NLSemanticContext *post =
            nl_control_state_context((NLControlState *)edge->state);
        if (!post || (symbol <= post->binding_count &&
                      !post->bindings[symbol - 1].hidden))
            return false;
    }
    return count != 0;
}

static bool copy_call_receive(CopyCallPlan *plan, const CopyCallFrame *frame,
                              const NLCheckedNodeView *receiver, NLTypeId type,
                              NLValueId value)
{
    const NLCheckedFragment *f = frame->fragment;
    if (!receiver || receiver->kind != NL_CHECKED_RECEIVER ||
        receiver->type != type || !receiver->symbol ||
        receiver->symbol > f->context->binding_count ||
        plan->visible_count == NL_SEMANTIC_MAX_ENTRIES)
        return false;
    const NLSymbolId symbol = receiver->symbol;
    const NLBindingEntry *binding = &f->context->bindings[symbol - 1];
    NLSemanticPlaceView root;
    if ((!binding->hidden && !copy_call_exits_end_binding(frame, symbol)) ||
        binding->view.type != type ||
        (binding->view.value != value &&
         ((!copy_call_value_product(f->context, type) &&
           !nl_fixed_array_type(f->context, type) &&
           !copy_call_sum_local(f->context, binding->view.place, type, &root) &&
           (!plan->world_sealed ||
            !copy_call_local_value(f->context, symbol, type, &root))) ||
          !copy_call_written(f, symbol))) ||
        copy_call_visible(plan, frame, symbol) ||
        !predicate_name(f, receiver->name, binding->name))
        return false;
    copy_call_remember(plan, symbol);
    return true;
}

static bool copy_call_binding(CopyCallPlan *plan, const CopyCallFrame *frame,
                              const NLCheckedNodeView *item,
                              const NLCheckedNodeView *init)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *receiver =
        nl_checked_node_view(f, item->first_argument);
    if (item->kind == NL_CHECKED_BINDING) {
        if (item->argument_count != 1 || !receiver || receiver->next_argument ||
            receiver->symbol != item->symbol)
            return false;
        if (init->result_count == 1)
            return copy_call_receive(plan, frame, receiver, init->type,
                                     init->results[0].value);
        /* CHECK gives a zero-result unit expression its unit package when
         * binding it. The receiver still identifies the exact lexical slot. */
        if (!plan->world_sealed || init->type != plan->unit ||
            init->result_count || !receiver->symbol ||
            receiver->symbol > f->context->binding_count)
            return false;
        const NLValueId value =
            f->context->bindings[receiver->symbol - 1].view.value;
        NLSemanticValueView package;
        return copy_call_package(f->context, plan->unit, value, 0, &package) &&
               !package.scalar_known && !package.scalar_value &&
               copy_call_receive(plan, frame, receiver, plan->unit, value);
    }
    NLSemanticValueView product;
    const bool grant = copy_grant_bundle(f->context, init->type);
    if (!(grant ? copy_grant_package(f->context, init, &product) &&
                      product.field_count == 2
                : copy_call_product(f->context, init->type,
                                    init->results[0].value, &product)) ||
        item->argument_count != product.field_count)
        return false;
    bool seen[NL_SEMANTIC_MAX_FIELDS] = {false};
    for (size_t i = 0; i < product.field_count; ++i) {
        if (!receiver || receiver->field_index >= product.field_count ||
            seen[receiver->field_index])
            return false;
        const size_t index = receiver->field_index;
        const NLTypeId type =
            f->context->types[init->type - 1].field_types[index];
        if (!copy_call_receive(plan, frame, receiver, type,
                               product.fields[index]))
            return false;
        seen[index] = true;
        receiver = nl_checked_node_view(f, receiver->next_argument);
    }
    return !receiver;
}

static bool copy_grant_witness(const CopyCallFrame *, const NLCheckedNodeView *,
                               bool, bool);

/* The two results are what the root held and the empty slot at its place. */
static bool copy_call_take(CopyCallPlan *plan, CopyCallFrame *frame,
                           const NLCheckedNodeView *item, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *take = nl_checked_node_view(f, item->initializer);
    const NLCheckedNodeView *old =
        nl_checked_node_view(f, item->first_argument);
    const NLCheckedNodeView *empty =
        old ? nl_checked_node_view(f, old->next_argument) : NULL;
    if (!plan->world_sealed || take->kind != NL_CHECKED_TAKE ||
        take->result_count != 2 || take->argument_count != 2 || !empty ||
        item->argument_count != 2 || empty->next_argument)
        return false;
    const NLCheckedNodeView *pointer =
        nl_checked_node_view(f, take->first_argument);
    const NLCheckedNodeView *ending =
        nl_checked_node_view(f, pointer->next_argument);
    const NLCheckedResult value = take->results[0], slot = take->results[1];
    NLSemanticTypeView from, to;
    NLSemanticValueView held;
    const bool product = nl_ordinary_copy_product_type(c, take->type);
    plan->uses_product |= product;
    plan->uses_usize |= take->type == plan->usize;
    return ending && !ending->next_argument &&
           copy_grant_witness(frame, ending, true, false) &&
           copy_grant_pointer(f, pointer) &&
           nl_semantic_type_view(c, pointer->type, &from) &&
           nl_semantic_type_view(c, slot.type, &to) &&
           to.kind == NL_TYPE_SLOT && from.target == take->type &&
           to.target == take->type && value.type == take->type &&
           nl_allocated_copy_type(c, take->type) &&
           (product
                ? copy_call_product(c, value.type, value.value, &held)
                : copy_call_package(c, value.type, value.value, 0, &held)) &&
           copy_call_expression(plan, frame, take->first_argument, depth + 1) &&
           copy_call_receive(plan, frame, old, value.type, value.value) &&
           copy_call_receive(plan, frame, empty, slot.type, slot.value);
}

static const CopyCallFrame *copy_call_pending_frame(const CopyCallFrame *frame)
{
    while (frame && !frame->bound_trial)
        frame = frame->outer;
    return frame;
}

static bool copy_call_return(CopyCallPlan *plan, CopyCallFrame *frame,
                             const NLCheckedNodeView *item, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *value = nl_checked_node_view(f, item->initializer);
    if (!value || !frame->function || copy_call_source_loan(frame->loan) ||
        value->type != copy_call_declaration(frame->function)->result ||
        !copy_call_expression(plan, frame, item->initializer, depth) ||
        copy_call_pending_frame(frame) ||
        !predicate_return_exit(f, item, value, frame->next_exit,
                               frame->function->body->function_target))
        return false;

    const NLControlExitView *exit =
        nl_control_exit_view(f->exits, frame->next_exit);
    const NLSemanticContext *post =
        nl_control_state_context((NLControlState *)exit->state);
    NLSemanticValueView package;
    if (!post || (exit->values[0].value &&
                  !copy_call_package(post, value->type, exit->values[0].value,
                                     0, &package)))
        return false;
    ++frame->next_exit;
    return true;
}

static bool copy_call_block(CopyCallPlan *, CopyCallFrame *,
                            const NLCheckedNodeView *, size_t);

static bool copy_call_loop_exit(CopyCallPlan *plan, CopyCallFrame *frame,
                                NLCheckedNodeId id,
                                const NLCheckedNodeView *node, size_t depth)
{
    const CopyCallFrame *pending = copy_call_pending_frame(frame);
    if (!frame->loop || (pending && pending->loop == frame->loop) ||
        copy_call_source_loan(frame->loan) !=
            copy_call_source_loan(frame->loop_loan) ||
        copy_call_iteration(frame->fragment) != frame->loop->body)
        return false;
    const bool continuing = node->kind == NL_CHECKED_CONTINUE;
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *loop =
        nl_checked_node_view(frame->loop->owner, frame->loop->site);
    if (!nl_control_scalar_loop_exit(frame->loop, f, id, frame->next_exit,
                                     continuing ? NL_EXIT_CONTINUE
                                                : NL_EXIT_BREAK))
        return false;
    NLCheckedNodeId arg = node->initializer;
    const size_t count = continuing ? frame->loop->count : 1;
    for (size_t i = 0; i < count; ++i) {
        const NLCheckedNodeView *value = nl_checked_node_view(f, arg);
        const NLTypeId type =
            continuing ? frame->loop->body->context
                             ->bindings[frame->loop->parameter + i - 1]
                             .view.type
                       : loop->type;
        if (value->type != type ||
            !copy_call_expression(plan, frame, arg, depth))
            return false;
        if (!continuing && nl_custody_sum_type(f->context, type)) {
            const NLSemanticContext *destination = frame->loop->owner->context;
            const NLValueId result = loop->results[0].value;
            if (copy_call_same_closed_sum(destination, result, destination,
                                          result, type) &&
                (value->result_count != 1 ||
                 !copy_call_same_closed_sum(destination, result, f->context,
                                            value->results[0].value, type)))
                return false;
        }
        arg = value->next_argument;
    }
    if (continuing)
        ++frame->continues;
    else
        ++frame->breaks;
    ++frame->next_exit;
    return true;
}

/* A lexical scope shares the enclosing function's Return target and exit
 * ordinal. Only its completed Copy result can leave its local context. */
static bool copy_call_nested_block(CopyCallPlan *plan, CopyCallFrame *frame,
                                   const NLCheckedNodeView *block, size_t depth)
{
    if (!plan->world_sealed || depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    if (!block->terminates && block->tail) {
        const NLCheckedNodeView *tail =
            nl_checked_node_view(frame->fragment, block->tail);
        if (!tail || tail->result_count != block->result_count ||
            !copy_call_same_result(tail->results[0], block->results[0]))
            return false;
    }
    const size_t visible = plan->visible_count;
    const bool valid = copy_call_block(plan, frame, block, depth + 1);
    plan->visible_count = visible;
    return valid;
}

static bool copy_call_item_input(CopyCallPlan *plan, CopyCallFrame *frame,
                                 const NLCheckedNodeView *item,
                                 const NLCheckedNodeView *value, size_t depth)
{
    if (item->kind == NL_CHECKED_STATEMENT && value &&
        value->kind == NL_CHECKED_TRY_ALLOCATE_ONE && value->symbol) {
        const NLSemanticContext *c = frame->fragment->context;
        NLSemanticBindingView binding;
        /* Ordinary trials share the registered Option and OneBacking. The
         * consuming match authenticates this trial's own target and layout. */
        if (!plan->world_sealed || frame->bound_trial ||
            !value->allocation_trial || value->result_count || !value->type ||
            value->type > c->type_count ||
            !nl_allocated_copy_type(
                c, c->types[value->type - 1].allocated_target) ||
            !nl_allocated_copy_type(c, value->allocation_target) ||
            !nl_semantic_binding_view(c, value->symbol, &binding) ||
            binding.type != value->type ||
            binding.availability != NL_CONSUMED || binding.value)
            return false;
        frame->bound_trial = item->initializer;
        return true;
    }
    NLSemanticTypeView type;
    if (item->kind == NL_CHECKED_BINDING &&
        copy_call_ref_type(frame->fragment->context, value->type, &type)) {
        NLSemanticValueView reference;
        if (copy_call_scoped_value(frame, value, &reference) ||
            (plan->world_sealed &&
             copy_call_link_read_domain(frame, value, &reference)))
            return copy_call_expression(plan, frame, item->initializer, depth);
        if (value->kind == NL_CHECKED_SPAN_ELEMENT)
            return copy_call_span_operation(plan, frame, item->initializer,
                                            depth);
        return copy_call_named_element(plan, frame, value, &reference) ||
               copy_call_element_field(plan, frame, value, &reference) ||
               copy_call_reference(plan, frame, value, &reference);
    }
    return copy_call_expression(plan, frame, item->initializer, depth);
}

/* An explicit Return and a terminating nested expression both end the block.
 * A normal tail is evaluated in this frame. An IF's sole-normal replay is
 * not an executable tail and is never walked as part of its parent. */
static bool copy_call_block(CopyCallPlan *plan, CopyCallFrame *frame,
                            const NLCheckedNodeView *root, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeId incoming_trial = frame->bound_trial;
    size_t seen = 0;
    bool terminates = false;
    for (NLCheckedNodeId id = root->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, id);
        if (terminates || !item || ++seen > root->item_count ||
            seen > nl_checked_node_count(f) ||
            (item->next_item && item->next_item <= id))
            return false;
        if (item->kind == NL_CHECKED_BREAK ||
            item->kind == NL_CHECKED_CONTINUE) {
            if (!copy_call_loop_exit(plan, frame, id, item, depth))
                return false;
            terminates = true;
            id = item->next_item;
            continue;
        }
        if ((item->kind == NL_CHECKED_IF || item->kind == NL_CHECKED_MATCH ||
             item->kind == NL_CHECKED_LOOP) &&
            item->terminates) {
            /* These items carry their own executable control, including a
             * loop whose Continue edges never leave its header. */
            if (!copy_call_expression(plan, frame, id, depth))
                return false;
            terminates = true;
            id = item->next_item;
            continue;
        }
        const bool block_item = item->kind == NL_CHECKED_BLOCK;
        const NLCheckedNodeId init = item->initializer;
        if (!block_item && (!init || init >= id))
            return false;
        const NLCheckedNodeView *value =
            block_item ? item : nl_checked_node_view(f, init);
        if (!value)
            return false;
        if (block_item || (item->kind == NL_CHECKED_STATEMENT &&
                           value->kind == NL_CHECKED_BLOCK)) {
            if (!copy_call_expression(plan, frame, block_item ? id : init,
                                      depth))
                return false;
            terminates = value->terminates;
        } else if (item->kind == NL_CHECKED_RETURN) {
            if (!copy_call_return(plan, frame, item, depth))
                return false;
            terminates = true;
        } else if (item->kind == NL_CHECKED_MULTI_BINDING) {
            if (!copy_call_take(plan, frame, item, depth))
                return false;
        } else {
            if ((item->kind != NL_CHECKED_BINDING &&
                 item->kind != NL_CHECKED_AGGREGATE_BINDING &&
                 item->kind != NL_CHECKED_STATEMENT) ||
                !copy_call_item_input(plan, frame, item, value, depth))
                return false;
            terminates = value->terminates;
            if (terminates ? item->kind != NL_CHECKED_STATEMENT
                           : (item->type != plan->unit || item->result_count ||
                              (item->kind != NL_CHECKED_STATEMENT &&
                               !copy_call_binding(plan, frame, item, value))))
                return false;
        }
        id = item->next_item;
    }
    if (seen != root->item_count)
        return false;
    if (root->tail) {
        const NLCheckedNodeView *tail = nl_checked_node_view(f, root->tail);
        if (terminates || !tail)
            return false;
        if (!copy_call_expression(plan, frame, root->tail, depth))
            return false;
        /* The function root may summarize both Return and normal results.
         * That summary belongs to the call, while the runtime normal path
         * returns the tail evaluated on its own edge. */
        if (!tail->terminates && tail->type != root->type)
            return false;
        terminates = tail->terminates;
    }
    return frame->bound_trial == incoming_trial &&
           terminates == root->terminates &&
           (terminates || root->tail || root->type == plan->unit);
}

/* The site owns its two post-worlds even for repeated calls to its source. */
static bool copy_call_selected_custody(const NLSemanticContext *,
                                       NLCheckedResult, const CopyCallEdge *,
                                       size_t);
static bool copy_call_custody_type(const NLSemanticContext *, NLTypeId);

static bool copy_call_grant_match(CopyCallPlan *plan, CopyCallFrame *frame,
                                  NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *trial = nl_checked_node_view(f, node->initializer);
    NLSemanticTypeView allocated;
    const NLCheckedFragment *arms[2];
    if (!plan->world_sealed || !trial || !trial->allocation_trial ||
        node->initializer >= id || node->item_count != 2 ||
        node->normal_arms > 2 || node->terminates != (node->normal_arms == 0) ||
        !nl_allocated_copy_type(f->context, trial->allocation_target) ||
        !nl_semantic_type_view(f->context, trial->allocation_target,
                               &allocated) ||
        allocated.size != trial->allocation_size ||
        allocated.alignment != trial->allocation_alignment ||
        !nl_h_origin_copy_arms(plan->entry, f, id, arms))
        return false;
    plan->uses_array |=
        nl_fixed_array_type(f->context, trial->allocation_target);
    if (trial->symbol) {
        if (frame->bound_trial != node->initializer)
            return false;
        frame->bound_trial = 0;
    }

    const bool joined_change =
        !node->normal_frame_unchanged && nl_h_custody_copy_match_join(f, id);
    const bool optional_custody =
        node->result_count == 1 && node->normal_arms == 2 &&
        copy_call_custody_type(f->context, node->type);
    plan->uses_grants = true;
    plan->uses_product |=
        nl_ordinary_copy_product_type(f->context, trial->allocation_target);
    plan->uses_usize |= trial->allocation_target == plan->usize;
    frame->arms += 2;
    CopyCallEdge sides[2] = {{0}};
    size_t normal = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = arms[i];
        const NLCheckedNodeView *root = nl_checked_node_view(arm, arm->root);
        const NLCheckedNodeView *block = nl_checked_node_view(arm, root->tail);
        const size_t exits = nl_control_exits_count(arm->exits);
        if (!block || block->kind != NL_CHECKED_BLOCK ||
            root->terminates != block->terminates ||
            (!root->terminates &&
             ((root->normal_frame_unchanged != node->normal_frame_unchanged &&
               !joined_change) ||
              root->type != node->type ||
              root->result_count != node->result_count)) ||
            root->type != block->type ||
            root->result_count != block->result_count ||
            (root->result_count
                 ? !copy_call_same_result(root->results[0], block->results[0])
                 : (!copy_call_empty_result(root->results[0], plan->unit) ||
                    !copy_call_empty_result(block->results[0], plan->unit))) ||
            (root->terminates && !exits) ||
            (exits && !frame->loop &&
             !nl_control_exits_only_return(
                 arm->exits, frame->function->body->function_target)))
            return false;
        sides[i] = copy_call_arm_edge(arm, root);
        CopyCallFrame branch = {.fragment = arm,
                                .outer = frame,
                                .function = frame->function,
                                .loan = frame->loan,
                                .loop = frame->loop,
                                .loop_loan = frame->loop_loan,
                                .first_local = plan->visible_count};
        if (i) {
            NLSemanticBindingView binding;
            if (plan->visible_count == NL_SEMANTIC_MAX_ENTRIES ||
                !nl_semantic_binding_view(arm->context, root->symbol,
                                          &binding) ||
                !copy_grant_bundle(arm->context, binding.type))
                return false;
            copy_call_remember(plan, root->symbol);
        } else if (root->symbol) {
            return false;
        }
        if (!copy_call_block(plan, &branch, block, depth + 1) ||
            branch.calls > arm->body_count || branch.arms > arm->arm_count ||
            !copy_call_consume_arm(frame, &branch, id, i, false))
            return false;
        normal += !root->terminates;
        plan->visible_count = branch.first_local;
    }
    return normal == node->normal_arms &&
           (!optional_custody ||
            copy_call_selected_custody(f->context, node->results[0], sides, 2));
}

/* The result of a function can stand for the owner that any way out hands on.
 * Each executable edge still returns the result from its own checked world.
 * The world of the function went on from its normal edge, whose result it has
 * as it was. */
static bool copy_call_owner_exits(const CopyCallFrame *frame,
                                  const NLCheckedNodeView *root)
{
    const NLCheckedFragment *const f = frame->fragment;
    const size_t returns = nl_control_exits_count(f->exits);
    if (!f->owner_exits_joined) {
        const NLCheckedNodeView *const tail =
            root->terminates ? NULL : nl_checked_node_view(f, root->tail);
        return root->terminates || !returns ||
               !copy_call_custody_type(f->context, root->type) ||
               (tail &&
                copy_call_same_result(tail->results[0], root->results[0]));
    }
    CopyCallEdge *const edges = malloc((returns + 1) * sizeof(*edges));
    if (!edges)
        return false;
    size_t count = 0;
    bool known = true;
    if (!root->terminates) {
        const NLCheckedNodeView *const tail =
            nl_checked_node_view(f, root->tail);
        known = tail && tail->result_count == 1 && tail->type == root->type;
        if (known)
            edges[count++] = (CopyCallEdge){f->context, f->exit_value_prefix,
                                            tail->results[0]};
    }
    for (size_t i = 0; known && i < returns; ++i) {
        const NLControlExitView *const exit = nl_control_exit_view(f->exits, i);
        const NLSemanticContext *const world =
            nl_control_state_context((NLControlState *)exit->state);
        known = exit->kind == NL_EXIT_RETURN &&
                exit->target == f->function_target && exit->count == 1;
        if (known && !world->unreached_return)
            edges[count++] =
                (CopyCallEdge){world, f->exit_value_prefix, exit->values[0]};
    }
    const NLCheckedResult result =
        root->terminates ? root->returned : root->results[0];
    /* As in an arm, a package without a Domain of its own goes by its members.
     */
    const bool custody = copy_call_custody_type(f->context, result.type);
    for (size_t i = 0; known && !custody && i < count; ++i)
        known = edges[i].given.value && edges[i].given.type == result.type;
    known = known && (!custody || copy_call_selected_custody(f->context, result,
                                                             edges, count));
    free(edges);
    return known;
}

static bool copy_call_body(CopyCallPlan *plan, CopyCallFrame *frame,
                           const NLCheckedNodeView *call, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    const NLSyntaxView *syntax =
        nl_syntax_node_view(nl_syntax_tree_root(f->body_owner->syntax));
    if (!root || root->kind != NL_CHECKED_BLOCK || !syntax ||
        syntax->kind != NL_SYNTAX_BLOCK ||
        root->span.start_byte != syntax->span.start_byte ||
        root->span.end_byte != syntax->span.end_byte ||
        !copy_call_block(plan, frame, root, depth) ||
        !copy_call_owner_exits(frame, root) || frame->calls > f->body_count ||
        frame->arms > f->arm_count ||
        frame->next_exit != nl_control_exits_count(f->exits) ||
        frame->loop_returns != nl_control_exits_count(f->loop_returns) ||
        (frame->next_exit &&
         !nl_control_exits_only_return(f->exits, f->function_target)))
        return false;
    const bool unit = call->type == plan->unit;
    if ((!root->terminates && (root->type != call->type ||
                               root->result_count != call->result_count)) ||
        (root->terminates && !frame->next_exit) ||
        (!unit && !copy_call_same_result(root->terminates ? root->returned
                                                          : root->results[0],
                                         call->results[0])))
        return false;
    return root->terminates || root->tail || unit;
}

/* A lexical ref is a loan binder, an exact formal, or a visible Copy
 * of one of those. Bindings enter visibility only after checking the incoming
 * value. The complete world seal authenticates all these reference facts. */
static bool copy_call_reference(const CopyCallPlan *plan,
                                const CopyCallFrame *frame,
                                const NLCheckedNodeView *ref,
                                NLSemanticValueView *capability)
{
    const NLSemanticContext *c = frame->fragment->context;
    NLSemanticTypeView type;
    if (!plan->world_sealed || !copy_call_ref_type(c, ref->type, &type) ||
        (!nl_ordinary_copy_member_type(c, type.target) &&
         !nl_root_pointer_type(c, type.target) &&
         !copy_call_value_product(c, type.target) &&
         !nl_ordinary_copy_sum_type(c, type.target) &&
         !nl_custody_sum_type(c, type.target) &&
         !(type.access == NL_ACCESS_READ &&
           nl_ordinary_sum_type(c, type.target)) &&
         !copy_call_storage_read_type(c, ref->type) &&
         !nl_fixed_array_type(c, type.target)) ||
        ref->kind != NL_CHECKED_IDENTIFIER ||
        ref->value_use != NL_VALUE_COPIED || ref->result_count != 1 ||
        ref->results[0].type != ref->type ||
        (ref->contextually_weakened && !copy_call_read_adaptation(c, ref)) ||
        !nl_semantic_value_view(c, ref->results[0].value, capability) ||
        (ref->contextually_weakened &&
         !copy_call_borrowed_payload(frame, capability->reference) &&
         !copy_call_aggregate_reference(frame, ref, capability)) ||
        capability->type != ref->type || capability->reference_count ||
        !capability->reference.readable ||
        (type.access == NL_ACCESS_WRITE && !capability->reference.writable) ||
        capability->reference.provenance != NL_PROVENANCE_VALID)
        return false;
    const NLReferenceFacts *actual = &capability->reference;
    const bool payload = copy_call_borrowed_payload(frame, *actual);
    for (const CopyCallLoan *active = frame->loan; active;
         active = active->outer) {
        if (active->node->kind == NL_CHECKED_MATCH_ARM) {
            if (active->node->symbol == ref->symbol)
                return payload && actual->scope == active->payload.scope;
            continue;
        }
        const NLCheckedLoanPlan *loan = &active->node->loan;
        NLSemanticPlaceView place;
        if (loan->ref_symbol == ref->symbol)
            return nl_semantic_place_view(c, loan->place, &place) &&
                   type.target == place.type && type.access == loan->access &&
                   actual->place == loan->place &&
                   actual->incarnation == loan->incarnation &&
                   actual->scope == loan->scope &&
                   !actual->occurrence_dependency;
    }
    const NLCheckedFragment *owner =
        copy_call_visible(plan, frame, ref->symbol);
    NLSemanticValueView member;
    if ((!copy_call_scalar(plan, c, type.target) && !payload &&
         !copy_call_value_product(c, type.target) &&
         !((nl_ordinary_copy_sum_type(c, type.target) ||
            nl_custody_sum_type(c, type.target) ||
            (type.access == NL_ACCESS_READ &&
             nl_ordinary_sum_type(c, type.target)) ||
            copy_call_storage_read_type(c, ref->type) ||
            nl_fixed_array_type(c, type.target)) &&
           copy_call_root_loan(frame, actual)) &&
         !((nl_link_type(c, type.target) ||
            nl_root_pointer_type(c, type.target) ||
            nl_fixed_array_type(c, type.target)) &&
           copy_call_aggregate_reference(frame, ref, &member))) ||
        !owner)
        return false;
    NLSemanticBindingView binding, declared;
    NLSemanticValueView original;
    if (!nl_semantic_binding_view(c, ref->symbol, &binding) ||
        !nl_semantic_binding_view(owner->context, ref->symbol, &declared) ||
        binding.type != ref->type || declared.type != binding.type ||
        declared.place != binding.place || declared.value != binding.value ||
        (owner != frame->fragment &&
         binding.value > frame->fragment->branch_value_prefix) ||
        !nl_semantic_value_view(c, binding.value, &original))
        return false;
    return copy_call_reference_copy(original, *capability);
}

/* An element ref can be passed as it is issued, or from its name. */
static bool copy_call_element_actual(const CopyCallPlan *plan,
                                     const CopyCallFrame *frame,
                                     const NLCheckedNodeView *actual,
                                     NLSemanticValueView *capability)
{
    const NLSemanticContext *c = frame->fragment->context;
    if (actual->kind == NL_CHECKED_FIELD_REF)
        return copy_call_element_field(plan, frame, actual, capability);
    if (actual->kind != NL_CHECKED_SPAN_ELEMENT)
        return copy_call_named_element(plan, frame, actual, capability);
    return plan->world_sealed && actual->result_count == 1 &&
           nl_semantic_value_view(c, actual->results[0].value, capability) &&
           capability->type == actual->type;
}

/* The call made up a local for the element that the caller lent. The body has
 * no more access to it than the caller has to the element. */
static bool copy_call_stand_in(const NLSemanticContext *c, NLTypeId formal,
                               NLValueId bound, NLSemanticValueView given)
{
    NLSemanticTypeView type;
    NLSemanticValueView value;
    NLSemanticPlaceView place;
    return copy_call_ref_type(c, formal, &type) &&
           nl_semantic_value_view(c, bound, &value) && value.type == formal &&
           !value.reference_count && value.reference.scope &&
           nl_semantic_place_view(c, value.reference.place, &place) &&
           place.stand_in && place.independent_root &&
           place.type == type.target &&
           place.incarnation == value.reference.incarnation &&
           value.reference.writable == (type.access == NL_ACCESS_WRITE) &&
           (!value.reference.writable || nl_sem_ref_fact(given, 0).writable);
}

static bool copy_call_invocation(CopyCallPlan *plan, CopyCallFrame *frame,
                                 NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    if (!call->body_backed || !call->function ||
        call->function > c->function_count)
        return false;
    const NLFunctionEntry *decl = &c->functions[call->function - 1];
    const NLCheckedFragment *body = nl_h_custody_observe_body(f, id);
    /* Such a call saw the signature. Another entry has the body, and no answer
     * stands for either. */
    const NLFunctionBody *const told = nl_summary_body(c, call->function);
    const bool cycle =
        body && decl->summary && body->body_owner == decl->summary;
    const bool summary = cycle || (body && told && body->body_owner == told);
    const NLFunctionBody *const owner = cycle     ? decl->summary
                                        : summary ? told
                                                  : decl->body;
    NLSemanticTypeView pointer;
    if ((call->answered
             ? body || !plan->world_sealed || decl->summary
             : !body || body->context != c || body->h_origin != f->h_origin ||
                   !owner || body->body_owner != owner ||
                   body->source != owner->source) ||
        !decl->body || !decl->body->syntax ||
        nl_syntax_tree_source(decl->body->syntax) != decl->body->source ||
        decl->kind != NL_CHECKED_REGISTERED_CALL ||
        decl->count != call->argument_count ||
        decl->count != decl->body->count ||
        decl->count > NL_SEMANTIC_MAX_PARAMETERS ||
        (decl->count && !decl->parameters) || decl->result != call->type ||
        decl->caller_effects || decl->hidden_dependencies ||
        !predicate_name(f, call->name, decl->name))
        return false;

    const NLSymbolId first = nl_h_custody_exact_formals(f, id);
    NLCheckedNodeId arg = call->first_argument;
    /* CHECK recorded the exact ordered bindings before the body began. A
     * written product has a successor package in the same formal place. */
    for (size_t i = 0; i < decl->count; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(f, arg);
        if (!actual || arg == id ||
            actual->parameter_type != decl->parameters[i] ||
            ((copy_grant_bundle(c, actual->type) ||
              copy_grant_handle(c, actual->type) ||
              actual->type == nl_semantic_domain_type(c)) &&
             !copy_grant_owner_actual(plan, c, actual)))
            return false;
        NLSemanticValueView capability;
        const bool adapts = actual->type != decl->parameters[i];
        const bool span = nl_semantic_type_view(c, actual->type, &pointer) &&
                          pointer.kind == NL_TYPE_SPAN;
        const bool aggregate_ref =
            copy_call_aggregate_reference(frame, actual, &capability);
        const bool payload_ref =
            !aggregate_ref &&
            copy_call_reference(plan, frame, actual, &capability) &&
            copy_call_borrowed_payload(frame, capability.reference);
        const bool element =
            !aggregate_ref && !payload_ref &&
            copy_call_element_actual(plan, frame, actual, &capability);
        if (adapts && !(span ? copy_call_span_adaptation(c, actual)
                             : (aggregate_ref || payload_ref || element) &&
                                   copy_call_read_adaptation(c, actual)))
            return false;
        const bool materialized_unit = actual->type == plan->unit &&
                                       !actual->result_count &&
                                       !actual->terminates;
        if (actual->result_count != 1 && !materialized_unit)
            return false;
        NLSemanticTypeView ref;
        if (copy_call_ref_type(c, actual->type, &ref)) {
            if (element) {
                if (actual->kind == NL_CHECKED_SPAN_ELEMENT &&
                    !copy_call_span_operation(plan, frame, arg, depth + 1))
                    return false;
            } else if (aggregate_ref ||
                       (plan->world_sealed &&
                        copy_call_domain_witness(frame, actual))) {
                if (!copy_call_expression(plan, frame, arg, depth + 1))
                    return false;
            } else if (payload_ref) {
                /* The binder's open payload scope covers the whole call. */
            } else if (copy_grant_ref_domain(frame, actual) ||
                       !copy_call_scalar(plan, c, ref.target) ||
                       !copy_call_reference(plan, frame, actual, &capability) ||
                       (ref.access == NL_ACCESS_READ &&
                        !copy_call_root_loan(frame, &capability.reference)))
                return false;
        } else if (!copy_call_expression(plan, frame, arg, depth + 1)) {
            return false;
        }
        if (call->answered) {
            arg = actual->next_argument;
            continue;
        }
        if (!first || first + i > c->binding_count)
            return false;
        const NLBindingEntry *formal = &c->bindings[first + i - 1];
        if (!formal->hidden || !formal->name ||
            strcmp(formal->name, owner->parameter_names[i]) != 0 ||
            formal->view.type != decl->parameters[i])
            return false;
        if (nl_span_option_type(c, actual->type)) {
            NLSemanticValueView given, bound, part;
            if (!copy_call_package(c, actual->type, actual->results[0].value, 0,
                                   &given) ||
                !copy_call_package(c, formal->view.type, formal->view.value, 0,
                                   &bound) ||
                given.variant != bound.variant ||
                !nl_semantic_value_view(c, nl_span_option_payload(bound),
                                        &part) ||
                !nl_span_package(c, part) ||
                !copy_call_array_loan(frame, &part.reference))
                return false;
            if (given.sum_payload) {
                if (!nl_semantic_value_view(c, given.sum_payload, &capability))
                    return false;
                if (!copy_call_array_loan(frame, &capability.reference) ||
                    !copy_call_formal_span(c, capability, part))
                    return false;
            }
        } else if (span) {
            NLSemanticValueView bound;
            if (!nl_semantic_value_view(c, actual->results[0].value,
                                        &capability) ||
                !copy_call_array_loan(frame, &capability.reference) ||
                !nl_semantic_value_view(c, formal->view.value, &bound))
                return false;
            capability.type = formal->view.type;
            if (!copy_call_formal_span(c, capability, bound) ||
                !copy_call_array_loan(frame, &bound.reference))
                return false;
        } else if ((aggregate_ref || element) &&
                   copy_call_stand_in(c, formal->view.type, formal->view.value,
                                      capability)) {
            /* CHECK gives what the body wrote back to every candidate. */
        } else if (adapts) {
            NLSemanticValueView bound;
            capability.type = formal->view.type;
            if (!nl_semantic_value_view(c, formal->view.value, &bound) ||
                !copy_call_reference_copy(capability, bound))
                return false;
        } else if (materialized_unit) {
            /* The exact-formals receipt identifies CHECK's callee-local
             * materialization. The actual has no value ID to compare. */
            NLSemanticValueView package;
            if (!plan->world_sealed ||
                !copy_call_package(c, plan->unit, formal->view.value, 0,
                                   &package) ||
                package.scalar_known || package.scalar_value)
                return false;
        } else if (body->without_numbers && ref.kind != NL_TYPE_REF) {
            /* The body holds for every value of the type. */
            if (actual->type != formal->view.type)
                return false;
        } else if (formal->view.value != actual->results[0].value) {
            NLSemanticPlaceView root;
            if ((!copy_call_value_product(c, actual->type) &&
                 !nl_fixed_array_type(c, actual->type) &&
                 !copy_call_sum_local(c, formal->view.place, actual->type,
                                      &root) &&
                 !copy_call_scalar_root(c, formal->view.place, actual->type,
                                        &root)) ||
                !copy_call_written(body, first + i))
                return false;
        }
        arg = actual->next_argument;
    }
    if (call->answered) {
        plan->awaited[call->function - 1] = true;
        plan->needs_shared_body[call->function - 1] = true;
        return !arg;
    }
    if (arg || ++frame->calls > f->body_count ||
        decl->count > NL_SEMANTIC_MAX_ENTRIES - plan->visible_count)
        return false;

    CopyCallFrame entered = {.fragment = body,
                             .caller = frame,
                             .call = id,
                             .first_local = plan->visible_count};
    for (size_t i = 0; i < decl->count; ++i)
        copy_call_remember(plan, first + i);
    CopyCallFunction fn = {
        .id = call->function, .body = body, .first_formal = first};
    entered.function = &fn;
    const size_t sites = plan->custody_sites;
    if (!copy_call_body(plan, &entered, call, depth + 1))
        return false;
    plan->visible_count = entered.first_local;
    plan->recurses |= decl->summary != NULL;
    plan->told[call->function - 1] |= decl->summary || summary;
    if (summary) {
        plan->needs_shared_body[call->function - 1] = true;
        return true;
    }
    /* A custody case fixes an actual variant, including through a callee.
     * Keep its entire checked invocation separate from shared source bodies. */
    const bool instance = frame->function && sites != plan->custody_sites;
    for (size_t i = 0; i < plan->count; ++i)
        if (plan->functions[i].id == call->function &&
            (instance ? (plan->functions[i].instance &&
                         plan->functions[i].body == body)
                      : !plan->functions[i].instance))
            return true;
    if (plan->count == NL_SEMANTIC_MAX_ENTRIES)
        return false;
    if (instance)
        fn.instance = plan->count + 1;
    plan->functions[plan->count++] = fn;
    return true;
}

/* This arm of a match hands on the owner that the match took apart, which it
 * can have changed, or the owner has ended there. */
static bool copy_call_kept_or_closed(const NLSemanticContext *c, NLValueId id,
                                     const NLCheckedFragment *arm,
                                     const NLCheckedNodeView *root)
{
    size_t fields[3];
    const NLValueId kept =
        !root->terminates && root->result_count == 1
            ? copy_call_carried_owner(arm->context, root->results[0], fields)
            : 0;
    return root->terminates ||
           (kept && copy_call_same_allocation(c, id, arm->context, kept)) ||
           copy_call_closed_owner(c, id, arm->context, c->value_count);
}

static bool copy_call_custody_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_custody_sum_type(c, type) || nl_custody_owner_type(c, type);
}

/* Each arm hands on a whole owner or none under the tags of the result, and
 * an owner from before the arms has ended in the other arm or is handed on
 * there too. The result is the owner that every arm with one hands on, or it
 * has an identity that no arm issued. */
static bool copy_call_selected_custody(const NLSemanticContext *c,
                                       NLCheckedResult chosen,
                                       const CopyCallEdge *edges, size_t count)
{
    size_t fields[3];
    const NLValueId result = copy_call_carried_owner(c, chosen, fields);
    if (c->definition_owner_values ||
        (!result && nl_custody_owner_type(c, chosen.type)))
        return false;
    const NLSemanticValueView
        outcome = c->values[chosen.value - 1],
        selected = c->values[(result ? result : chosen.value) - 1];
    size_t supplied = 0, same = 0;
    /* Above its prefix an edge numbers its values on its own, so the same
     * numbers there do not tell the same owner. */
    bool issued = true;
    for (size_t i = 0; i < count; ++i) {
        const NLSemanticContext *const post = edges[i].world;
        const size_t prefix = edges[i].prefix;
        const NLCheckedResult given = edges[i].given;
        size_t roles[3];
        if (!given.value || given.type != chosen.type)
            return false;
        issued &= result && selected.fields[fields[1]] > prefix &&
                  selected.fields[fields[2]] > prefix;
        const NLValueId payload = copy_call_carried_owner(post, given, roles);
        if (payload != given.value) {
            size_t variant = 0;
            uint64_t tags = 0, owned = 0;
            if (nl_custody_sum_cases(post, given.value, &owned, &tags)) {
                tags |= owned;
            } else {
                if (!nl_ordinary_sum_package(post, chosen.type, given.value))
                    return false;
                variant = post->values[given.value - 1].variant;
            }
            if (variant)
                tags |= nl_sem_variant_bit(variant);
            for (size_t tag = 1;
                 tag <= c->types[chosen.type - 1].view.variant_count; ++tag)
                if ((tags & nl_sem_variant_bit(tag)) &&
                    (outcome.variant ? outcome.variant != tag
                                     : nl_sem_absent_variant(&outcome, tag)))
                    return false;
            if (!payload) {
                if (owned ||
                    (variant &&
                     !nl_custody_copy_payload(
                         post,
                         c->types[chosen.type - 1].variant_types[variant - 1],
                         post->values[given.value - 1].sum_payload)))
                    return false;
                continue;
            }
        }
        if (!result || post->values[payload - 1].type != selected.type)
            return false;
        ++supplied;
        const bool shared =
            post->values[payload - 1].fields[roles[1]] <= prefix;
        const bool kept = copy_call_same_owner(post, payload, c, result);
        same += kept;
        issued &= !(kept && shared);
        for (size_t j = 0; shared && j < count; ++j) {
            const NLSemanticContext *const other = edges[j].world;
            const NLValueId peer =
                copy_call_carried_owner(other, edges[j].given, roles);
            if (!(peer &&
                  copy_call_same_allocation(post, payload, other, peer)) &&
                !copy_call_closed_owner_beside(post, payload, other, prefix,
                                               peer))
                return false;
        }
    }
    return result ? supplied && (same == supplied || issued) : !supplied;
}

/* Check the actual forked arms. The normal result and the enclosing
 * function exit have different destinations; the parent's replay has none. */
static bool copy_call_selection(CopyCallPlan *plan, CopyCallFrame *frame,
                                NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    NLCheckedIfParts parts;
    if (!plan->world_sealed || !nl_checked_if_parts(f, id, &parts) ||
        !copy_call_expression(plan, frame, parts.choice->initializer,
                              depth + 1))
        return false;

    const NLCheckedNodeView *choice = parts.choice;
    size_t fields[3];
    if (!choice->tail && choice->result_count == 1 &&
        copy_call_carried_owner(f->context, choice->results[0], fields) &&
        (choice->terminates ||
         !copy_call_selected_custody(
             f->context, choice->results[0],
             (CopyCallEdge[]){
                 copy_call_arm_edge(parts.arms[0].fragment, parts.arms[0].root),
                 copy_call_arm_edge(parts.arms[1].fragment,
                                    parts.arms[1].root)},
             2)))
        return false;
    if (choice->name.start_byte != choice->name.end_byte) {
        NLCheckedNodeId right;
        size_t decisive;
        if (!nl_logical_right_arm(f, id, &decisive, &right))
            return false;
    }
    if (choice->terminates && (choice->type || choice->result_count))
        return false;
    if (choice->tail) {
        const NLCheckedNodeView *replay = nl_checked_node_view(f, choice->tail);
        if (!replay || replay->kind != NL_CHECKED_BLOCK || replay->terminates ||
            replay->type != choice->type ||
            replay->result_count != choice->result_count ||
            !copy_call_same_result(replay->results[0], choice->results[0]))
            return false;
    }
    frame->arms += 2;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedIfArmParts *edge = &parts.arms[i];
        const NLCheckedFragment *arm = edge->fragment;
        const NLCheckedNodeView *root = edge->root, *block = edge->block;
        if (arm->h_origin != f->h_origin || arm->context == f->context ||
            !copy_call_context(arm->context) ||
            root->span.start_byte != block->span.start_byte ||
            root->span.end_byte != block->span.end_byte ||
            root->result_count != block->result_count ||
            !copy_call_same_result(root->results[0], block->results[0]) ||
            (!root->terminates && root->type != choice->type))
            return false;
        if (!root->terminates) {
            const NLCheckedResult result =
                root->result_count ? root->results[0]
                                   : (NLCheckedResult){root->type, 0};
            if (!nl_h_custody_normal_if_edge(f, id, i, arm, arm->context,
                                             result))
                return false;
        }
        CopyCallFrame branch = {.fragment = arm,
                                .outer = frame,
                                .function = frame->function,
                                .loan = frame->loan,
                                .loop = frame->loop,
                                .loop_loan = frame->loop_loan,
                                .first_local = plan->visible_count};
        if (!copy_call_block(plan, &branch, block, depth + 1) ||
            branch.calls > arm->body_count || branch.arms > arm->arm_count ||
            !copy_call_consume_arm(frame, &branch, id, i, !frame->loop))
            return false;
        plan->visible_count = branch.first_local;
    }
    return true;
}

static bool copy_call_scalar_loop(CopyCallPlan *plan, CopyCallFrame *frame,
                                  NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    NLScalarLoopView loop;
    if (!plan->world_sealed || !nl_ordinary_loop_result(f->context, node) ||
        !nl_control_scalar_loop(f, id, &loop) ||
        loop.count > NL_SEMANTIC_MAX_ENTRIES - plan->visible_count)
        return false;
    NLCheckStatus status = nl_loop_relations_replay(loop.body);
    if (status == NL_CHECK_OK && nl_linear_break_scalar_cycle(f, id)) {
        NLLinearBreakView receipt;
        status = nl_linear_break_validate(f, id, &receipt);
    }
    if (status != NL_CHECK_OK) {
        plan->range_oom |= status == NL_CHECK_OUT_OF_MEMORY;
        return false;
    }
    for (NLCheckedNodeId arg = node->first_argument; arg;
         arg = nl_checked_node_view(f, arg)->next_argument)
        if (!copy_call_expression(plan, frame, arg, depth + 1))
            return false;
    const NLCheckedNodeView *root =
        nl_checked_node_view(loop.body, loop.body->root);
    if (!root || root->kind != NL_CHECKED_BLOCK || !root->terminates)
        return false;
    CopyCallFrame iteration = {.fragment = loop.body,
                               .outer = frame,
                               .function = frame->function,
                               .loan = frame->loan,
                               .loop = &loop,
                               .loop_loan = frame->loan,
                               .first_local = plan->visible_count};
    for (size_t i = 0; i < loop.count; ++i)
        copy_call_remember(plan, loop.parameter + i);
    const bool valid =
        copy_call_block(plan, &iteration, root, depth + 1) &&
        iteration.arms <= loop.body->arm_count &&
        iteration.calls <= loop.body->body_count &&
        iteration.next_exit == nl_control_exits_count(loop.body->exits) &&
        iteration.breaks == node->break_edges &&
        iteration.continues == node->continue_edges &&
        iteration.next_exit ==
            iteration.breaks + iteration.continues + node->return_edges;
    plan->visible_count = iteration.first_local;
    if (valid) {
        ++frame->arms;
        frame->next_exit += node->return_edges;
        frame->loop_returns += node->return_edges;
    }
    return valid;
}

static bool copy_call_sum_constructor(CopyCallPlan *plan, CopyCallFrame *frame,
                                      const NLCheckedNodeView *node,
                                      size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    NLSemanticValueView package;
    if (!plan->world_sealed || !nl_ordinary_sum_type(f->context, node->type) ||
        node->result_count != 1 || node->results[0].type != node->type ||
        !copy_call_package(f->context, node->type, node->results[0].value, 0,
                           &package) ||
        !node->variant || node->variant != package.variant)
        return false;
    const NLTypeEntry *entry = &f->context->types[node->type - 1];
    const NLTypeId payload_type = entry->variant_types[node->variant - 1];
    if (!payload_type)
        return !node->initializer && !package.sum_payload;
    const NLCheckedNodeView *operand =
        nl_checked_node_view(f, node->initializer);
    return operand && operand->type == payload_type &&
           (payload_type == plan->unit && !operand->result_count
                ? !operand->terminates
                : operand->result_count == 1 &&
                      operand->results[0].type == payload_type &&
                      operand->results[0].value == package.sum_payload) &&
           copy_call_expression(plan, frame, node->initializer, depth + 1);
}

static bool copy_call_borrowed_binder(const NLCheckedFragment *arm,
                                      const NLCheckedNodeView *root,
                                      NLTypeId target,
                                      NLSemanticTypeView parent_type,
                                      NLReferenceFacts parent,
                                      CopyCallLoan *loan)
{
    const NLSemanticContext *c = arm->context;
    NLSemanticBindingView binding;
    NLSemanticTypeView type;
    NLSemanticValueView value;
    NLSemanticPlaceView place;
    NLSemanticScopeView scope;
    NLSemanticOccurrenceView occurrence;
    if (!nl_semantic_binding_view(c, root->symbol, &binding) ||
        !copy_call_ref_type(c, binding.type, &type) || type.target != target ||
        type.access != parent_type.access ||
        !nl_semantic_value_view(c, binding.value, &value))
        return false;
    const NLReferenceFacts ref = value.reference;
    if (!copy_call_reference_copy(
            (NLSemanticValueView){.type = binding.type, .reference = ref},
            value) ||
        ref.provenance != NL_PROVENANCE_VALID || !ref.readable ||
        ref.writable != (type.access == NL_ACCESS_WRITE) ||
        !nl_semantic_scope_view(c, ref.scope, &scope) || scope.active ||
        scope.parent != parent.scope || scope.parent_authority ||
        !nl_semantic_occurrence_view(c, ref.occurrence_dependency,
                                     &occurrence) ||
        occurrence.root != parent.place ||
        occurrence.variant != root->variant ||
        occurrence.payload_place != ref.place ||
        !nl_semantic_place_view(c, ref.place, &place) || place.type != target ||
        place.parent_sum != parent.place ||
        place.incarnation != ref.incarnation)
        return false;
    loan->payload = ref;
    if (nl_ordinary_copy_sum_type(c, parent_type.target))
        return true;

    /* The affine payload can loan only its existing Domain. Its package and
     * the selected parent must both come from this arm's entry world. */
    NLSemanticPlaceView sum;
    NLSemanticValueView held, token;
    NLSemanticDomainView domain;
    NLSemanticScopeView parent_scope;
    if (target != nl_semantic_domain_type(c) || ref.writable ||
        !occurrence.live || !place.live ||
        !nl_semantic_scope_view(c, parent.scope, &parent_scope) ||
        !parent_scope.active ||
        !nl_semantic_place_view(c, parent.place, &sum) || !sum.live ||
        sum.incarnation != parent.incarnation ||
        sum.payload_occurrence != ref.occurrence_dependency ||
        sum.current_value > arm->branch_value_prefix ||
        !nl_semantic_value_view(c, sum.current_value, &held) ||
        held.type != parent_type.target || held.variant != root->variant ||
        held.sum_payload != place.current_value ||
        place.current_value > arm->branch_value_prefix ||
        !nl_semantic_value_view(c, place.current_value, &token) ||
        token.type != target ||
        !nl_semantic_domain_view(c, token.domain, &domain) || !domain.live ||
        domain.value != place.current_value)
        return false;
    loan->grant_domain = token.domain;
    return true;
}

static bool copy_call_sum_value_binder(const NLCheckedFragment *arm,
                                       NLSymbolId symbol, NLTypeId type,
                                       NLValueId payload)
{
    const NLSemanticContext *c = arm->context;
    NLSemanticBindingView binding;
    if (!nl_semantic_binding_view(c, symbol, &binding) || binding.type != type)
        return false;
    if (!payload)
        return binding.value > arm->branch_value_prefix;
    if (binding.value == payload)
        return true;
    /* The source-owned binder is mutable through an ordinary loan. Its
     * final package may differ from the payload installed on arm entry. */
    NLSemanticValueView original, current;
    return copy_call_written(arm, symbol) &&
           copy_call_package(c, type, payload, 0, &original) &&
           copy_call_package(c, type, binding.value, 0, &current);
}

/* The arms were checked with a local that stands for the element. */
static bool copy_call_matched_element(CopyCallPlan *plan, CopyCallFrame *frame,
                                      const NLCheckedNodeView *match,
                                      NLSemanticValueView *out, size_t depth)
{
    const NLSemanticContext *const c = frame->fragment->context;
    const NLCheckedNodeView *const input =
        nl_checked_node_view(frame->fragment, match->initializer);
    NLSemanticValueView given;
    return copy_call_element_actual(plan, frame, input, &given) &&
           (input->kind != NL_CHECKED_SPAN_ELEMENT ||
            copy_call_span_operation(plan, frame, match->initializer,
                                     depth + 1)) &&
           copy_call_stand_in(c, input->type, match->element_match, given) &&
           nl_semantic_value_view(c, match->element_match, out);
}

static bool copy_call_sum_match(CopyCallPlan *plan, CopyCallFrame *frame,
                                NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *match = nl_checked_node_view(f, id);
    const NLCheckedNodeView *input =
        nl_checked_node_view(f, match->initializer);
    const bool borrowed = match->borrowed_match;
    NLSemanticValueView value;
    NLSemanticTypeView mode = {0};
    if (!plan->world_sealed || !input || input->result_count != 1)
        return false;
    NLTypeId type = input->type;
    const bool changed_normal =
        !match->terminates && !match->normal_frame_unchanged;
    const bool joined_change =
        changed_normal && nl_h_custody_copy_match_join(f, id);
    const bool custody_result = changed_normal && !match->tail &&
                                match->result_count == 1 &&
                                copy_call_custody_type(f->context, match->type);
    bool owned_replay = false;
    if (borrowed) {
        if (!copy_call_ref_type(f->context, input->type, &mode) ||
            !(match->element_match
                  ? copy_call_matched_element(plan, frame, match, &value, depth)
                  : copy_call_reference(plan, frame, input, &value) &&
                        (copy_call_root_loan(frame, &value.reference) ||
                         copy_call_borrowed_payload(frame, value.reference))) ||
            match->tail ||
            (match->terminates && (match->type || match->result_count)))
            return false;
        type = mode.target;
        plan->uses_sum = true;
    } else if (!copy_call_expression(plan, frame, match->initializer,
                                     depth + 1) ||
               !copy_call_package(f->context, type, input->results[0].value, 0,
                                  &value)) {
        return false;
    } else {
        owned_replay = !match->terminates && match->tail && value.variant &&
                       nl_ordinary_sum_type(f->context, type) &&
                       !f->context->types[type - 1].view.is_copy;
        if (match->terminates
                ? (match->type || match->result_count)
                : (!match->normal_frame_unchanged && match->normal_arms != 1 &&
                   !joined_change && !owned_replay && !custody_result))
            return false;
    }
    if (!nl_ordinary_sum_type(f->context, type))
        return false;
    const NLTypeEntry *sum = &f->context->types[type - 1];
    if (borrowed && !sum->view.is_copy && mode.access != NL_ACCESS_READ)
        return false;
    const NLFunctionEntry *const terminal =
        frame->function ? copy_call_declaration(frame->function) : NULL;
    const size_t formal = terminal && input->kind == NL_CHECKED_IDENTIFIER &&
                                  input->symbol >= frame->function->first_formal
                              ? input->symbol - frame->function->first_formal
                              : SIZE_MAX;
    const bool held_formal = terminal && terminal->body &&
                             formal < terminal->count &&
                             terminal->parameters[formal] == type;
    const bool custody_case =
        !borrowed && !sum->view.is_copy && match->item_count == 1 &&
        match->variant && match->variant == value.variant &&
        !f->context->definition_owner_values &&
        ((!value.sum_payload && match->variant <= sum->view.variant_count &&
          !sum->variant_types[match->variant - 1] &&
          nl_custody_sum_type(f->context, type)) ||
         (held_formal && (terminal->body->custody_cases &
                          nl_sem_variant_bit(match->variant))));
    size_t entered = 0;
    uint64_t owned = 0, empty = 0;
    const bool optional_custody =
        !borrowed && nl_custody_sum_cases(f->context, input->results[0].value,
                                          &owned, &empty);
    const uint64_t possible = owned | empty;
    for (size_t tag = 1; tag <= sum->view.variant_count; ++tag)
        entered += (possible & nl_sem_variant_bit(tag)) != 0;
    if (optional_custody &&
        (match->item_count != entered ||
         (!match->terminates && !joined_change && !custody_result &&
          (owned || !match->normal_frame_unchanged)) ||
         f->context->definition_owner_values))
        return false;
    if (optional_custody && match->item_count != sum->view.variant_count &&
        (!held_formal || (possible & ~terminal->body->custody_cases)))
        return false;
    if (match->item_count != sum->view.variant_count && !custody_case &&
        !optional_custody)
        return false;
    plan->custody_sites += custody_case || optional_custody;
    if (!borrowed && !joined_change &&
        (match->normal_arms == 1 || owned_replay)) {
        const NLCheckedNodeView *replay = nl_checked_node_view(f, match->tail);
        if (!replay || replay->kind != NL_CHECKED_BLOCK || replay->terminates ||
            replay->type != match->type ||
            replay->result_count != match->result_count ||
            !copy_call_same_result(replay->results[0], match->results[0]))
            return false;
    }
    bool seen[NL_SEMANTIC_MAX_VARIANTS] = {false};
    CopyCallEdge sides[NL_SEMANTIC_MAX_VARIANTS] = {{0}};
    size_t normal = 0;
    frame->arms += match->item_count;
    for (size_t i = 0; i < match->item_count; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(f, id, i);
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        if (!arm || arm->h_origin != f->h_origin || arm->source != f->source ||
            !copy_call_context(arm->context) || arm->context == f->context ||
            !root || root->kind != NL_CHECKED_MATCH_ARM || !root->variant ||
            (custody_case && (root->variant != match->variant ||
                              arm->context->definition_owner_values)) ||
            root->variant > sum->view.variant_count ||
            (optional_custody &&
             !(possible & nl_sem_variant_bit(root->variant))) ||
            seen[root->variant - 1])
            return false;
        if (optional_custody) {
            const bool holds = (owned & nl_sem_variant_bit(root->variant)) != 0;
            if (holds && !root->symbol)
                return false;
            if (owned &&
                (custody_result
                     ? !copy_call_kept_or_closed(f->context, value.sum_payload,
                                                 arm, root) ||
                           !copy_call_closed_owner_exits(
                               f->context, value.sum_payload, arm->exits) ||
                           !copy_call_closed_owner_exits(
                               f->context, value.sum_payload, arm->loop_returns)
                     : !copy_call_closed_owner_arm(f->context,
                                                   value.sum_payload, arm,
                                                   root->terminates)))
                return false;
            if (!holds && root->symbol &&
                !nl_custody_same_copy_payload(
                    f->context, nl_sem_payload_bounds(&value, root->variant),
                    arm->context, arm->result_match_payload,
                    sum->variant_types[root->variant - 1]))
                return false;
        }
        if (arm->result_match_parent != f || arm->result_match_node != id ||
            arm->result_match_arm_index != i)
            return false;
        seen[root->variant - 1] = true;
        const NLCheckedNodeView *block =
            nl_checked_node_view(arm, root->initializer);
        if (!block || block->kind != NL_CHECKED_BLOCK ||
            root->terminates != block->terminates ||
            root->type != block->type ||
            root->result_count != block->result_count ||
            !copy_call_same_result(root->results[0], block->results[0]) ||
            !copy_call_same_result(root->returned, block->returned) ||
            (!root->terminates && (root->type != match->type ||
                                   root->result_count != match->result_count)))
            return false;
        if (!root->terminates)
            sides[normal] = copy_call_arm_edge(arm, root);
        normal += !root->terminates;
        CopyCallFrame branch = {.fragment = arm,
                                .outer = frame,
                                .function = frame->function,
                                .loan = frame->loan,
                                .loop = frame->loop,
                                .loop_loan = frame->loop_loan,
                                .first_local = plan->visible_count};
        /* The implicit payload scope adds a reference without opening a
         * source loan. */
        CopyCallLoan payload_scope = {.node = root, .outer = frame->loan};
        if (root->symbol) {
            const NLTypeId type = sum->variant_types[root->variant - 1];
            if (!type || root->symbol != match->match_binding_prefix + 1 ||
                plan->visible_count == NL_SEMANTIC_MAX_ENTRIES ||
                (borrowed
                     ? !copy_call_borrowed_binder(arm, root, type, mode,
                                                  value.reference,
                                                  &payload_scope)
                     : !copy_call_sum_value_binder(
                           arm, root->symbol, type,
                           value.variant == root->variant ||
                                   (optional_custody &&
                                    (owned & nl_sem_variant_bit(root->variant)))
                               ? value.sum_payload
                               : 0)))
                return false;
            if (!borrowed &&
                f->context->types[type - 1].view.kind == NL_TYPE_SPAN) {
                NLSemanticBindingView binding;
                NLSemanticValueView given, used;
                if (!nl_semantic_value_view(
                        f->context, nl_span_option_payload(value), &given) ||
                    !nl_semantic_binding_view(arm->context, root->symbol,
                                              &binding) ||
                    !nl_semantic_value_view(arm->context, binding.value,
                                            &used) ||
                    !copy_call_reference_copy(given, used))
                    return false;
            }
            if (!borrowed && !value.variant &&
                nl_root_pointer_type(f->context, type)) {
                const NLValueId proof =
                    nl_sem_payload_bounds(&value, root->variant);
                NLSemanticBindingView binding;
                NLSemanticValueView assumed, used;
                if (proof &&
                    (!nl_semantic_value_view(f->context, proof, &assumed) ||
                     assumed.carrier != NL_CARRIER_ENDED ||
                     !nl_link_pointer_package(f->context, type, assumed) ||
                     !nl_semantic_binding_view(arm->context, root->symbol,
                                               &binding) ||
                     !nl_semantic_value_view(arm->context, binding.value,
                                             &used) ||
                     !copy_call_arm_link(arm->context, assumed, used)))
                    return false;
            }
            if (borrowed)
                branch.loan = &payload_scope;
            copy_call_remember(plan, root->symbol);
        }
        if (!copy_call_block(plan, &branch, block, depth + 1) ||
            branch.calls > arm->body_count || branch.arms > arm->arm_count ||
            (root->terminates && !branch.next_exit && !branch.loop_returns) ||
            !copy_call_consume_arm(frame, &branch, id, i, !frame->loop))
            return false;
        plan->visible_count = branch.first_local;
    }
    return match->normal_arms == normal && match->terminates == (normal == 0) &&
           (!custody_result ||
            copy_call_selected_custody(f->context, match->results[0], sides,
                                       normal));
}

static bool copy_call_integer_binary(CopyCallPlan *, CopyCallFrame *,
                                     NLCheckedNodeId, size_t depth);

static bool copy_call_quantity_binary(CopyCallPlan *plan, CopyCallFrame *frame,
                                      NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (!nl_checked_usize_comparison_kind(node->kind))
        return copy_call_integer_binary(plan, frame, id, depth);
    NLCheckedUsizeOperands operands;
    if (!nl_checked_usize_operands(f, id, node, plan->usize, &operands) ||
        !copy_call_expression(plan, frame, node->first_argument, depth + 1) ||
        !copy_call_expression(plan, frame, operands.left->next_argument,
                              depth + 1))
        return false;
    NLSemanticValueView a, b, result;
    return predicate_value(f, operands.left, &a) &&
           predicate_value(f, operands.right, &b) &&
           copy_call_scalar_value(f, node, &result) &&
           nl_checked_usize_comparison_result(f->source, node, operands,
                                              plan->boolean, &a, &b, &result);
}

static bool copy_call_excludes(const NLCheckedFragment *f, NLCheckedNodeId id,
                               const NLCheckedFragment *body,
                               const NLCheckedNodeView *operand,
                               NLSemanticValueView value,
                               const NLIntegerType *type, uint64_t excluded)
{
    return nl_integer_carried_exclusion(type, value, (size_t)excluded) ||
           nl_integer_replay_excludes(f, id, body, operand, (size_t)excluded);
}

static bool copy_call_integer_binary(CopyCallPlan *plan, CopyCallFrame *frame,
                                     NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *left =
        nl_checked_node_view(f, node->first_argument);
    const NLTypeId type = left ? left->type : 0;
    const NLIntegerType *integer = copy_call_integer_type(f->context, type);
    const NLIntegerOp op = nl_integer_read_op(f->source, node->name);
    NLCheckedUsizeOperands operands;
    NLSemanticValueView a, b, result;
    bool known;
    size_t bits;
    if (!plan->world_sealed || !integer ||
        !nl_checked_usize_operands(f, id, node, type, &operands) ||
        node->type != (nl_integer_comparison(op) ? plan->boolean : type) ||
        !copy_call_expression(plan, frame, node->first_argument, depth + 1) ||
        !copy_call_expression(plan, frame, left->next_argument, depth + 1) ||
        !copy_call_scalar_value(f, left, &a) ||
        !copy_call_scalar_value(f, operands.right, &b) ||
        !copy_call_scalar_value(f, node, &result))
        return false;
    const NLIntegerEvaluation evaluation =
        nl_integer_eval(integer, op, a, b, &known, &bits);
    if (evaluation != NL_INTEGER_PROVEN) {
        if (!frame->function || evaluation == NL_INTEGER_FORBIDDEN ||
            !nl_integer_arithmetic(op) ||
            !nl_integer_operand_bits_fit(integer, a) ||
            !nl_integer_operand_bits_fit(integer, b))
            return false;
        const NLCheckedFragment *body = frame->function->body;
        if (!nl_integer_unentered(a) && !nl_integer_unentered(b) &&
            !nl_integer_replay_unentered(f, id, body)) {
            bool range_proven = false;
            if (nl_integer_bounded_arithmetic(op) || nl_integer_divrem(op)) {
                NLIntegerRange lhs = nl_integer_type_range(integer), rhs = lhs;
                if (!nl_integer_replay_range(f, id, body, left, &lhs) ||
                    !nl_integer_replay_range(f, id, body, operands.right,
                                             &rhs)) {
                    plan->range_oom = true;
                    return false;
                }
                range_proven = nl_integer_arithmetic_range_fits(
                    integer, op, nl_integer_value_range(integer, a, lhs),
                    nl_integer_value_range(integer, b, rhs));
                if (!range_proven && op == NL_INTEGER_SUB &&
                    integer->family == NL_INTEGER_UNSIGNED &&
                    !nl_integer_replay_order(f, id, body, operands.right, left,
                                             false, &range_proven)) {
                    plan->range_oom = true;
                    return false;
                }
                if (!range_proven) {
                    if (!nl_integer_replay_expression_range(
                            f, id, body, node->first_argument, integer, &lhs) ||
                        !nl_integer_replay_expression_range(
                            f, id, body, left->next_argument, integer, &rhs)) {
                        plan->range_oom = true;
                        return false;
                    }
                    range_proven = nl_integer_arithmetic_range_fits(
                        integer, op, nl_integer_value_range(integer, a, lhs),
                        nl_integer_value_range(integer, b, rhs));
                }
                if (!range_proven &&
                    !nl_integer_replay_linear(
                        f, id, body, integer, op, node->first_argument,
                        left->next_argument, &range_proven)) {
                    plan->range_oom = true;
                    return false;
                }
            }
            if (!range_proven) {
                if (!nl_integer_divrem_can_use_guard(integer, op, evaluation, a,
                                                     b) ||
                    ((!b.scalar_known || !b.scalar_value) &&
                     !copy_call_excludes(f, id, body, operands.right, b,
                                         integer, 0)))
                    return false;
                if (nl_integer_needs_quotient_guard(integer, op, a, b) &&
                    !copy_call_excludes(f, id, body, left, a, integer,
                                        nl_integer_sign(integer)) &&
                    !copy_call_excludes(f, id, body, operands.right, b, integer,
                                        nl_integer_mask(integer)) &&
                    !nl_integer_replay_quotient(f, id, body, integer, left,
                                                operands.right))
                    return false;
            }
        }
        plan->uses_division_trap |= nl_integer_divrem(op);
        known = false;
        bits = 0;
    }
    /* A guarded formal keeps an unknown result for each concrete actual. */
    if (nl_usize_guarded_arithmetic(f, id)) {
        known = false;
        bits = 0;
    }
    return node->has_scalar_result && node->scalar_result.type == node->type &&
           result.scalar_known == known && result.scalar_value == bits &&
           node->scalar_result.known == known &&
           node->scalar_result.value == bits;
}

static bool copy_call_integer_shift(CopyCallPlan *plan, CopyCallFrame *frame,
                                    NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *const node = nl_checked_node_view(f, id);
    const NLCheckedNodeId left = node->first_argument;
    const NLCheckedNodeView *const lhs = nl_checked_node_view(f, left);
    const NLCheckedNodeId right = lhs ? lhs->next_argument : 0;
    const NLCheckedNodeView *const rhs = nl_checked_node_view(f, right);
    const NLIntegerType *const integer =
        copy_call_integer_type(f->context, node->type);
    const NLIntegerOp op = nl_integer_read_op(f->source, node->name);
    NLSemanticValueView a, b, result;
    if (!plan->world_sealed || !integer || node->argument_count != 2 || !lhs ||
        !rhs || left >= right || right >= id || rhs->next_argument ||
        lhs->type != node->type || rhs->type != plan->usize ||
        !copy_call_expression(plan, frame, left, depth + 1) ||
        !copy_call_expression(plan, frame, right, depth + 1) ||
        !copy_call_scalar_value(f, lhs, &a) ||
        !copy_call_scalar_value(f, rhs, &b) ||
        !copy_call_scalar_value(f, node, &result))
        return false;
    bool known = false;
    size_t bits = 0;
    const NLIntegerEvaluation evaluation =
        nl_integer_shift_eval(integer, op, a, b, &known, &bits);
    if (evaluation == NL_INTEGER_FORBIDDEN)
        return false;
    if (evaluation != NL_INTEGER_PROVEN) {
        const NLCheckedFragment *const body =
            frame->function ? frame->function->body : NULL;
        bool fits = nl_integer_unentered(a) || nl_integer_unentered(b) ||
                    nl_integer_replay_unentered(f, id, body);
        if (!fits && !nl_integer_replay_linear(f, id, body, integer, op, left,
                                               right, &fits)) {
            plan->range_oom = true;
            return false;
        }
        if (!fits)
            return false;
        plan->uses_division_trap = true;
    }
    return node->has_scalar_result && node->scalar_result.type == node->type &&
           result.scalar_known == known && result.scalar_value == bits &&
           node->scalar_result.known == known &&
           node->scalar_result.value == bits;
}

static bool copy_call_construct(CopyCallPlan *plan, CopyCallFrame *frame,
                                const NLCheckedNodeView *node, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    NLSemanticValueView product;
    if (!copy_call_product(f->context, node->type, node->results[0].value,
                           &product) ||
        node->argument_count != product.field_count)
        return false;
    bool seen[NL_SEMANTIC_MAX_FIELDS] = {false};
    NLCheckedNodeId field_id = node->first_argument;
    for (size_t i = 0; i < product.field_count; ++i) {
        const NLCheckedNodeView *field = nl_checked_node_view(f, field_id);
        if (!field || field->kind != NL_CHECKED_AGGREGATE_FIELD ||
            field->field_index >= product.field_count ||
            seen[field->field_index] ||
            (field->next_argument && field->next_argument <= field_id) ||
            !copy_call_expression(plan, frame, field->initializer, depth + 1))
            return false;
        const NLCheckedNodeView *init =
            nl_checked_node_view(f, field->initializer);
        const size_t index = field->field_index;
        if (init->type !=
                f->context->types[node->type - 1].field_types[index] ||
            init->type != field->type)
            return false;
        if (init->type == plan->unit && !init->result_count) {
            NLSemanticValueView unit;
            if (!copy_call_package(f->context, plan->unit,
                                   product.fields[index], 0, &unit) ||
                unit.scalar_known || unit.scalar_value)
                return false;
        } else if (init->result_count != 1 ||
                   init->results[0].value != product.fields[index])
            return false;
        seen[index] = true;
        field_id = field->next_argument;
    }
    return field_id == 0;
}

static bool copy_call_array(CopyCallPlan *plan, CopyCallFrame *frame,
                            const NLCheckedNodeView *node, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    NLSemanticValueView value;
    if (!nl_fixed_array_type(f->context, node->type) ||
        !copy_call_package(f->context, node->type, node->results[0].value, 0,
                           &value) ||
        node->argument_count != value.field_count)
        return false;
    const NLTypeId member = f->context->types[node->type - 1].view.target;
    NLCheckedNodeId arg = node->first_argument;
    for (size_t i = 0; i < value.field_count; ++i) {
        const NLCheckedNodeView *init = nl_checked_node_view(f, arg);
        if (!init || init->type != member || init->terminates ||
            (init->next_argument && init->next_argument <= arg) ||
            !copy_call_expression(plan, frame, arg, depth + 1))
            return false;
        if (member == plan->unit && !init->result_count) {
            NLSemanticValueView unit;
            if (!copy_call_package(f->context, member, value.fields[i], 0,
                                   &unit) ||
                unit.scalar_known)
                return false;
        } else if (init->result_count != 1 ||
                   init->results[0].value != value.fields[i])
            return false;
        arg = init->next_argument;
    }
    return !arg;
}

static bool copy_call_checked_field(const NLSemanticContext *c,
                                    const NLCheckedField *field)
{
    NLSemanticPlaceView parent, child;
    return field->present && field->dependency_compatible &&
           field->parent_fact && field->child_fact &&
           (copy_call_value_product(c, field->nominal) ||
            nl_fixed_array_type(c, field->nominal)) &&
           field->index < c->types[field->nominal - 1].view.field_count &&
           field->type ==
               c->types[field->nominal - 1].field_types[field->index] &&
           nl_semantic_place_view(c, field->parent, &parent) &&
           parent.type == field->nominal &&
           (parent.independent_root || parent.parent_aggregate ||
            parent.parent_sum) &&
           nl_semantic_place_view(c, field->child, &child) &&
           /* A later root of the same place has fields of its own. */
           (parent.incarnation == field->parent_incarnation
                ? !parent.live ||
                      (field->index < parent.fixed_field_count &&
                       parent.fixed_fields[field->index] == field->child)
                : !parent.implicit_local && !child.live) &&
           child.parent_aggregate == field->parent &&
           child.parent_incarnation == field->parent_incarnation &&
           child.parent_field_index == field->index &&
           child.incarnation == field->child_incarnation &&
           child.type == field->type;
}

static bool copy_call_field_place(const CopyCallPlan *plan,
                                  const CopyCallFrame *frame,
                                  const NLCheckedField *field)
{
    const NLSemanticContext *c = frame->fragment->context;
    const NLCheckedFragment *owner =
        copy_call_visible(plan, frame, field->base);
    NLSemanticBindingView binding, origin;
    return plan->world_sealed && owner && copy_call_checked_field(c, field) &&
           c->places[field->parent - 1].implicit_local &&
           nl_semantic_binding_view(c, field->base, &binding) &&
           nl_semantic_binding_view(owner->context, field->base, &origin) &&
           binding.type == field->nominal && binding.place == field->parent &&
           origin.type == binding.type && origin.place == binding.place;
}

static bool copy_call_field_reference(CopyCallPlan *plan, CopyCallFrame *frame,
                                      const NLCheckedNodeView *node,
                                      size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedField *field = &node->field;
    const NLCheckedNodeView *parent =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticValueView base, child;
    NLSemanticTypeView base_type, child_type;
    const NLDomainId domain =
        plan->world_sealed ? copy_call_link_read_domain(frame, node, &child)
                           : 0;
    if (domain) {
        if (!field->present || !field->dependency_compatible || field->parent ||
            field->child || !node->has_reference_result || !parent ||
            node->argument_count != 1 || parent->next_argument ||
            parent->kind != NL_CHECKED_IDENTIFIER ||
            parent->symbol != field->base || node->symbol != field->base ||
            field->access != NL_ACCESS_READ ||
            node->lifetime_domain != domain ||
            !copy_call_ref_type(c, parent->type, &base_type) ||
            !copy_call_ref_type(c, node->type, &child_type) ||
            base_type.target != field->nominal ||
            child_type.target != field->type ||
            !nl_ordinary_copy_product_type(c, field->nominal) ||
            field->index >= c->types[field->nominal - 1].view.field_count ||
            field->type !=
                c->types[field->nominal - 1].field_types[field->index] ||
            copy_call_link_read_domain(frame, parent, &base) != domain ||
            base.reference_count != child.reference_count)
            return false;
        for (size_t i = 0; i < base.reference_count; ++i) {
            const NLReferenceFacts from = base.references[i],
                                   to = child.references[i];
            NLSemanticPlaceView projected;
            if (!nl_semantic_place_view(c, to.place, &projected) ||
                projected.parent_aggregate != from.place ||
                projected.parent_incarnation != from.incarnation ||
                projected.parent_field_index != field->index ||
                to.scope != from.scope)
                return false;
        }
        return copy_call_expression(plan, frame, node->first_argument,
                                    depth + 1);
    }
    if (copy_call_element_field(plan, frame, node, &child))
        return true;
    if (!copy_call_checked_field(c, field) || !node->has_reference_result ||
        node->argument_count != 1 || !parent ||
        parent->kind != NL_CHECKED_IDENTIFIER || parent->next_argument ||
        parent->symbol != field->base || node->symbol != field->base ||
        !copy_call_ref_type(c, parent->type, &base_type) ||
        !copy_call_ref_type(c, node->type, &child_type) ||
        base_type.target != field->nominal ||
        child_type.target != field->type || base_type.access != field->access ||
        child_type.access != field->access ||
        !copy_call_value_product(c, base_type.target) ||
        !copy_call_aggregate_reference(frame, parent, &base) ||
        !copy_call_aggregate_reference(frame, node, &child) ||
        base.reference.place != field->parent ||
        base.reference.incarnation != field->parent_incarnation ||
        node->lifetime_place != field->parent ||
        node->lifetime_incarnation != field->parent_incarnation ||
        !copy_call_expression(plan, frame, node->first_argument, depth + 1))
        return false;
    base.type = node->type;
    base.reference.place = field->child;
    base.reference.incarnation = field->child_incarnation;
    NLSemanticValueView issued = child;
    issued.reference = node->reference_result;
    return nl_node_value_same(child, issued) &&
           copy_call_reference_copy(base, child);
}

static bool copy_call_field(const CopyCallPlan *plan,
                            const CopyCallFrame *frame,
                            const NLCheckedNodeView *node)
{
    const NLSemanticContext *c = frame->fragment->context;
    const NLCheckedField *field = &node->field;
    NLSemanticValueView original;
    return copy_call_field_place(plan, frame, field) &&
           field->access == NL_ACCESS_READ && field->base == node->symbol &&
           node->value_use == NL_VALUE_COPIED && field->type == node->type &&
           node->result_count == 1 &&
           copy_call_package(c, node->type, field->old_value, 0, &original) &&
           copy_call_same_package(c, field->old_value, node->results[0].value,
                                  0);
}

/* C lends what it passes until the exported function returns. */
static bool copy_call_external_loan(const CopyCallFrame *frame,
                                    const NLReferenceFacts *actual)
{
    if (!frame->external)
        return false;
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *call = nl_checked_node_view(f, f->root);
    for (NLCheckedNodeId arg = call->first_argument; arg;) {
        const NLCheckedNodeView *node = nl_checked_node_view(f, arg);
        NLSemanticBindingView binding;
        NLSemanticValueView value;
        if (nl_semantic_binding_view(f->context, node->symbol, &binding) &&
            nl_semantic_value_view(f->context, binding.value, &value) &&
            value.reference.place == actual->place &&
            value.reference.incarnation == actual->incarnation &&
            value.reference.scope == actual->scope)
            return true;
        arg = node->next_argument;
    }
    return false;
}

static bool copy_call_lexical_loan(const CopyCallFrame *frame,
                                   const NLReferenceFacts *actual, bool field)
{
    NLSemanticPlaceView root;
    if (actual->occurrence_dependency ||
        !nl_semantic_place_view(frame->fragment->context, actual->place, &root))
        return false;
    /* A stand-in is lent for the whole call that made it up. */
    if (root.stand_in)
        return actual->scope && root.incarnation == actual->incarnation;
    /* Exact formal binding carries an active loan through the call, without
     * making the caller's lexical locals visible in the callee. */
    for (; frame; frame = frame->outer ? frame->outer : frame->caller) {
        for (const CopyCallLoan *active = frame->loan; active;
             active = active->outer) {
            if (active->node->kind != NL_CHECKED_LOAN_HEADER)
                continue;
            const NLCheckedLoanPlan *loan = &active->node->loan;
            if ((field || !active->node->field.present) &&
                loan->scope == actual->scope && loan->place == actual->place &&
                loan->incarnation == actual->incarnation)
                return true;
        }
        if (copy_call_external_loan(frame, actual))
            return true;
    }
    return false;
}

static bool copy_call_root_loan(const CopyCallFrame *frame,
                                const NLReferenceFacts *actual)
{
    return copy_call_lexical_loan(frame, actual, false);
}

/* An Array can be a local root or the typed root of an allocation. */
static bool copy_call_array_loan(const CopyCallFrame *frame,
                                 const NLReferenceFacts *actual)
{
    const NLSemanticContext *const c = frame->fragment->context;
    NLSemanticPlaceView root;
    if (copy_call_root_loan(frame, actual))
        return true;
    if (!nl_semantic_place_view(c, actual->place, &root))
        return false;
    if (nl_heap_array_type(c, root.type)) {
        if (copy_call_lexical_loan(frame, actual, true))
            return true;
        /* The loan of a product also lends the heap arrays inside it. */
        if (root.incarnation != actual->incarnation)
            return false;
        NLReferenceFacts whole = *actual;
        while (root.parent_aggregate) {
            whole.place = root.parent_aggregate;
            whole.incarnation = root.parent_incarnation;
            if (copy_call_root_loan(frame, &whole))
                return true;
            if (!nl_semantic_place_view(c, whole.place, &root))
                return false;
        }
        return false;
    }
    if (!root.independent_root || !nl_fixed_array_type(c, root.type))
        return false;
    /* No call selects the arm that uses the span of a None. */
    return c->types[root.type - 1].view.unknown_extent
               ? root.incarnation == actual->incarnation
               : copy_call_grant_scope(frame, *actual, root);
}

static bool copy_call_named_element(const CopyCallPlan *plan,
                                    const CopyCallFrame *frame,
                                    const NLCheckedNodeView *node,
                                    NLSemanticValueView *capability)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    NLSemanticTypeView type;
    NLSemanticBindingView binding, declared;
    NLSemanticValueView original;
    if (!plan->world_sealed || node->kind != NL_CHECKED_IDENTIFIER ||
        node->value_use != NL_VALUE_COPIED || node->result_count != 1 ||
        !copy_call_ref_type(c, node->type, &type))
        return false;
    const NLCheckedFragment *owner =
        copy_call_visible(plan, frame, node->symbol);
    if (!owner || !nl_semantic_binding_view(c, node->symbol, &binding) ||
        !nl_semantic_binding_view(owner->context, node->symbol, &declared) ||
        binding.type != node->type || binding.place != declared.place ||
        binding.value != declared.value ||
        (owner != f && binding.value > f->branch_value_prefix) ||
        !nl_semantic_value_view(owner->context, declared.value, &original) ||
        !nl_semantic_value_view(c, node->results[0].value, capability) ||
        !copy_call_reference_copy(original, *capability))
        return false;
    return copy_call_lent_referents(frame, node->type, *capability);
}

/* The same field of every element that the base can name. */
static bool copy_call_element_field(const CopyCallPlan *plan,
                                    const CopyCallFrame *frame,
                                    const NLCheckedNodeView *node,
                                    NLSemanticValueView *child)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedField *field = &node->field;
    const NLCheckedNodeView *parent =
        node->kind == NL_CHECKED_FIELD_REF
            ? nl_checked_node_view(f, node->first_argument)
            : NULL;
    NLSemanticValueView base;
    NLSemanticTypeView from, to;
    if (!parent || node->argument_count != 1 || parent->next_argument ||
        node->result_count != 1 || !node->has_reference_result ||
        !field->present || !field->dependency_compatible || field->parent ||
        field->child || parent->symbol != field->base ||
        node->symbol != field->base ||
        !copy_call_named_element(plan, frame, parent, &base) ||
        !base.reference_count || !copy_call_ref_type(c, parent->type, &from) ||
        !copy_call_ref_type(c, node->type, &to) ||
        from.target != field->nominal || to.target != field->type ||
        from.access != field->access || to.access != field->access ||
        !nl_ordinary_copy_product_type(c, field->nominal) ||
        field->index >= c->types[field->nominal - 1].view.field_count ||
        field->type != c->types[field->nominal - 1].field_types[field->index] ||
        !nl_semantic_value_view(c, node->results[0].value, child) ||
        child->type != node->type ||
        child->reference_count != base.reference_count ||
        !copy_call_lent_referents(frame, node->type, *child))
        return false;
    for (size_t i = 0; i < base.reference_count; ++i) {
        NLSemanticPlaceView projected;
        if (!nl_semantic_place_view(c, child->references[i].place,
                                    &projected) ||
            projected.parent_aggregate != base.references[i].place ||
            projected.parent_field_index != field->index ||
            child->references[i].scope != base.references[i].scope)
            return false;
    }
    return true;
}

static bool copy_call_span_operation(CopyCallPlan *plan, CopyCallFrame *frame,
                                     NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *base =
        nl_checked_node_view(f, node->first_argument);
    const bool full = node->kind == NL_CHECKED_ARRAY_SPAN;
    const bool length = node->kind == NL_CHECKED_SPAN_LENGTH;
    const bool subspan = node->kind == NL_CHECKED_SUBSPAN;
    const char *name = full      ? "array_span"
                       : length  ? "len"
                       : subspan ? "subspan"
                                 : "element";
    const size_t arity = (full || length) ? 1 : subspan ? 3 : 2;
    NLSemanticTypeView base_type, result_type;
    NLSemanticPlaceView backing;
    NLSemanticValueView input, result;
    if (!plan->world_sealed || !base || !frame->function ||
        node->argument_count != arity || node->first_argument >= id ||
        !predicate_name(f, node->name, name) || node->result_count != 1 ||
        node->results[0].type != node->type ||
        !nl_semantic_type_view(c, base->type, &base_type) ||
        base_type.kind != (full ? NL_TYPE_REF : NL_TYPE_SPAN) ||
        base->result_count != 1 ||
        !nl_semantic_value_view(c, base->results[0].value, &input) ||
        !nl_semantic_place_view(c, input.reference.place, &backing) ||
        !nl_fixed_array_type(c, backing.type) || input.type != base->type ||
        input.reference_count ||
        !copy_call_array_loan(frame, &input.reference) ||
        !nl_semantic_value_view(c, node->results[0].value, &result) ||
        result.type != node->type ||
        !nl_semantic_type_view(c, node->type, &result_type))
        return false;
    const bool allocated = full && copy_grant_ref_domain(frame, base);
    const bool field = base->kind == NL_CHECKED_FIELD_REF;
    if (full && !allocated && !field
            ? !copy_call_reference(plan, frame, base, &input)
            : !copy_call_expression(plan, frame, node->first_argument,
                                    depth + 1))
        return false;
    const NLSemanticTypeView array = c->types[backing.type - 1].view;
    if (base_type.target != (full ? backing.type : array.target))
        return false;
    const size_t start = full ? 0 : input.span_start;
    const size_t count = !full             ? input.span_length
                         : array.owns_heap ? SIZE_MAX
                                           : array.element_count;
    const bool unknown = array.unknown_extent;
    if (!unknown &&
        (start > array.element_count || count > array.element_count - start))
        return false;
    plan->uses_array = true;
    if (length) {
        plan->uses_usize = true;
        NLSemanticValueView scalar;
        return !base->next_argument && node->type == plan->usize &&
               copy_call_scalar_value(f, node, &scalar) &&
               scalar.scalar_known == !input.span_open &&
               scalar.scalar_value == (input.span_open ? 0 : count) &&
               node->has_scalar_result &&
               node->scalar_result.known == scalar.scalar_known &&
               node->scalar_result.value == scalar.scalar_value;
    }
    NLCheckedNodeId operand = base->next_argument;
    for (size_t i = 1; i < arity; ++i) {
        const NLCheckedNodeView *arg = nl_checked_node_view(f, operand);
        if (!arg || operand >= id || arg->type != plan->usize ||
            !copy_call_expression(plan, frame, operand, depth + 1))
            return false;
        operand = arg->next_argument;
    }
    if (operand)
        return false;
    if (full || subspan) {
        bool fits = true;
        input.span_start = start;
        input.span_length = count;
        input.span_open = full ? array.owns_heap : input.span_open;
        input.length_value = 0;
        if (full && array.owns_heap) {
            NLSemanticValueView held;
            if (!nl_semantic_value_view(c, node->copied_from, &held) ||
                held.type != backing.type)
                return false;
            input.length_value = held.length_value;
        }
        if (subspan &&
            !nl_integer_replay_subspan(f, id, frame->function->body,
                                       node->first_argument, &input, &fits)) {
            plan->range_oom = true;
            return false;
        }
        if (unknown)
            input.span_start = 0;
        input.type = result.type;
        return fits && result_type.kind == NL_TYPE_SPAN &&
               result_type.target == array.target &&
               result_type.access == base_type.access &&
               !result.reference_count &&
               copy_call_reference_copy(input, result);
    }
    NLIntegerRange bound =
        nl_integer_type_range(nl_integer_kind(NL_TYPE_USIZE));
    if (!nl_integer_replay_span_element_range(f, id, frame->function->body,
                                              node->first_argument,
                                              base->next_argument, &bound)) {
        plan->range_oom = true;
        return false;
    }
    if (result_type.kind != NL_TYPE_REF ||
        result_type.access != base_type.access ||
        result_type.target != array.target || result_type.is_exclusive ||
        nl_integer_range_empty(bound) || bound.upper >= count)
        return false;
    if (unknown)
        bound = (NLIntegerRange){0, array.element_count - 1};
    if (nl_sem_ref_count(result) != bound.upper - bound.lower + 1)
        return false;
    const NLReferenceFacts root = input.reference;
    for (size_t i = 0; i < nl_sem_ref_count(result); ++i) {
        const NLReferenceFacts ref = nl_sem_ref_fact(result, i);
        NLSemanticPlaceView child;
        if (!nl_semantic_place_view(c, ref.place, &child) ||
            child.parent_aggregate != root.place ||
            child.parent_incarnation != root.incarnation ||
            child.parent_field_index != start + bound.lower + i ||
            child.type != array.target ||
            child.incarnation != ref.incarnation || ref.scope != root.scope ||
            ref.provenance != root.provenance ||
            ref.readable != root.readable || ref.writable != root.writable ||
            ref.occurrence_dependency)
            return false;
    }
    return true;
}

/* Both spans lie in active loans, and their lengths are proved equal again. */
static bool copy_call_copy_elements(CopyCallPlan *plan, CopyCallFrame *frame,
                                    NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    NLCheckedNodeId ids[2] = {node->first_argument, 0};
    NLTypeId element = 0;
    if (!plan->world_sealed || !frame->function || node->argument_count != 2 ||
        node->type != plan->unit || node->result_count ||
        !predicate_name(f, node->name, "copy_elements"))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *arg = nl_checked_node_view(f, ids[i]);
        NLSemanticTypeView type;
        NLSemanticValueView span;
        if (!arg || ids[i] >= id || arg->result_count != 1 ||
            !nl_semantic_type_view(c, arg->type, &type) ||
            type.kind != NL_TYPE_SPAN || type.is_exclusive ||
            (i ? type.target != element : type.access != NL_ACCESS_WRITE) ||
            !nl_semantic_value_view(c, arg->results[0].value, &span) ||
            span.type != arg->type || span.reference_count ||
            !copy_call_array_loan(frame, &span.reference) ||
            !copy_call_expression(plan, frame, ids[i], depth + 1))
            return false;
        element = type.target;
        if (i ? arg->next_argument != 0 : !arg->next_argument)
            return false;
        if (!i)
            ids[1] = arg->next_argument;
    }
    bool same;
    if (!nl_integer_replay_same_length(f, id, frame->function->body, ids[0],
                                       ids[1], &same)) {
        plan->range_oom = true;
        return false;
    }
    plan->uses_array = plan->uses_usize = plan->copies_elements = true;
    return same;
}

/* The claim that the loan of this ref found in its local. A later use of the
 * local ends the value and leaves its range. */
static bool copy_call_raw_claim(const CopyCallFrame *frame,
                                NLReferenceFacts ref, NLBackingRange *range)
{
    const NLSemanticContext *const c = frame->fragment->context;
    for (; frame; frame = frame->outer)
        for (const CopyCallLoan *active = frame->loan; active;
             active = active->outer) {
            const NLCheckedLoanPlan *const loan = &active->node->loan;
            NLSemanticBindingView local;
            NLSemanticValueView claim;
            if (active->node->kind != NL_CHECKED_LOAN_HEADER ||
                loan->scope != ref.scope || loan->place != ref.place ||
                loan->incarnation != ref.incarnation)
                continue;
            if (!nl_semantic_binding_view(c, loan->source, &local) ||
                !nl_semantic_value_view(c, local.value, &claim) ||
                claim.type != nl_semantic_core_type(c, NL_TYPE_STORAGE))
                return false;
            *range = claim.occupancy;
            return range->region && range->region <= c->region_count &&
                   range->length &&
                   range->length <= c->regions[range->region - 1].view.size;
        }
    return false;
}

/* The bounds are proved again. That a byte is Defined is a fact of the sealed
 * world in which the operation was checked. */
static bool copy_call_raw_bytes(CopyCallPlan *plan, CopyCallFrame *frame,
                                NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLTypeId byte = nl_semantic_core_type(c, NL_TYPE_BYTE);
    const bool copy = node->kind == NL_CHECKED_COPY_RAW_BYTES;
    const bool write = node->kind == NL_CHECKED_STORAGE_WRITE_BYTE;
    const bool read = node->kind == NL_CHECKED_STORAGE_READ_BYTE;
    const char *const name = copy    ? "copy_raw_bytes"
                             : write ? "storage_write_byte"
                             : read  ? "storage_read_byte"
                                     : "storage_len";
    const size_t count = copy ? 5 : write ? 3 : read ? 2 : 1;
    if (!plan->world_sealed || !frame->function ||
        node->argument_count != count || !predicate_name(f, node->name, name))
        return false;
    NLCheckedNodeId args[5] = {0};
    size_t length[5] = {0};
    NLCheckedNodeId next = node->first_argument;
    for (size_t i = 0; i < count; ++i) {
        const NLCheckedNodeView *const arg = nl_checked_node_view(f, next);
        const bool claim = i == 0 || (copy && i == 2);
        if (!arg || next >= id || arg->result_count != 1 ||
            (claim ? !copy_call_storage_read_type(c, arg->type)
                   : arg->type != (write && i == 2 ? byte : plan->usize)) ||
            !copy_call_expression(plan, frame, next, depth + 1))
            return false;
        if (claim) {
            NLSemanticValueView ref;
            NLBackingRange range;
            if (!nl_semantic_value_view(c, arg->results[0].value, &ref) ||
                ref.reference_count ||
                !copy_call_raw_claim(frame, ref.reference, &range))
                return false;
            length[i] = range.length;
        }
        args[i] = next;
        next = arg->next_argument;
    }
    if (next)
        return false;
    plan->uses_usize = true;
    plan->copies_raw_bytes |= copy;
    if (!read && !write && !copy) {
        NLSemanticValueView value;
        return node->type == plan->usize &&
               copy_call_scalar_value(f, node, &value) && value.scalar_known &&
               value.scalar_value == length[0] && node->has_scalar_result &&
               node->scalar_result.known &&
               node->scalar_result.value == length[0];
    }
    if (read ? node->type != byte || node->result_count != 1
             : node->type != plan->unit || node->result_count)
        return false;
    bool fits;
    for (size_t i = 0; i < (copy ? 2 : 1); ++i) {
        if (!nl_integer_replay_raw_range(f, id, frame->function->body,
                                         args[2 * i + 1], args[4],
                                         length[2 * i], &fits)) {
            plan->range_oom = true;
            return false;
        }
        if (!fits)
            return false;
    }
    return true;
}

/* The arguments are the parameters of the function whose whole body this is,
 * so its C definition uses them as they are. */
static bool copy_call_foreign(CopyCallPlan *plan, const CopyCallFrame *frame,
                              NLCheckedNodeId id)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLFunctionEntry *decl =
        frame->function ? &c->functions[frame->function->id - 1] : NULL;
    const NLFunctionBody *const owner = decl && frame->function->body
                                            ? frame->function->body->body_owner
                                            : NULL;
    const bool summary =
        owner && (owner == decl->summary ||
                  owner == nl_summary_body(c, frame->function->id));
    if (!plan->world_sealed || !decl || !decl->body ||
        !(decl->body->foreign || summary) ||
        node->function != frame->function->id || node->type != decl->result ||
        node->argument_count != decl->count)
        return false;
    NLCheckedNodeId arg = node->first_argument;
    for (size_t i = 0; i < decl->count; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(f, arg);
        if (!actual || arg >= id || actual->kind != NL_CHECKED_IDENTIFIER ||
            actual->symbol != frame->function->first_formal + i ||
            actual->type != decl->parameters[i])
            return false;
        arg = actual->next_argument;
    }
    NLSemanticValueView result;
    if (summary)
        return !arg && (node->type == plan->unit
                            ? !node->result_count
                            : node->result_count == 1 &&
                                  copy_call_package(f->context, node->type,
                                                    node->results[0].value, 0,
                                                    &result));
    if (arg ||
        (node->type == plan->unit ? node->result_count != 0
                                  : !copy_call_scalar_value(f, node, &result) ||
                                        result.scalar_known))
        return false;
    plan->uses_usize = plan->calls_foreign = true;
    return true;
}

static bool copy_call_read(CopyCallPlan *plan, CopyCallFrame *frame,
                           const NLCheckedNodeView *node, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *ref =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticTypeView type;
    NLSemanticValueView capability, result;
    if (node->field.present || node->argument_count != 1 || !ref ||
        ref->next_argument || node->value_use != NL_VALUE_COPIED ||
        !(predicate_name(f, node->name, "read") ||
          predicate_name(f, node->name, "swap")) ||
        !copy_call_ref_type(f->context, ref->type, &type) ||
        type.target != node->type)
        return false;
    if (copy_call_scoped_value(frame, ref, &capability) ||
        (plan->world_sealed &&
         copy_call_link_read_domain(frame, ref, &capability)))
        return copy_call_expression(plan, frame, node->first_argument,
                                    depth + 1) &&
               copy_call_package(f->context, node->type, node->results[0].value,
                                 0, &result);
    if (ref->kind == NL_CHECKED_SPAN_ELEMENT)
        return copy_call_span_operation(plan, frame, node->first_argument,
                                        depth + 1) &&
               copy_call_package(f->context, node->type, node->results[0].value,
                                 0, &result);
    if (copy_call_named_element(plan, frame, ref, &capability) ||
        copy_call_element_field(plan, frame, ref, &capability))
        return copy_call_package(f->context, node->type, node->results[0].value,
                                 0, &result);
    if (!copy_call_reference(plan, frame, ref, &capability))
        return false;
    if ((nl_ordinary_copy_sum_type(f->context, node->type) &&
         copy_call_root_loan(frame, &capability.reference)) ||
        copy_call_borrowed_payload(frame, capability.reference))
        return copy_call_package(f->context, node->type, node->results[0].value,
                                 0, &result);
    return copy_call_integer_type(f->context, node->type) &&
           copy_call_root_loan(frame, &capability.reference) &&
           copy_call_scalar_value(f, node, &result);
}

static bool copy_call_pointer_from_ref(CopyCallPlan *plan, CopyCallFrame *frame,
                                       const NLCheckedNodeView *node,
                                       size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *ref =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticTypeView type;
    NLSemanticValueView capability, pointer;
    if (node->argument_count != 1 || !ref || ref->next_argument ||
        !node->has_reference_result ||
        !predicate_name(f, node->name, "ptr_from_ref"))
        return false;
    /* The address of a scoped referent keeps its original identity. Only the
     * scope and the occurrence of the loan end with the reference. */
    if (!plan->world_sealed ||
        !copy_call_ref_type(f->context, ref->type, &type) ||
        type.target != f->context->types[node->type - 1].view.target ||
        !((copy_call_scoped_value(frame, ref, &capability) &&
           copy_call_expression(plan, frame, node->first_argument,
                                depth + 1)) ||
          (copy_call_reference(plan, frame, ref, &capability) &&
           copy_call_borrowed_payload(frame, capability.reference))) ||
        !copy_grant_package(f->context, node, &pointer))
        return false;
    NLSemanticValueView expected = {.type = node->type,
                                    .reference = capability.reference,
                                    .dependencies = capability.dependencies};
    expected.reference.scope = 0;
    expected.reference.occurrence_dependency = 0;
    NLSemanticValueView recorded = pointer;
    recorded.reference = node->reference_result;
    return nl_node_value_same(pointer, recorded) &&
           copy_call_reference_copy(expected, pointer);
}

static bool copy_call_address_comparison(NLCheckedKind kind)
{
    return kind == NL_CHECKED_ADDR_EQUALITY ||
           kind == NL_CHECKED_ADDR_INEQUALITY;
}

static bool copy_call_coordinate_comparison(NLCheckedKind kind)
{
    return kind == NL_CHECKED_UINTPTR_EQUALITY ||
           kind == NL_CHECKED_UINTPTR_INEQUALITY;
}

/* A conversion from or to a coordinate. Its C is a cast. */
static bool copy_call_coordinate_conversion(const NLCheckedFragment *f,
                                            const NLCheckedNodeView *node)
{
    const NLCheckedNodeView *a = nl_checked_node_view(f, node->first_argument);
    return node->kind == NL_CHECKED_ADDRESS_DATA_CONVERSION ||
           (node->kind == NL_CHECKED_NUMERIC_CONVERSION && a &&
            (copy_call_coordinate_type(f->context, node->type) ||
             copy_call_coordinate_type(f->context, a->type)));
}

/* Repeat what CHECK computed of a coordinate, from the operands again. */
static bool copy_call_coordinate(CopyCallPlan *plan, CopyCallFrame *frame,
                                 NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *a = nl_checked_node_view(f, node->first_argument);
    NLSemanticValueView x, y, value;
    if (!plan->world_sealed || !a || node->first_argument >= id ||
        !node->has_scalar_result || !copy_call_scalar_value(f, node, &value) ||
        !copy_call_scalar_value(f, a, &x) ||
        !copy_call_expression(plan, frame, node->first_argument, depth + 1))
        return false;
    if (copy_call_coordinate_conversion(f, node)) {
        const NLSemanticTypeKind from = c->types[a->type - 1].view.kind;
        const NLSemanticTypeKind to = c->types[node->type - 1].view.kind;
        const bool address = from == NL_TYPE_ADDR || to == NL_TYPE_ADDR;
        if (node->argument_count != 1 || a->next_argument ||
            (from != NL_TYPE_UINTPTR && to != NL_TYPE_UINTPTR) || from == to ||
            value.scalar_known != x.scalar_known ||
            value.scalar_value != x.scalar_value)
            return false;
        return address || (x.scalar_known &&
                           nl_scalar_conversion_fits(from, to, x.scalar_value));
    }
    const NLCheckedNodeView *b = nl_checked_node_view(f, a->next_argument);
    if (!copy_call_coordinate_type(c, a->type) || node->argument_count != 2 ||
        !b || a->next_argument >= id || b->next_argument ||
        !copy_call_scalar_value(f, b, &y) ||
        !copy_call_expression(plan, frame, a->next_argument, depth + 1))
        return false;
    if (copy_call_coordinate_comparison(node->kind)) {
        const NLScalarComparison op = nl_comparison_read(f->source, node->name);
        const bool known = x.scalar_known && y.scalar_known;
        return node->type == plan->boolean && b->type == a->type &&
               op == (node->kind == NL_CHECKED_UINTPTR_EQUALITY
                          ? NL_COMPARE_EQUAL
                          : NL_COMPARE_UNEQUAL) &&
               value.scalar_known == known &&
               value.scalar_value ==
                   (known &&
                    nl_comparison_truth(op, x.scalar_value, y.scalar_value));
    }
    NLScalarValue expected = {.type = node->type};
    return nl_coordinate_operation(node->kind) && b->type == plan->usize &&
           node->type == (node->kind == NL_CHECKED_UINTPTR_REMAINDER
                              ? plan->usize
                              : a->type) &&
           nl_coordinate_arithmetic(
               node->kind,
               (NLScalarValue){a->type, x.scalar_known, x.scalar_value},
               (NLScalarValue){b->type, y.scalar_known, y.scalar_value},
               &expected) == NL_CHECK_OK &&
           value.scalar_known == expected.known &&
           value.scalar_value == expected.value;
}

/* An observed address and a comparison of two of them are values that nobody
 * knows. Neither may keep anything of the pointer. */
static bool copy_call_address(CopyCallPlan *plan, CopyCallFrame *frame,
                              NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *a = nl_checked_node_view(f, node->first_argument);
    NLSemanticValueView value;
    if (!plan->world_sealed || !a || node->first_argument >= id ||
        !copy_call_scalar_value(f, node, &value) || value.scalar_known ||
        value.scalar_value || !node->has_scalar_result ||
        !copy_call_expression(plan, frame, node->first_argument, depth + 1))
        return false;
    if (node->kind == NL_CHECKED_ADDR_FROM_PTR)
        return node->type == plan->address && node->argument_count == 1 &&
               !a->next_argument && a->result_count == 1 &&
               a->results[0].type == a->type &&
               f->context->types[a->type - 1].view.kind == NL_TYPE_PTR;
    const NLCheckedNodeView *b = nl_checked_node_view(f, a->next_argument);
    const NLScalarComparison op = nl_comparison_read(f->source, node->name);
    return node->type == plan->boolean && node->argument_count == 2 && b &&
           a->next_argument < id && !b->next_argument &&
           a->type == plan->address && b->type == plan->address &&
           op == (node->kind == NL_CHECKED_ADDR_EQUALITY
                      ? NL_COMPARE_EQUAL
                      : NL_COMPARE_UNEQUAL) &&
           copy_call_expression(plan, frame, a->next_argument, depth + 1);
}

/* Replay the range proof of the element that a ref names. What a parameter
 * names was proved where the caller issued the ref. */
static bool copy_call_selected_point(CopyCallPlan *plan,
                                     const CopyCallFrame *frame,
                                     NLCheckedNodeId site,
                                     NLCheckedNodeId reference)
{
    const NLSemanticContext *c = frame->fragment->context;
    while (frame && frame->function) {
        NLIntegerSpanPoint point;
        if (!nl_integer_replay_span_point(frame->fragment, site,
                                          frame->function->body, reference,
                                          true, &point)) {
            plan->range_oom = true;
            return false;
        }
        if (!point.given)
            return point.bounded;
        const CopyCallFrame *entered = frame;
        while (entered->outer)
            entered = entered->outer;
        const CopyCallFrame *const caller = entered->caller;
        if (!caller || !entered->call)
            return false;
        reference = nl_checked_node_view(caller->fragment, entered->call)
                        ->first_argument;
        for (NLSymbolId formal = frame->function->first_formal;
             reference && c->bindings[formal - 1].view.value != point.given;
             ++formal)
            reference = nl_checked_node_view(caller->fragment, reference)
                            ->next_argument;
        if (!reference)
            return false;
        site = entered->call;
        frame = caller;
    }
    return false;
}

/* Replay the bounded point selection over every child that it can write. The
 * generated expression writes the selected place. */
static bool copy_call_retained_array_change(CopyCallPlan *plan,
                                            CopyCallFrame *frame,
                                            NLCheckedNodeId id,
                                            const NLCheckedNodeView *incoming,
                                            NLSemanticValueView capability)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLReferenceFacts first = capability.references[0];
    const NLPlaceId root = copy_call_enclosing_array(f->context, first.place);
    NLSemanticValueView package;
    if (!frame->function || !root ||
        !(nl_ordinary_copy_member_type(f->context, incoming->type) ||
          nl_ordinary_copy_sum_type(f->context, incoming->type) ||
          nl_fixed_array_type(f->context, incoming->type)) ||
        !copy_call_package(f->context, incoming->type,
                           incoming->results[0].value, 0, &package))
        return false;
    /* The active loan of the root was matched with the operand. */
    for (size_t i = 0; i < capability.reference_count; ++i) {
        const NLReferenceFacts ref = capability.references[i];
        if (ref.scope != first.scope || !ref.writable ||
            copy_call_enclosing_array(f->context, ref.place) != root)
            return false;
    }
    return copy_call_selected_point(plan, frame, id, node->first_argument) &&
           (node->kind != NL_CHECKED_REPLACE ||
            copy_call_package(f->context, node->type, node->results[0].value, 0,
                              &package));
}

static bool copy_call_change(CopyCallPlan *plan, CopyCallFrame *frame,
                             NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedField *change = &node->field;
    const NLCheckedNodeView *ref =
        nl_checked_node_view(f, node->first_argument);
    const NLCheckedNodeView *incoming =
        ref ? nl_checked_node_view(f, ref->next_argument) : NULL;
    NLSemanticValueView capability;
    const bool array =
        change->present && nl_fixed_array_type(f->context, change->nominal);
    const bool replace = node->kind == NL_CHECKED_REPLACE;
    /* A zero-result unit expression has no separate CHECK package. */
    const bool unit_input = incoming && incoming->type == plan->unit &&
                            !incoming->result_count &&
                            !incoming->results[0].value;
    if (node->result_count != (size_t)replace || node->argument_count != 2 ||
        !ref || !incoming ||
        (replace ? incoming->type != node->type
                 : node->type != plan->unit ||
                       !f->context->types[incoming->type - 1]
                            .view.is_discardable) ||
        incoming->next_argument || (incoming->result_count != 1 && !unit_input))
        return false;
    const bool retained = !change->present && ref->result_count == 1 &&
                          nl_semantic_value_view(
                              f->context, ref->results[0].value, &capability) &&
                          capability.reference_count;
    const bool scoped =
        !retained && copy_call_scoped_value(frame, ref, &capability);
    if (scoped) {
        NLSemanticTypeView type;
        if (node->first_argument >= ref->next_argument ||
            ref->next_argument == id ||
            !copy_call_ref_type(f->context, ref->type, &type) ||
            type.target != incoming->type || type.access != NL_ACCESS_WRITE ||
            !copy_call_expression(plan, frame, node->first_argument, depth + 1))
            return false;
    } else if (array || retained) {
        NLSemanticTypeView type;
        const bool target =
            ref->kind == NL_CHECKED_SPAN_ELEMENT
                ? copy_call_span_operation(plan, frame, node->first_argument,
                                           depth + 1) &&
                      nl_semantic_value_view(f->context, ref->results[0].value,
                                             &capability)
                : copy_call_named_element(plan, frame, ref, &capability) ||
                      copy_call_element_field(plan, frame, ref, &capability);
        if (!target || !copy_call_ref_type(f->context, ref->type, &type) ||
            type.target != incoming->type || type.access != NL_ACCESS_WRITE ||
            (capability.reference_count != 0) != retained ||
            !nl_sem_ref_fact(capability, 0).writable)
            return false;
    } else if (!copy_call_reference(plan, frame, ref, &capability) ||
               !nl_c17_scalar_ref(f->context, ref->type, incoming->type,
                                  NL_ACCESS_WRITE))
        return false;
    if (!copy_call_expression(plan, frame, ref->next_argument, depth + 1))
        return false;
    if (retained)
        return !unit_input && copy_call_retained_array_change(
                                  plan, frame, id, incoming, capability);
    if (!change->present) {
        /* A root Change uses the sealed operation and the actual
         * active loan, with no synthetic fixed-field evidence. */
        NLSemanticValueView old, value;
        return (scoped || copy_call_root_loan(frame, &capability.reference) ||
                copy_call_borrowed_payload(frame, capability.reference)) &&
               (!replace ||
                copy_call_package(f->context, node->type,
                                  node->results[0].value, 0, &old)) &&
               (unit_input ||
                copy_call_package(f->context, incoming->type,
                                  incoming->results[0].value, 0, &value));
    }
    return !unit_input && copy_call_checked_field(f->context, change) &&
           change->type == incoming->type &&
           change->access == NL_ACCESS_WRITE &&
           change->child == capability.reference.place &&
           change->child_incarnation == capability.reference.incarnation &&
           change->child_post_fact &&
           change->child_post_fact != change->child_fact &&
           change->parent_post_fact &&
           change->parent_post_fact != change->parent_fact &&
           (!replace || change->old_value == node->results[0].value) &&
           change->new_value == incoming->results[0].value;
}

/* The bytes are not part of the local, which only holds their claim. */
static bool copy_call_raw_local(const NLSemanticContext *c,
                                const NLCheckedLoanPlan *loan, NLTypeId type,
                                NLSemanticPlaceView *root)
{
    return type == nl_semantic_core_type(c, NL_TYPE_STORAGE) &&
           loan->access == NL_ACCESS_READ &&
           nl_semantic_place_view(c, loan->place, root) && root->type == type &&
           root->independent_root && !root->parent_aggregate &&
           !root->parent_sum && !root->governing_domain &&
           !root->placement.region;
}

static bool copy_call_loan(CopyCallPlan *plan, CopyCallFrame *frame,
                           const NLCheckedNodeView *node, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *body = nl_checked_node_view(f, node->initializer);
    const NLCheckedField *field = &node->field;
    const NLCheckedLoanPlan *loan = &node->loan;
    NLSemanticScopeView scope;
    if (!plan->world_sealed || !nl_c17_completed_loan(node, body) ||
        !nl_semantic_scope_view(f->context, loan->scope, &scope) ||
        scope.active || body->type != node->type ||
        (node->result_count &&
         !copy_call_same_result(body->results[0], node->results[0])))
        return false;
    if (field->present) {
        if (loan->from_ptr || !copy_call_field_place(plan, frame, field) ||
            !nl_ordinary_copy_member_type(f->context, field->type) ||
            field->access != loan->access || field->base != loan->source ||
            field->child != loan->place ||
            field->child_incarnation != loan->incarnation)
            return false;
        plan->uses_product = true;
    } else {
        const NLCheckedFragment *owner =
            copy_call_visible(plan, frame, loan->source);
        NLSemanticBindingView binding, declared;
        NLSemanticPlaceView root;
        if (!owner || !loan->prevent_lifetime_end || scope.parent ||
            scope.parent_authority ||
            !nl_semantic_binding_view(f->context, loan->source, &binding) ||
            !nl_semantic_binding_view(owner->context, loan->source,
                                      &declared) ||
            declared.place != binding.place || declared.type != binding.type)
            return false;
        if (loan->from_ptr) {
            NLSemanticValueView pointer, original;
            const bool written = copy_call_written_pointer_slot(
                f, owner, loan->source, binding.type, node->copied_from);
            const NLValueId input = written ? node->copied_from : binding.value;
            if (!copy_call_package(f->context, binding.type, input, 0,
                                   &pointer) ||
                (node->copied_from && node->copied_from != input) ||
                (!written &&
                 (binding.value != declared.value ||
                  (owner != f && binding.value > f->branch_value_prefix) ||
                  !copy_call_package(owner->context, declared.type,
                                     declared.value, 0, &original) ||
                  !copy_call_reference_copy(original, pointer))) ||
                loan->access != NL_ACCESS_READ || pointer.reference_count ||
                !pointer.reference.readable ||
                pointer.reference.place != loan->place ||
                pointer.reference.incarnation != loan->incarnation ||
                !nl_semantic_place_view(f->context, loan->place, &root) ||
                root.type != f->context->types[binding.type - 1].view.target ||
                !root.implicit_local || !root.independent_root ||
                root.parent_aggregate || root.parent_sum ||
                root.governing_domain || root.placement.region ||
                root.incarnation != loan->incarnation)
                return false;
        } else {
            const bool sum = copy_call_sum_local(f->context, loan->place,
                                                 binding.type, &root);
            const bool array = nl_fixed_array_type(f->context, binding.type);
            const bool product =
                copy_call_value_product(f->context, binding.type);
            const bool local_aggregate =
                (array || product) &&
                nl_semantic_place_view(f->context, loan->place, &root) &&
                root.type == binding.type && root.implicit_local &&
                root.independent_root && !root.parent_aggregate &&
                !root.parent_sum && !root.governing_domain &&
                !root.placement.region;
            const bool raw =
                copy_call_raw_local(f->context, loan, binding.type, &root);
            if (binding.place != loan->place ||
                (sum && !f->context->types[binding.type - 1].view.is_copy &&
                 !nl_custody_sum_type(f->context, binding.type) &&
                 loan->access != NL_ACCESS_READ) ||
                (!local_aggregate && !sum && !raw &&
                 !copy_call_local_value(f->context, loan->source, binding.type,
                                        &root)) ||
                root.incarnation != loan->incarnation)
                return false;
            plan->uses_sum |= sum;
            plan->uses_product |= product;
            plan->uses_array |= array;
        }
    }
    const size_t visible = plan->visible_count;
    const CopyCallLoan active = {.node = node, .outer = frame->loan};
    frame->loan = &active;
    const bool valid = copy_call_block(plan, frame, body, depth + 1);
    frame->loan = active.outer;
    plan->visible_count = visible;
    const NLCheckedNodeView *result = nl_checked_node_view(f, body->tail);
    return valid &&
           (!node->result_count ||
            (result && result->result_count == 1 &&
             copy_call_same_result(result->results[0], node->results[0])));
}

static bool copy_grant_identifier(const CopyCallPlan *plan,
                                  const CopyCallFrame *frame,
                                  const NLCheckedNodeView *node)
{
    const NLSemanticContext *c = frame->fragment->context;
    if (copy_call_ending_type(c, node->type))
        return plan->world_sealed && copy_call_ending_witness(frame, node);
    NLSemanticValueView joined;
    const bool reference = copy_grant_ref_domain(frame, node) ||
                           copy_call_domain_witness(frame, node) ||
                           (plan->world_sealed &&
                            copy_call_link_read_domain(frame, node, &joined));
    const bool authority_sum = nl_ordinary_sum_type(c, node->type) &&
                               !nl_ordinary_copy_sum_type(c, node->type);
    const bool heap = c->types[node->type - 1].view.owns_heap;
    const bool owning = heap || copy_call_owner_product(c, node->type);
    if (!(copy_grant_handle(c, node->type) ||
          copy_grant_pointer(frame->fragment, node) ||
          copy_grant_bundle(c, node->type) ||
          node->type == nl_semantic_domain_type(c) || reference ||
          authority_sum || owning))
        return false;
    const NLCheckedFragment *owner =
        copy_call_visible(plan, frame, node->symbol);
    NLSemanticBindingView actual, declared;
    if (!owner || !nl_semantic_binding_view(c, node->symbol, &actual) ||
        !nl_semantic_binding_view(owner->context, node->symbol, &declared) ||
        actual.type != node->type || declared.type != actual.type ||
        declared.place != actual.place ||
        (actual.value != declared.value &&
         !(owning && copy_call_written(owner, node->symbol)) &&
         !(authority_sum &&
           copy_call_written_custody(frame->fragment, owner, node->symbol,
                                     node->type, actual.place, actual.value))))
        return false;
    if (owning) {
        /* The move ends the binding with the package that it holds then. */
        NLSemanticValueView package;
        return plan->world_sealed && node->value_use == NL_VALUE_CONSUMED &&
               node->result_count == 1 &&
               node->results[0].value == actual.value &&
               copy_call_package(c, node->type, actual.value, 0, &package);
    }
    if (authority_sum)
        return plan->world_sealed && node->value_use == NL_VALUE_CONSUMED &&
               node->result_count == 1 &&
               node->results[0].value == actual.value &&
               (nl_ordinary_sum_package(c, node->type, actual.value) ||
                nl_custody_sum_cases(c, actual.value, NULL, NULL));
    NLSemanticValueView bound, used;
    return !reference || (node->value_use == NL_VALUE_COPIED &&
                          nl_semantic_value_view(c, actual.value, &bound) &&
                          copy_grant_package(c, node, &used) &&
                          copy_call_reference_copy(bound, used));
}

static bool copy_grant_domain_loan(const NLCheckedFragment *f,
                                   const NLCheckedNodeView *node)
{
    NLSemanticBindingView source;
    return node->loan.domain && !node->loan.from_ptr &&
           nl_semantic_binding_view(f->context, node->loan.source, &source) &&
           source.type == nl_semantic_domain_type(f->context);
}

static bool copy_call_grant_loan(CopyCallPlan *plan, CopyCallFrame *frame,
                                 const NLCheckedNodeView *node, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedLoanPlan *loan = &node->loan;
    const NLCheckedNodeView *body = nl_checked_node_view(f, node->initializer);
    NLSemanticBindingView source;
    NLSemanticValueView domain;
    NLSemanticScopeView scope;
    if (loan->access != NL_ACCESS_READ || !loan->body_nonescape_proved ||
        !loan->normal_result_forwarded ||
        !copy_call_visible(plan, frame, loan->source) ||
        !nl_semantic_binding_view(f->context, loan->source, &source) ||
        !nl_semantic_value_view(f->context, source.value, &domain) ||
        domain.type != nl_semantic_domain_type(f->context) || !domain.domain ||
        !nl_semantic_scope_view(f->context, loan->scope, &scope) ||
        scope.active || !body || body->kind != NL_CHECKED_BLOCK ||
        body->terminates || body->type != node->type ||
        body->result_count != node->result_count ||
        !copy_call_same_result(body->results[0], node->results[0]))
        return false;
    CopyCallLoan active = {
        .node = node, .outer = frame->loan, .grant_domain = domain.domain};
    const size_t visible = plan->visible_count;
    if (!loan->is_exclusive) {
        if (!loan->ref_symbol || visible == NL_SEMANTIC_MAX_ENTRIES)
            return false;
        copy_call_remember(plan, loan->ref_symbol);
    }
    frame->loan = &active;
    const bool valid = copy_call_nested_block(plan, frame, body, depth);
    frame->loan = active.outer;
    plan->visible_count = visible;
    return valid;
}

static bool copy_grant_witness(const CopyCallFrame *frame,
                               const NLCheckedNodeView *node, bool exclusive,
                               bool payload_read)
{
    if (!exclusive && copy_call_domain_witness(frame, node)) {
        NLSemanticValueView capability;
        return payload_read || (copy_grant_package(frame->fragment->context,
                                                   node, &capability) &&
                                !capability.reference.occurrence_dependency);
    }
    if (exclusive && copy_call_ending_witness(frame, node))
        return true;
    if (!node || node->kind != NL_CHECKED_IDENTIFIER)
        return false;
    for (const CopyCallLoan *scope = frame->loan; scope; scope = scope->outer)
        if (scope->node->kind == NL_CHECKED_LOAN_HEADER &&
            scope->node->loan.ref_symbol == node->symbol)
            return scope->node->loan.is_exclusive == exclusive &&
                   copy_grant_domain_loan(frame->fragment, scope->node);
    return false;
}

/* What an entry vouches for, or relies on in the functions that it walks. */
static void copy_call_relies(const CopyCallPlan *plan,
                             const CopyCallFrame *frame,
                             const NLCheckedNodeView *operation)
{
    if (!plan->promises)
        return;
    NLPromise noted = {
        .function =
            nl_checked_node_view(plan->entry, plan->entry->root)->function};
    for (const NLCheckedNodeView *at = operation; at;) {
        while (!frame->caller)
            frame = frame->outer;
        const size_t byte =
            frame->fragment->body_owner->start + at->span.start_byte;
        noted.called = at != operation;
        *(noted.called ? &noted.call : &noted.promise) = byte;
        nl_promises_note(plan->promises, noted);
        const NLCheckedNodeId call = frame->call;
        frame = frame->caller;
        at = frame->fragment == plan->entry
                 ? NULL
                 : nl_checked_node_view(frame->fragment, call);
    }
}

/* `unchecked ref_from_ptr`: the ref keeps the candidates of the pointer that
 * are roots of the Domain, or a root that no name leads to if nothing is known
 * of the pointer. That it leads there is what the author vouches for. */
static bool copy_call_author_ref(const CopyCallPlan *plan,
                                 const CopyCallFrame *frame, NLCheckedNodeId id,
                                 const NLCheckedNodeView *pointer_node,
                                 const NLCheckedNodeView *witness_node)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    NLSemanticValueView pointer, witness, ref;
    if (!plan->world_sealed || node->argument_count != 2 || !witness_node ||
        witness_node->next_argument ||
        node->first_argument >= pointer_node->next_argument ||
        pointer_node->next_argument >= id || !node->has_reference_result ||
        !copy_grant_witness(frame, witness_node, false, false) ||
        !copy_grant_package(c, pointer_node, &pointer) ||
        !copy_grant_package(c, witness_node, &witness) ||
        !copy_grant_package(c, node, &ref) ||
        !nl_link_pointer_package(c, pointer_node->type, pointer) ||
        c->types[node->type - 1].view.target !=
            c->types[pointer_node->type - 1].view.target)
        return false;
    NLDomainId domain = copy_call_link_read_domain(frame, node, &ref);
    if (!domain)
        domain = copy_grant_ref_domain(frame, node);
    if (!domain || node->lifetime_domain != domain ||
        copy_call_domain_witness(frame, witness_node) != domain)
        return false;
    for (size_t i = 0; i < nl_sem_ref_count(ref); ++i) {
        const NLReferenceFacts kept = nl_sem_ref_fact(ref, i);
        NLSemanticPlaceView place;
        bool candidate =
            pointer.reference.provenance == NL_PROVENANCE_UNKNOWN &&
            nl_semantic_place_view(c, kept.place, &place) && place.unreached;
        for (size_t j = 0; j < pointer.reference_count; ++j)
            candidate |= pointer.references[j].place == kept.place &&
                         pointer.references[j].incarnation == kept.incarnation;
        if (!candidate || !kept.assumed || kept.writable ||
            kept.scope != witness.reference.scope)
            return false;
    }
    return true;
}

static bool copy_call_grant_operation(CopyCallPlan *plan, CopyCallFrame *frame,
                                      NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (node->kind == NL_CHECKED_DOMAIN_CREATE)
        return node->type == nl_semantic_domain_type(c) &&
               !node->argument_count;
    const NLCheckedNodeId left = node->first_argument;
    const NLCheckedNodeView *a = nl_checked_node_view(f, left);
    const NLCheckedNodeView *b =
        a ? nl_checked_node_view(f, a->next_argument) : NULL;
    NLSemanticTypeView from, to;
    if (!a || left == id || !nl_semantic_type_view(c, a->type, &from) ||
        !nl_semantic_type_view(c, node->type, &to) ||
        !copy_call_expression(plan, frame, left, depth + 1))
        return false;
    switch (node->kind) {
    case NL_CHECKED_DOMAIN_FINALIZE:
        return copy_call_value(plan, frame, a) && !a->next_argument &&
               a->type == nl_semantic_domain_type(c) &&
               node->type == plan->unit;
    case NL_CHECKED_INTO_SLOT:
        return !a->next_argument && from.kind == NL_TYPE_STORAGE &&
               to.kind == NL_TYPE_SLOT && nl_allocated_copy_type(c, to.target);
    case NL_CHECKED_ERASE_SLOT:
        return !a->next_argument && from.kind == NL_TYPE_SLOT &&
               to.kind == NL_TYPE_STORAGE &&
               nl_allocated_copy_type(c, from.target);
    case NL_CHECKED_DESTROY:
    case NL_CHECKED_REF_FROM_PTR: {
        const bool ending = node->kind == NL_CHECKED_DESTROY;
        if (node->vouched)
            copy_call_relies(plan, frame, node);
        if (!ending && copy_call_author_ref(plan, frame, id, a, b))
            return true;
        if (node->vouched)
            return false;
        NLSemanticValueView joined;
        const NLDomainId joined_domain =
            !ending && plan->world_sealed
                ? copy_call_link_read_domain(frame, node, &joined)
                : 0;
        /* The definition took it for granted that the pointer leads to a root
         * under this Domain, and each call shows it. */
        NLSemanticValueView unknown;
        const bool given =
            !ending && c->premises_given &&
            copy_grant_package(c, a, &unknown) && !unknown.reference.place &&
            !unknown.reference_count &&
            unknown.reference.provenance == NL_PROVENANCE_UNKNOWN;
        if (node->argument_count != 2 || left >= a->next_argument ||
            a->next_argument == id || !b || b->next_argument ||
            !copy_grant_witness(frame, b, ending,
                                !ending && to.access == NL_ACCESS_READ) ||
            (!joined_domain && !given && !copy_grant_pointer(f, a)) ||
            from.kind != NL_TYPE_PTR ||
            to.kind != (ending ? NL_TYPE_SLOT : NL_TYPE_REF) ||
            from.target != to.target || !nl_allocated_copy_type(c, from.target))
            return false;
        if (ending)
            return true;
        if (joined_domain) {
            NLSemanticValueView pointer, witness;
            if (!node->has_reference_result || node->lifetime_place ||
                node->lifetime_incarnation || node->lifetime_range.region ||
                node->lifetime_domain != joined_domain ||
                copy_call_domain_witness(frame, b) != joined_domain ||
                !copy_grant_package(c, b, &witness) ||
                !copy_grant_package(c, a, &pointer) ||
                !nl_link_pointer_package(c, a->type, pointer) ||
                pointer.reference_count != joined.reference_count)
                return false;
            for (size_t i = 0; i < joined.reference_count; ++i) {
                const NLReferenceFacts source = pointer.references[i];
                const NLReferenceFacts issued = joined.references[i];
                if (source.place != issued.place ||
                    source.incarnation != issued.incarnation ||
                    issued.scope != witness.reference.scope)
                    return false;
            }
            return true;
        }
        const NLDomainId domain = copy_grant_ref_domain(frame, node);
        NLSemanticValueView pointer, witness, reference;
        return domain && node->has_reference_result &&
               node->lifetime_domain == domain &&
               copy_grant_package(c, a, &pointer) &&
               copy_grant_package(c, b, &witness) &&
               copy_grant_package(c, node, &reference) &&
               (given ||
                (node->lifetime_place == pointer.reference.place &&
                 node->lifetime_incarnation == pointer.reference.incarnation &&
                 reference.reference.place == pointer.reference.place &&
                 reference.reference.incarnation ==
                     pointer.reference.incarnation)) &&
               reference.reference.scope == witness.reference.scope &&
               reference.reference.occurrence_dependency ==
                   (witness.reference.occurrence_dependency
                        ? witness.reference.occurrence_dependency
                        : pointer.reference.occurrence_dependency) &&
               (!witness.reference.occurrence_dependency ||
                copy_call_domain_witness(frame, b) == domain);
    }
    case NL_CHECKED_INITIALIZE: {
        const NLCheckedNodeView *stable =
            b ? nl_checked_node_view(f, b->next_argument) : NULL;
        return node->argument_count == 3 && left < a->next_argument && b &&
               a->next_argument < b->next_argument && b->next_argument != id &&
               stable && !stable->next_argument &&
               copy_grant_witness(frame, stable, false, false) &&
               copy_grant_pointer(f, node) && from.kind == NL_TYPE_SLOT &&
               to.kind == NL_TYPE_PTR && from.target == to.target &&
               b->type == to.target && nl_allocated_copy_type(c, to.target) &&
               copy_call_expression(plan, frame, a->next_argument, depth + 1);
    }
    case NL_CHECKED_DEALLOCATE:
        return node->argument_count == 2 && left < a->next_argument &&
               a->next_argument != id && b && !b->next_argument &&
               from.kind == NL_TYPE_ALLOCATION &&
               b->type == nl_semantic_core_type(c, NL_TYPE_STORAGE) &&
               node->type == plan->unit && c17_release_region(c, a, b) &&
               copy_call_expression(plan, frame, a->next_argument, depth + 1);
    default:
        return false;
    }
}

/* An allocation gives an Option whose variant nobody knows. Its array has the
 * evaluated length. A release takes the whole array. */
static bool copy_call_heap(CopyCallPlan *plan, CopyCallFrame *frame,
                           NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, node->first_argument);
    const bool release = node->kind == NL_CHECKED_RELEASE_HEAP;
    NLSemanticValueView option, array;
    if (!plan->world_sealed || node->argument_count != 1 || !arg ||
        arg->next_argument || arg->result_count != 1 ||
        node->first_argument >= id ||
        !predicate_name(f, node->name,
                        release ? "release_heap" : "try_heap_array") ||
        !copy_call_expression(plan, frame, node->first_argument, depth + 1))
        return false;
    plan->uses_heap = plan->uses_usize = plan->uses_array = true;
    *(release ? &plan->releases_heap : &plan->tries_heap) = true;
    if (release)
        return node->type == plan->unit && !node->result_count &&
               nl_heap_array_type(c, arg->type);
    return arg->type == plan->usize && nl_ordinary_sum_type(c, node->type) &&
           copy_call_package(c, node->type, node->results[0].value, 0,
                             &option) &&
           !option.variant && !option.absent_variants &&
           nl_semantic_value_view(c, nl_sem_payload_bounds(&option, 2),
                                  &array) &&
           nl_heap_array_type(c, array.type) &&
           c->types[node->type - 1].variant_types[1] == array.type &&
           array.length_value == arg->results[0].value;
}

static bool copy_call_expression(CopyCallPlan *plan, CopyCallFrame *frame,
                                 NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (depth >= NL_SEMANTIC_MAX_DEPTH || !node ||
        (node->terminates
             ? (node->kind != NL_CHECKED_BLOCK && node->kind != NL_CHECKED_IF &&
                node->kind != NL_CHECKED_MATCH && node->kind != NL_CHECKED_LOOP)
             : !copy_call_value(plan, frame, node)))
        return false;
    copy_call_name_type(plan, f->context, node->type);
    switch (node->kind) {
    case NL_CHECKED_BLOCK:
        return copy_call_nested_block(plan, frame, node, depth);
    case NL_CHECKED_LOOP:
        return copy_call_scalar_loop(plan, frame, id, depth);
    case NL_CHECKED_UNIT:
        return node->type == plan->unit;
    case NL_CHECKED_BOOL_LITERAL: {
        NLSemanticValueView value;
        return plan->world_sealed && node->type == plan->boolean &&
               copy_call_scalar_value(f, node, &value) && value.scalar_known &&
               value.scalar_value <= 1 && node->has_scalar_result &&
               node->scalar_result.type == plan->boolean &&
               node->scalar_result.known &&
               node->scalar_result.value == value.scalar_value &&
               predicate_name(f, node->span,
                              value.scalar_value ? "true" : "false");
    }
    case NL_CHECKED_SHORT_CIRCUIT_BOOL: {
        const NLCheckedFragment *parent = f->if_parent;
        const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
        const NLCheckedNodeView *block =
            root ? nl_checked_node_view(f, root->initializer) : NULL;
        NLCheckedNodeId right;
        size_t decisive;
        NLSemanticValueView v;
        return plan->world_sealed && parent && block && block->tail == id &&
               nl_logical_right_arm(parent, f->if_parent_node, &decisive,
                                    &right) &&
               nl_checked_if_arm(parent, f->if_parent_node, decisive) == f &&
               copy_call_scalar_value(f, node, &v) && v.scalar_known &&
               v.scalar_value == (decisive == 0) && node->has_scalar_result &&
               node->scalar_result.type == plan->boolean &&
               node->scalar_result.known &&
               node->scalar_result.value == v.scalar_value;
    }
    case NL_CHECKED_ASSERT: {
        const NLCheckedNodeView *condition =
            nl_checked_node_view(f, node->initializer);
        plan->uses_assertion = true;
        return plan->world_sealed && node->type == plan->unit &&
               !node->result_count && !node->argument_count &&
               predicate_name(f, node->name, "assert") && condition &&
               node->initializer < id && condition->type == plan->boolean &&
               condition->result_count == 1 &&
               copy_call_expression(plan, frame, node->initializer, depth + 1);
    }
    case NL_CHECKED_IDENTIFIER: {
        NLSemanticValueView capability;
        if (copy_call_aggregate_reference(frame, node, &capability) &&
            copy_call_reference(plan, frame, node, &capability))
            return true;
        return node->result_count == 1 &&
               (copy_grant_identifier(plan, frame, node) ||
                copy_call_copy(plan, frame, node));
    }
    case NL_CHECKED_AGGREGATE:
        return copy_call_construct(plan, frame, node, depth);
    case NL_CHECKED_FIXED_ARRAY_CONSTRUCTOR:
        return copy_call_array(plan, frame, node, depth);
    case NL_CHECKED_ARRAY_SPAN:
    case NL_CHECKED_SUBSPAN:
    case NL_CHECKED_SPAN_LENGTH:
    case NL_CHECKED_SPAN_ELEMENT:
        return copy_call_span_operation(plan, frame, id, depth);
    case NL_CHECKED_COPY_ELEMENTS:
        return copy_call_copy_elements(plan, frame, id, depth);
    case NL_CHECKED_STORAGE_LEN:
    case NL_CHECKED_STORAGE_READ_BYTE:
    case NL_CHECKED_STORAGE_WRITE_BYTE:
    case NL_CHECKED_COPY_RAW_BYTES:
        return copy_call_raw_bytes(plan, frame, id, depth);
    case NL_CHECKED_FOREIGN_CALL:
        return copy_call_foreign(plan, frame, id);
    case NL_CHECKED_TRY_HEAP_ARRAY:
    case NL_CHECKED_RELEASE_HEAP:
        return copy_call_heap(plan, frame, id, depth);
    case NL_CHECKED_FIELD_READ:
        plan->uses_product = true;
        return copy_call_field(plan, frame, node);
    case NL_CHECKED_FIELD_REF:
        plan->uses_product = true;
        return copy_call_field_reference(plan, frame, node, depth);
    case NL_CHECKED_LOAN_HEADER:
        if (copy_grant_domain_loan(f, node))
            return copy_call_grant_loan(plan, frame, node, depth);
        return copy_call_loan(plan, frame, node, depth);
    case NL_CHECKED_PTR_FROM_REF:
        return copy_call_pointer_from_ref(plan, frame, node, depth);
    case NL_CHECKED_LINK_READ:
        return copy_call_read(plan, frame, node, depth);
    case NL_CHECKED_REPLACE:
    case NL_CHECKED_STORE:
        return copy_call_change(plan, frame, id, depth);
    case NL_CHECKED_DOMAIN_CREATE:
    case NL_CHECKED_DOMAIN_FINALIZE:
    case NL_CHECKED_INTO_SLOT:
    case NL_CHECKED_ERASE_SLOT:
    case NL_CHECKED_INITIALIZE:
    case NL_CHECKED_DESTROY:
    case NL_CHECKED_REF_FROM_PTR:
    case NL_CHECKED_DEALLOCATE:
        return copy_call_grant_operation(plan, frame, id, depth);
    case NL_CHECKED_INTEGER_LITERAL: {
        const NLIntegerType *integer =
            copy_call_integer_type(f->context, node->type);
        return plan->world_sealed && integer && node->has_scalar_result &&
               node->scalar_result.known &&
               node->scalar_result.value <= nl_integer_mask(integer);
    }
    case NL_CHECKED_INTEGER_BINARY:
        return nl_integer_shift(nl_integer_read_op(f->source, node->name))
                   ? copy_call_integer_shift(plan, frame, id, depth)
                   : copy_call_integer_binary(plan, frame, id, depth);
    case NL_CHECKED_INTEGER_NEGATION: {
        const NLIntegerType *const integer =
            copy_call_integer_type(f->context, node->type);
        const NLCheckedNodeView *const operand =
            nl_checked_node_view(f, node->first_argument);
        NLSemanticValueView value;
        return plan->world_sealed && integer &&
               integer->family == NL_INTEGER_MODULAR &&
               node->argument_count == 1 && node->first_argument < id &&
               operand && !operand->next_argument &&
               operand->type == node->type &&
               copy_call_expression(plan, frame, node->first_argument,
                                    depth + 1) &&
               copy_call_scalar_value(f, operand, &value) &&
               node->has_scalar_result &&
               node->scalar_result.type == node->type &&
               node->scalar_result.known == value.scalar_known &&
               node->scalar_result.value ==
                   nl_integer_negated(integer, value.scalar_value);
    }
    case NL_CHECKED_BOOL_NEGATION: {
        const NLCheckedNodeView *const operand =
            nl_checked_node_view(f, node->first_argument);
        NLSemanticValueView value;
        return plan->world_sealed && node->type == plan->boolean &&
               node->argument_count == 1 && node->first_argument < id &&
               operand && !operand->next_argument &&
               operand->type == plan->boolean &&
               copy_call_expression(plan, frame, node->first_argument,
                                    depth + 1) &&
               copy_call_scalar_value(f, operand, &value) &&
               node->has_scalar_result &&
               node->scalar_result.type == plan->boolean &&
               node->scalar_result.known == value.scalar_known &&
               node->scalar_result.value ==
                   (value.scalar_known && !value.scalar_value);
    }
    case NL_CHECKED_U8_LITERAL:
        return node->type == plan->u8 && node->has_scalar_result &&
               node->scalar_result.known &&
               node->scalar_result.value <= UINT8_MAX;
    case NL_CHECKED_U16_LITERAL:
        return node->type == plan->u16 && node->has_scalar_result &&
               node->scalar_result.known &&
               node->scalar_result.value <= UINT16_MAX;
    case NL_CHECKED_USIZE_LITERAL:
        return node->type == plan->usize && node->has_scalar_result &&
               node->scalar_result.known;
    case NL_CHECKED_REGISTERED_CALL:
        return copy_call_invocation(plan, frame, id, depth);
    case NL_CHECKED_IF:
        return copy_call_selection(plan, frame, id, depth);
    case NL_CHECKED_SUM_CONSTRUCTOR:
        return copy_call_sum_constructor(plan, frame, node, depth);
    case NL_CHECKED_MATCH:
        if (nl_checked_node_view(f, node->initializer) &&
            nl_checked_node_view(f, node->initializer)->kind ==
                NL_CHECKED_TRY_ALLOCATE_ONE)
            return copy_call_grant_match(plan, frame, id, depth);
        return copy_call_sum_match(plan, frame, id, depth);
    case NL_CHECKED_NUMERIC_CONVERSION:
        if (copy_call_coordinate_conversion(f, node))
            return copy_call_coordinate(plan, frame, id, depth);
        if (nl_ordinary_integer_conversion(f, f->context, node)) {
            if (!plan->world_sealed ||
                !copy_call_integer_type(f->context, node->type) ||
                node->first_argument >= id ||
                !copy_call_expression(plan, frame, node->first_argument,
                                      depth + 1))
                return false;
            const NLCheckStatus status =
                nl_integer_conversion_validate(f, id, frame->function->body);
            plan->range_oom |= status == NL_CHECK_OUT_OF_MEMORY;
            return status == NL_CHECK_OK;
        }
        return nl_ordinary_octet_conversion(f, f->context, node) &&
               node->first_argument < id && node->argument_count == 1 &&
               copy_call_expression(plan, frame, node->first_argument,
                                    depth + 1);
    case NL_CHECKED_ADDR_FROM_PTR:
    case NL_CHECKED_ADDR_EQUALITY:
    case NL_CHECKED_ADDR_INEQUALITY:
        return copy_call_address(plan, frame, id, depth);
    case NL_CHECKED_ADDRESS_DATA_CONVERSION:
    case NL_CHECKED_UINTPTR_EQUALITY:
    case NL_CHECKED_UINTPTR_INEQUALITY:
    case NL_CHECKED_UINTPTR_REMAINDER:
    case NL_CHECKED_UINTPTR_ADDITION:
    case NL_CHECKED_UINTPTR_SUBTRACTION:
        return copy_call_coordinate(plan, frame, id, depth);
    case NL_CHECKED_USIZE_EQUALITY:
    case NL_CHECKED_USIZE_LESS_THAN:
    case NL_CHECKED_USIZE_COMPARISON:
    case NL_CHECKED_USIZE_SUBTRACTION:
    case NL_CHECKED_USIZE_ADDITION:
    case NL_CHECKED_USIZE_MULTIPLICATION:
    case NL_CHECKED_USIZE_DIVISION:
    case NL_CHECKED_USIZE_REMAINDER:
        return copy_call_quantity_binary(plan, frame, id, depth);
    default:
        return false;
    }
}

static bool copy_call_emit_integer_literal(FILE *stream,
                                           const NLIntegerType *integer,
                                           size_t value)
{
    const uint64_t bits = value;
    if (bits & nl_integer_sign(integer)) {
        const uint64_t complement = nl_integer_mask(integer) - bits;
        return fprintf(stream, "((%s)(-INTMAX_C(%ju) - INTMAX_C(1)))",
                       integer->c_type, (uintmax_t)complement) >= 0;
    }
    return fprintf(stream, "((%s)UINTMAX_C(%ju))", integer->c_type,
                   (uintmax_t)bits) >= 0;
}

/* Each body numbers its own nodes, so a loop inside a loop can have the number
 * of the outer one, and its variables are in scope at a Break of the outer. */
static bool copy_call_emit_loop_name(FILE *stream, const char *name,
                                     const NLCheckedFragment *owner,
                                     NLCheckedNodeId site)
{
    size_t outer = 0;
    for (const NLCheckedFragment *f = copy_call_iteration(owner); f;
         f = copy_call_iteration(f->scalar_loop_owner))
        ++outer;
    return fprintf(stream, "nl_loop_%s_%zu", name, site) >= 0 &&
           (!outer || fprintf(stream, "_in%zu", outer) >= 0);
}

/* Use one injective map per emitted function. Checked symbol numbers remain
 * untouched and every reference uses the same C name as its declaration. */
static NLSymbolId copy_call_local(const CopyCallPlan *plan, NLSymbolId symbol)
{
    CopyCallLocalNames *names = plan->local_names;
    if (!names || !symbol || symbol > NL_SEMANTIC_MAX_ENTRIES)
        return symbol;
    if (!names->number[symbol])
        names->number[symbol] = ++names->count;
    return names->number[symbol];
}

static bool copy_call_emit_type(FILE *, const NLSemanticContext *, NLTypeId);

static bool copy_call_emit_value(FILE *stream, const NLCheckedFragment *f,
                                 NLCheckedNodeId id, size_t depth,
                                 const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (node->type == nl_semantic_unit_type(f->context))
        return fputs("0", stream) >= 0;
    if (copy_call_domain_token(f->context, node->type))
        return fputs("0", stream) >= 0;
    if (node->kind == NL_CHECKED_DOMAIN_CREATE)
        return fputs("0", stream) >= 0;
    if (node->kind == NL_CHECKED_TRY_ALLOCATE_ONE && node->symbol)
        return fprintf(stream, "nl_grant_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_INTO_SLOT ||
        node->kind == NL_CHECKED_ERASE_SLOT ||
        node->kind == NL_CHECKED_DESTROY || node->kind == NL_CHECKED_INITIALIZE)
        return copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan);
    if (node->kind == NL_CHECKED_REF_FROM_PTR)
        return fprintf(stream, "nl_grant_ref_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_FIELD_REF)
        return fprintf(stream, "nl_field_ref_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_REGISTERED_CALL)
        return fprintf(stream, "nl_call_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_IF)
        return fprintf(stream, "nl_if_value_%zu_%zu", depth, id) >= 0;
    if (node->kind == NL_CHECKED_MATCH)
        return fprintf(stream, "nl_match_value_%zu_%zu", depth, id) >= 0;
    if (node->kind == NL_CHECKED_LOOP)
        return copy_call_emit_loop_name(stream, "value", f, id);
    if (node->kind == NL_CHECKED_SUM_CONSTRUCTOR ||
        node->kind == NL_CHECKED_TRY_HEAP_ARRAY)
        return fprintf(stream, "nl_result_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_AGGREGATE)
        return fprintf(stream, "nl_product_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_FIXED_ARRAY_CONSTRUCTOR)
        return fprintf(stream, "nl_array_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_ARRAY_SPAN ||
        node->kind == NL_CHECKED_SUBSPAN ||
        node->kind == NL_CHECKED_SPAN_ELEMENT)
        return fprintf(stream, "nl_span_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_SPAN_LENGTH)
        return fprintf(stream, "nl_span_length_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_STORAGE_LEN)
        return copy_call_emit_integer_literal(
            stream, copy_call_integer_type(f->context, node->type),
            node->scalar_result.value);
    if (node->kind == NL_CHECKED_STORAGE_READ_BYTE)
        return fprintf(stream, "nl_raw_byte_%zu", id) >= 0;
    if (copy_call_coordinate_conversion(f, node))
        return fputc('(', stream) != EOF &&
               copy_call_emit_type(stream, f->context, node->type) &&
               fputc(')', stream) != EOF &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan);
    if (nl_ordinary_integer_conversion(f, f->context, node)) {
        const NLIntegerType *target =
            copy_call_integer_type(f->context, node->type);
        return fprintf(stream, "(%s)", target->c_type) >= 0 &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan);
    }
    if (nl_ordinary_octet_conversion(f, f->context, node))
        return fputs("(uint8_t)", stream) >= 0 &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan);
    if (node->kind == NL_CHECKED_LOAN_HEADER)
        return fprintf(stream, "nl_loan_result_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_BLOCK)
        return fprintf(stream, "nl_block_result_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_INTEGER_LITERAL)
        return copy_call_emit_integer_literal(
            stream, copy_call_integer_type(f->context, node->type),
            node->scalar_result.value);
    if (node->kind == NL_CHECKED_U16_LITERAL)
        return fprintf(stream, "((uint16_t)UINT16_C(%zu))",
                       node->scalar_result.value) >= 0;
    if (node->kind == NL_CHECKED_SHORT_CIRCUIT_BOOL)
        return fputs(node->scalar_result.value ? "1" : "0", stream) >= 0;
    if (node->kind == NL_CHECKED_BOOL_LITERAL)
        return fputs(node->scalar_result.value ? "((_Bool)1)" : "((_Bool)0)",
                     stream) >= 0;
    if (node->kind == NL_CHECKED_REPLACE)
        return fprintf(stream, "nl_replace_old_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_LINK_READ)
        return fprintf(stream, "nl_read_%zu", id) >= 0;
    /* A pointer is carried as its address value. */
    if (node->kind == NL_CHECKED_ADDR_FROM_PTR)
        return copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan);
    if (node->kind == NL_CHECKED_PTR_FROM_REF)
        return fputs("(uintptr_t)", stream) >= 0 &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan);
    if (node->kind == NL_CHECKED_INTEGER_BINARY ||
        node->kind == NL_CHECKED_INTEGER_NEGATION ||
        node->kind == NL_CHECKED_BOOL_NEGATION ||
        copy_call_address_comparison(node->kind) ||
        copy_call_coordinate_comparison(node->kind) ||
        nl_coordinate_operation(node->kind) ||
        nl_if_field_scalar_operation(node->kind))
        return fprintf(stream, "nl_binary_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_IDENTIFIER)
        return fprintf(stream, "nl_local_%zu",
                       copy_call_local(plan, node->symbol)) >= 0;
    if (node->kind == NL_CHECKED_FIELD_READ)
        return fprintf(stream, "nl_local_%zu.f%zu",
                       copy_call_local(plan, node->field.base),
                       node->field.index) >= 0;
    return v1_emit_scalar(stream, node);
}

static bool copy_call_emit_expression(FILE *, const NLCheckedFragment *,
                                      NLCheckedNodeId, size_t,
                                      const CopyCallPlan *);

static bool copy_call_emit_span_type(FILE *stream, NLTypeId element,
                                     NLAccessSyntax access)
{
    return fprintf(stream, "nl_%s_span_type_%zu",
                   access == NL_ACCESS_WRITE ? "write" : "read", element) >= 0;
}

static bool copy_call_emit_type(FILE *stream, const NLSemanticContext *c,
                                NLTypeId type)
{
    if (nl_heap_array_type(c, type))
        return fputs("nl_heap_array", stream) >= 0;
    if (copy_call_value_product(c, type) || nl_ordinary_sum_type(c, type) ||
        nl_fixed_array_type(c, type))
        return fprintf(stream, "nl_type_%zu", type) >= 0;
    if (copy_grant_bundle(c, type))
        return fputs("nl_grant_bundle", stream) >= 0;
    /* A pointer can outlive its referent, and a C pointer value cannot. */
    if (c->types[type - 1].view.kind == NL_TYPE_PTR)
        return fputs("uintptr_t", stream) >= 0;
    if (copy_call_domain_token(c, type))
        return fputs("uint8_t", stream) >= 0;
    NLSemanticTypeView pointer;
    if (copy_call_ref_type(c, type, &pointer))
        return (pointer.access == NL_ACCESS_WRITE ||
                fputs("const ", stream) >= 0) &&
               copy_call_emit_type(stream, c, pointer.target) &&
               fputs(" *", stream) >= 0;
    NLSemanticTypeView scalar;
    if (!nl_semantic_type_view(c, type, &scalar))
        return false;
    if (copy_grant_handle(c, type))
        return fputs("uintptr_t", stream) >= 0;
    if (type == nl_semantic_domain_type(c))
        return fputs("uint8_t", stream) >= 0;
    const NLIntegerType *integer = copy_call_integer_type(c, type);
    if (integer)
        return fputs(integer->c_type, stream) >= 0;
    switch (scalar.kind) {
    case NL_TYPE_BOOL:
        return fputs("_Bool", stream) >= 0;
    case NL_TYPE_ADDR:
    case NL_TYPE_UINTPTR:
        return fputs("uintptr_t", stream) >= 0;
    case NL_TYPE_U8:
    case NL_TYPE_BYTE:
    case NL_TYPE_UNIT:
        return fputs("uint8_t", stream) >= 0;
    case NL_TYPE_SPAN:
        return copy_call_emit_span_type(stream, scalar.target, scalar.access);
    default:
        return false;
    }
}

static bool copy_call_emit_declaration(FILE *stream, const NLSemanticContext *c,
                                       NLTypeId type, bool writable)
{
    NLSemanticTypeView ref;
    if (!copy_call_domain_read_type(c, type) &&
        copy_call_ref_type(c, type, &ref))
        return copy_call_emit_type(stream, c, type) &&
               fputs("const", stream) >= 0;
    return (writable || fputs("const ", stream) >= 0) &&
           copy_call_emit_type(stream, c, type);
}

/* Save each evaluated actual before the next one can change its source. */
static bool copy_call_emit_actuals(FILE *stream, const NLCheckedFragment *f,
                                   NLCheckedNodeId id, size_t depth,
                                   const CopyCallPlan *plan)
{
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    NLCheckedNodeId arg = call->first_argument;
    for (size_t i = 0; i < call->argument_count; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(f, arg);
        if (!copy_call_emit_expression(stream, f, arg, depth, plan) ||
            !v0_indent(stream, depth) ||
            !copy_call_emit_declaration(stream, f->context, actual->type,
                                        false) ||
            fprintf(stream, " nl_actual_%zu_%zu = ", id, i) < 0 ||
            !copy_call_emit_value(stream, f, arg, depth, plan) ||
            fputs(";\n", stream) < 0)
            return false;
        arg = actual->next_argument;
    }
    return true;
}

static size_t copy_call_instance(const CopyCallPlan *plan,
                                 const NLCheckedFragment *body)
{
    for (size_t i = 0; body && i < plan->count; ++i)
        if (plan->functions[i].body == body && plan->functions[i].instance)
            return plan->functions[i].instance;
    return 0;
}

static bool copy_call_emit_name(FILE *stream, size_t function, size_t instance)
{
    return fprintf(stream, "nl_fn_%zu", function) >= 0 &&
           (!instance || fprintf(stream, "_%zu", instance) >= 0);
}

static bool copy_call_emit_invocation(FILE *stream, const NLCheckedFragment *f,
                                      NLCheckedNodeId id, size_t depth,
                                      const CopyCallPlan *plan)
{
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    const size_t instance =
        copy_call_instance(plan, nl_h_custody_observe_body(f, id));
    const bool result = call->result_count && call->type != plan->unit;
    if (!copy_call_emit_actuals(stream, f, id, depth, plan))
        return false;
    if (!v0_indent(stream, depth) ||
        (result && (fputs("const ", stream) < 0 ||
                    !copy_call_emit_type(stream, f->context, call->type) ||
                    fprintf(stream, " nl_call_%zu = ", id) < 0)) ||
        !copy_call_emit_name(stream, call->function, instance) ||
        fputc('(', stream) == EOF)
        return false;
    /* The caller leads to the cycle too, so it has the end of the stack. */
    if (f->context->functions[call->function - 1].enters_cycle &&
        fprintf(stream, "nl_stack%s", call->argument_count ? ", " : "") < 0)
        return false;
    NLCheckedNodeId arg = call->first_argument;
    for (size_t i = 0; i < call->argument_count; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(f, arg);
        /* Unlike pointers, the two C span types do not convert by themselves.
         */
        const bool weakened = copy_call_span_adaptation(f->context, actual);
        if (fputs(i ? ", " : "", stream) < 0 ||
            (weakened &&
             (fputc('(', stream) == EOF ||
              !copy_call_emit_type(stream, f->context,
                                   actual->parameter_type) ||
              fprintf(stream, "){ nl_actual_%zu_%zu.data, ", id, i) < 0)) ||
            fprintf(stream, "nl_actual_%zu_%zu%s", id, i,
                    weakened ? ".length }" : "") < 0)
            return false;
        arg = actual->next_argument;
    }
    return fputs(");\n", stream) >= 0;
}

static bool copy_call_emit_pattern(FILE *stream, const NLCheckedFragment *f,
                                   NLCheckedNodeId id,
                                   const NLCheckedNodeView *item, size_t depth,
                                   const CopyCallPlan *plan)
{
    const NLCheckedNodeView *init = nl_checked_node_view(f, item->initializer);
    if (!v0_indent(stream, depth) || fputs("const ", stream) < 0 ||
        !copy_call_emit_type(stream, f->context, init->type) ||
        fprintf(stream, " nl_pattern_%zu = ", id) < 0 ||
        !copy_call_emit_value(stream, f, item->initializer, depth, plan) ||
        fputs(";\n", stream) < 0)
        return false;
    for (NLCheckedNodeId r = item->first_argument; r;) {
        const NLCheckedNodeView *receiver = nl_checked_node_view(f, r);
        if (!v0_indent(stream, depth) ||
            !c17_map_local(stream, f->context, receiver->symbol,
                           copy_call_local(plan, receiver->symbol)) ||
            !copy_call_emit_declaration(
                stream, f->context, receiver->type,
                copy_call_written(f, receiver->symbol)) ||
            fprintf(stream, " nl_local_%zu = nl_pattern_%zu.f%zu;\n",
                    copy_call_local(plan, receiver->symbol), id,
                    receiver->field_index) < 0 ||
            !v0_indent(stream, depth) ||
            fprintf(stream, "(void)nl_local_%zu;\n",
                    copy_call_local(plan, receiver->symbol)) < 0)
            return false;
        r = receiver->next_argument;
    }
    return true;
}

static bool copy_call_emit_return(FILE *stream, const NLCheckedFragment *f,
                                  NLCheckedNodeId id, size_t depth,
                                  const CopyCallPlan *plan)
{
    if (!v0_indent(stream, depth) || fputs("return", stream) < 0)
        return false;
    const NLCheckedNodeView *value = nl_checked_node_view(f, id);
    if (value && value->type != plan->unit &&
        (fputc(' ', stream) == EOF ||
         !copy_call_emit_value(stream, f, id, depth, plan)))
        return false;
    return fputs(";\n", stream) >= 0;
}

static bool copy_call_emit_block(FILE *, const NLCheckedFragment *,
                                 const NLCheckedNodeView *, size_t,
                                 const CopyCallPlan *);

static bool copy_call_emit_carry(FILE *stream, const NLCheckedFragment *owner,
                                 NLCheckedNodeId site, size_t slot)
{
    return copy_call_emit_loop_name(stream, "carry", owner, site) &&
           (!slot || fprintf(stream, "_%zu", slot) >= 0);
}

static bool copy_call_emit_scalar_loop(FILE *stream, const NLCheckedFragment *f,
                                       NLCheckedNodeId id, size_t depth,
                                       const CopyCallPlan *plan)
{
    const NLCheckedNodeView *loop = nl_checked_node_view(f, id);
    const NLCheckedFragment *iteration = nl_checked_loop_body(f, id);
    const NLCheckedNodeView *root =
        nl_checked_node_view(iteration, iteration->root);
    const NLSymbolId parameter = iteration->scalar_loop_parameter;
    if (loop->result_count && loop->type != plan->unit &&
        (!v0_indent(stream, depth) ||
         !copy_call_emit_type(stream, f->context, loop->type) ||
         fputc(' ', stream) == EOF ||
         !copy_call_emit_loop_name(stream, "value", f, id) ||
         fputs(";\n", stream) < 0))
        return false;
    NLCheckedNodeId arg = loop->first_argument;
    for (size_t i = 0; i < loop->argument_count; ++i) {
        const NLCheckedNodeView *input = nl_checked_node_view(f, arg);
        if (!copy_call_emit_expression(stream, f, arg, depth, plan) ||
            !v0_indent(stream, depth) ||
            !copy_call_emit_type(stream, f->context, input->type) ||
            fputc(' ', stream) == EOF ||
            !copy_call_emit_carry(stream, f, id, i) ||
            fputs(" = ", stream) < 0 ||
            !copy_call_emit_value(stream, f, arg, depth, plan) ||
            fputs(";\n", stream) < 0)
            return false;
        arg = input->next_argument;
    }
    if (!v0_indent(stream, depth) || fputs("for (;;) {\n", stream) < 0)
        return false;
    for (size_t i = 0; i < loop->argument_count; ++i) {
        const NLSymbolId symbol = parameter + i;
        const NLTypeId type =
            iteration->context->bindings[symbol - 1].view.type;
        if (!v0_indent(stream, depth + 1) ||
            !c17_map_local(stream, iteration->context, symbol,
                           copy_call_local(plan, symbol)) ||
            !copy_call_emit_declaration(stream, iteration->context, type,
                                        copy_call_written(iteration, symbol)) ||
            fprintf(stream, " nl_local_%zu = ", copy_call_local(plan, symbol)) <
                0 ||
            !copy_call_emit_carry(stream, f, id, i) ||
            fputs(";\n", stream) < 0 || !v0_indent(stream, depth + 1) ||
            fprintf(stream, "(void)nl_local_%zu;\n",
                    copy_call_local(plan, symbol)) < 0)
            return false;
    }
    return copy_call_emit_block(stream, iteration, root, depth + 1, plan) &&
           v0_indent(stream, depth) && fputs("}\n", stream) >= 0;
}

static bool copy_call_emit_loop_exit(FILE *stream, const NLCheckedFragment *f,
                                     NLCheckedNodeId id, size_t depth,
                                     const CopyCallPlan *plan)
{
    const NLCheckedFragment *iteration = copy_call_iteration(f);
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedFragment *owner = iteration->scalar_loop_owner;
    const size_t loop = iteration->scalar_loop_site;
    NLCheckedNodeId arg = node->initializer;
    if (node->kind == NL_CHECKED_BREAK) {
        const NLCheckedNodeView *value = nl_checked_node_view(f, arg);
        return copy_call_emit_expression(stream, f, arg, depth, plan) &&
               (value->type == plan->unit ||
                (v0_indent(stream, depth) &&
                 copy_call_emit_loop_name(stream, "value", owner, loop) &&
                 fputs(" = ", stream) >= 0 &&
                 copy_call_emit_value(stream, f, arg, depth, plan) &&
                 fputs(";\n", stream) >= 0)) &&
               v0_indent(stream, depth) && fputs("break;\n", stream) >= 0;
    }
    /* Snapshot every evaluated actual in source order before replacing any
     * carry. All actuals see the parameters of the current iteration. */
    for (size_t i = 0; i < node->argument_count; ++i) {
        const NLCheckedNodeView *value = nl_checked_node_view(f, arg);
        if (!copy_call_emit_expression(stream, f, arg, depth, plan) ||
            !v0_indent(stream, depth) || fputs("const ", stream) < 0 ||
            !copy_call_emit_type(stream, f->context, value->type) ||
            fprintf(stream, " nl_loop_next_%zu_%zu = ", id, i) < 0 ||
            !copy_call_emit_value(stream, f, arg, depth, plan) ||
            fputs(";\n", stream) < 0)
            return false;
        arg = value->next_argument;
    }
    for (size_t i = 0; i < node->argument_count; ++i)
        if (!v0_indent(stream, depth) ||
            !copy_call_emit_carry(stream, owner, loop, i) ||
            fprintf(stream, " = nl_loop_next_%zu_%zu;\n", id, i) < 0)
            return false;
    return v0_indent(stream, depth) && fputs("continue;\n", stream) >= 0;
}

static bool copy_call_emit_nested_block(FILE *stream,
                                        const NLCheckedFragment *f,
                                        NLCheckedNodeId id, size_t depth,
                                        const CopyCallPlan *plan)
{
    const NLCheckedNodeView *block = nl_checked_node_view(f, id);
    const bool result = !block->terminates && block->type != plan->unit;
    const size_t inside = depth + 1;
    return (!result || (v0_indent(stream, depth) &&
                        copy_call_emit_type(stream, f->context, block->type) &&
                        fprintf(stream, " nl_block_result_%zu;\n", id) >= 0)) &&
           v0_indent(stream, depth) && fputs("{\n", stream) >= 0 &&
           copy_call_emit_block(stream, f, block, inside, plan) &&
           (!result ||
            (v0_indent(stream, inside) &&
             fprintf(stream, "nl_block_result_%zu = ", id) >= 0 &&
             copy_call_emit_value(stream, f, block->tail, inside, plan) &&
             fputs(";\n", stream) >= 0)) &&
           v0_indent(stream, depth) && fputs("}\n", stream) >= 0;
}

static bool copy_call_emit_take(FILE *stream, const NLCheckedFragment *f,
                                const NLCheckedNodeView *item, size_t depth,
                                const CopyCallPlan *plan)
{
    const NLCheckedNodeView *take = nl_checked_node_view(f, item->initializer);
    const NLCheckedNodeId pointer = take->first_argument;
    const NLCheckedNodeView *old =
        nl_checked_node_view(f, item->first_argument);
    const NLCheckedNodeView *empty =
        nl_checked_node_view(f, old->next_argument);
    return copy_call_emit_expression(stream, f, pointer, depth, plan) &&
           v0_indent(stream, depth) &&
           c17_map_local(stream, f->context, old->symbol,
                         copy_call_local(plan, old->symbol)) &&
           copy_call_emit_declaration(stream, f->context, take->type,
                                      copy_call_written(f, old->symbol)) &&
           fprintf(stream, " nl_local_%zu = *(",
                   copy_call_local(plan, old->symbol)) >= 0 &&
           copy_call_emit_type(stream, f->context, take->type) &&
           fputs(" *)", stream) >= 0 &&
           copy_call_emit_value(stream, f, pointer, depth, plan) &&
           fputs(";\n", stream) >= 0 && v0_indent(stream, depth) &&
           c17_map_local(stream, f->context, empty->symbol,
                         copy_call_local(plan, empty->symbol)) &&
           copy_call_emit_declaration(stream, f->context, empty->type, false) &&
           fprintf(stream,
                   " nl_local_%zu = ", copy_call_local(plan, empty->symbol)) >=
               0 &&
           copy_call_emit_value(stream, f, pointer, depth, plan) &&
           fputs(";\n", stream) >= 0 && v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_local_%zu;\n",
                   copy_call_local(plan, old->symbol)) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_local_%zu;\n",
                   copy_call_local(plan, empty->symbol)) >= 0;
}

static bool copy_call_emit_items(FILE *stream, const NLCheckedFragment *f,
                                 const NLCheckedNodeView *block, size_t depth,
                                 const CopyCallPlan *plan)
{
    for (NLCheckedNodeId id = block->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, id);
        if ((item->kind == NL_CHECKED_IF || item->kind == NL_CHECKED_MATCH ||
             item->kind == NL_CHECKED_LOOP) &&
            item->terminates)
            return copy_call_emit_expression(stream, f, id, depth, plan);
        if (item->kind == NL_CHECKED_BREAK || item->kind == NL_CHECKED_CONTINUE)
            return copy_call_emit_loop_exit(stream, f, id, depth, plan);
        const NLCheckedNodeId init =
            item->kind == NL_CHECKED_BLOCK ? id : item->initializer;
        const NLCheckedNodeView *value = nl_checked_node_view(f, init);
        if (item->kind == NL_CHECKED_MULTI_BINDING) {
            if (!copy_call_emit_take(stream, f, item, depth, plan))
                return false;
            id = item->next_item;
            continue;
        }
        if (!copy_call_emit_expression(stream, f, init, depth, plan))
            return false;
        if (item->kind == NL_CHECKED_RETURN)
            return copy_call_emit_return(stream, f, init, depth, plan);
        if (value->terminates)
            return true;
        if (item->kind == NL_CHECKED_BINDING && value->type != plan->unit) {
            if (!v0_indent(stream, depth) ||
                !c17_map_local(stream, f->context, item->symbol,
                               copy_call_local(plan, item->symbol)) ||
                !copy_call_emit_declaration(
                    stream, f->context, value->type,
                    copy_call_written(f, item->symbol)) ||
                fprintf(stream, " nl_local_%zu = ",
                        copy_call_local(plan, item->symbol)) < 0 ||
                !copy_call_emit_value(stream, f, init, depth, plan) ||
                fputs(";\n", stream) < 0 || !v0_indent(stream, depth) ||
                fprintf(stream, "(void)nl_local_%zu;\n",
                        copy_call_local(plan, item->symbol)) < 0)
                return false;
        } else if (item->kind == NL_CHECKED_AGGREGATE_BINDING) {
            if (!copy_call_emit_pattern(stream, f, id, item, depth, plan))
                return false;
        } else if (value->type != plan->unit &&
                   (!v0_indent(stream, depth) || fputs("(void)", stream) < 0 ||
                    !copy_call_emit_value(stream, f, init, depth, plan) ||
                    fputs(";\n", stream) < 0)) {
            return false;
        }
        id = item->next_item;
    }
    return true;
}

static bool copy_call_emit_block(FILE *stream, const NLCheckedFragment *f,
                                 const NLCheckedNodeView *block, size_t depth,
                                 const CopyCallPlan *plan)
{
    return copy_call_emit_items(stream, f, block, depth, plan) &&
           (!block->tail ||
            copy_call_emit_expression(stream, f, block->tail, depth, plan));
}

static bool copy_call_emit_selection(FILE *stream, const NLCheckedFragment *f,
                                     NLCheckedNodeId id, size_t depth,
                                     const CopyCallPlan *plan)
{
    NLCheckedIfParts parts;
    if (!nl_checked_if_parts(f, id, &parts))
        return false;
    const NLCheckedNodeView *node = parts.choice;
    const bool result = node->result_count && node->type != plan->unit;
    if (!copy_call_emit_expression(stream, f, node->initializer, depth, plan) ||
        (result &&
         (!v0_indent(stream, depth) ||
          !copy_call_emit_type(stream, f->context, node->type) ||
          fprintf(stream, " nl_if_value_%zu_%zu;\n", depth, id) < 0)) ||
        !v0_indent(stream, depth) || fputs("if (", stream) < 0 ||
        !copy_call_emit_value(stream, f, node->initializer, depth, plan) ||
        fputs(") {\n", stream) < 0)
        return false;
    const size_t inside = depth + 1;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedIfArmParts *arm = &parts.arms[i];
        if (!copy_call_emit_block(stream, arm->fragment, arm->block, inside,
                                  plan))
            return false;
        if (result && !arm->root->terminates &&
            (!v0_indent(stream, inside) ||
             fprintf(stream, "nl_if_value_%zu_%zu = ", depth, id) < 0 ||
             !copy_call_emit_value(stream, arm->fragment, arm->block->tail,
                                   inside, plan) ||
             fputs(";\n", stream) < 0))
            return false;
        if (!v0_indent(stream, depth) ||
            fputs(i == 0 ? "} else {\n" : "}\n", stream) < 0)
            return false;
    }
    return true;
}

static bool copy_call_emit_variant_field(FILE *stream, const NLTypeEntry *sum,
                                         size_t index)
{
    char name[64];
    return c17_sum_member_name(sum, index, name, sizeof(name)) &&
           fputs(name, stream) >= 0;
}

static bool copy_call_emit_sum(FILE *stream, const NLCheckedFragment *f,
                               NLCheckedNodeId id, size_t depth,
                               const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLTypeEntry *sum = &f->context->types[node->type - 1];
    const size_t index = node->variant - 1;
    const bool has_payload = sum->variant_types[index] != 0;
    if ((has_payload && !copy_call_emit_expression(stream, f, node->initializer,
                                                   depth, plan)) ||
        !v0_indent(stream, depth) ||
        !copy_call_emit_type(stream, f->context, node->type) ||
        fprintf(stream, " nl_result_%zu = {.tag = %zu", id, node->variant) < 0)
        return false;
    if (has_payload &&
        (fputs(", .", stream) < 0 ||
         !copy_call_emit_variant_field(stream, sum, index) ||
         fputs(" = ", stream) < 0 ||
         !copy_call_emit_value(stream, f, node->initializer, depth, plan)))
        return false;
    return fputs("};\n", stream) >= 0;
}

static bool copy_call_emit_match(FILE *stream, const NLCheckedFragment *f,
                                 NLCheckedNodeId id, size_t depth,
                                 const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *input = nl_checked_node_view(f, node->initializer);
    const bool borrowed = node->borrowed_match;
    const NLTypeId sum =
        borrowed ? f->context->types[input->type - 1].view.target : input->type;
    const NLTypeEntry *type = &f->context->types[sum - 1];
    const char *member = borrowed ? "->" : ".";
    const bool result = node->result_count && node->type != plan->unit;
    if (!copy_call_emit_expression(stream, f, node->initializer, depth, plan) ||
        !v0_indent(stream, depth) ||
        !copy_call_emit_declaration(stream, f->context, input->type, false) ||
        fprintf(stream, " nl_matched_%zu_%zu = ", depth, id) < 0 ||
        !copy_call_emit_value(stream, f, node->initializer, depth, plan) ||
        fputs(";\n", stream) < 0 ||
        (result &&
         (!v0_indent(stream, depth) ||
          !copy_call_emit_type(stream, f->context, node->type) ||
          fprintf(stream, " nl_match_value_%zu_%zu;\n", depth, id) < 0)))
        return false;
    /* A C switch would capture a Break targeting the enclosing iteration.
     * Select the dispatch form from the validated lexical loop ancestry. */
    const bool in_loop = copy_call_iteration(f) != NULL;
    if (!in_loop && (!v0_indent(stream, depth) ||
                     fprintf(stream, "switch (nl_matched_%zu_%zu%stag) {\n",
                             depth, id, member) < 0))
        return false;
    const size_t inside = depth + 1;
    for (size_t i = 0; i < node->item_count; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(f, id, i);
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        const NLCheckedNodeView *body =
            nl_checked_node_view(arm, root->initializer);
        if (!v0_indent(stream, depth))
            return false;
        if ((in_loop
                 ? fprintf(stream, "%sif (nl_matched_%zu_%zu%stag == %zu) {\n",
                           i ? "else " : "", depth, id, member, root->variant)
                 : fprintf(stream, "case %zu: {\n", root->variant)) < 0)
            return false;
        if (root->symbol) {
            const NLTypeId bound =
                borrowed ? arm->context->bindings[root->symbol - 1].view.type
                         : type->variant_types[root->variant - 1];
            if (!v0_indent(stream, inside) ||
                !c17_map_local(stream, arm->context, root->symbol,
                               copy_call_local(plan, root->symbol)) ||
                !copy_call_emit_declaration(
                    stream, arm->context, bound,
                    !borrowed && copy_call_written(arm, root->symbol)) ||
                fprintf(stream, " nl_local_%zu = ",
                        copy_call_local(plan, root->symbol)) < 0)
                return false;
            /* Domain loans are static witnesses, including this projection
             * of the actual held payload. Their C carrier is zero. */
            if (borrowed && copy_call_domain_read_type(arm->context, bound)) {
                if (fputs("0", stream) < 0)
                    return false;
            } else if (fprintf(stream, "%snl_matched_%zu_%zu%s",
                               borrowed ? "&" : "", depth, id, member) < 0 ||
                       !copy_call_emit_variant_field(stream, type,
                                                     root->variant - 1)) {
                return false;
            }
            if (fputs(";\n", stream) < 0 || !v0_indent(stream, inside) ||
                fprintf(stream, "(void)nl_local_%zu;\n",
                        copy_call_local(plan, root->symbol)) < 0)
                return false;
        }
        if (!copy_call_emit_block(stream, arm, body, inside, plan))
            return false;
        if (result && !root->terminates &&
            (!v0_indent(stream, inside) ||
             fprintf(stream, "nl_match_value_%zu_%zu = ", depth, id) < 0 ||
             !copy_call_emit_value(stream, arm, body->tail, inside, plan) ||
             fputs(";\n", stream) < 0))
            return false;
        if ((!in_loop && !root->terminates &&
             (!v0_indent(stream, inside) || fputs("break;\n", stream) < 0)) ||
            !v0_indent(stream, depth) || fputs("}\n", stream) < 0)
            return false;
    }
    if (in_loop)
        return v0_indent(stream, depth) &&
               fputs("else { abort(); }\n", stream) >= 0;
    return v0_indent(stream, depth) &&
           fputs("default: abort();\n", stream) >= 0 &&
           v0_indent(stream, depth) && fputs("}\n", stream) >= 0;
}

/* An operand observed in a hypothetical arm need not satisfy the operation's
 * precondition there. Unsigned C arithmetic and a mathematical reconstruction
 * keep even that emitted expression free of signed C overflow. On a reached
 * edge CHECK has proved the ordinary signed result fits. */
static bool copy_call_emit_signed_bits(FILE *stream, const NLIntegerType *type,
                                       NLIntegerOp op, NLCheckedNodeId id,
                                       size_t depth)
{
    const uintmax_t mask = nl_integer_mask(type);
    const uintmax_t maximum = nl_integer_sign(type) - 1;
    return v0_indent(stream, depth) &&
           fprintf(stream,
                   "const uintmax_t nl_bits_%zu = ((uintmax_t)nl_int_%zu_0 %s "
                   "(uintmax_t)nl_int_%zu_1) & UINTMAX_C(%ju);\n",
                   id, id, nl_integer_operators[op], id, mask) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(
               stream,
               "const %s nl_binary_%zu = (%s)(nl_bits_%zu <= UINTMAX_C(%ju) "
               "? (intmax_t)nl_bits_%zu : -INTMAX_C(1) - "
               "(intmax_t)(UINTMAX_C(%ju) ^ nl_bits_%zu));\n",
               type->c_type, id, type->c_type, id, maximum, id, mask, id) >= 0;
}

static bool copy_call_emit_integer_binary(FILE *stream,
                                          const NLCheckedFragment *f,
                                          NLCheckedNodeId id, size_t depth,
                                          const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeId left = node->first_argument;
    const NLCheckedNodeView *lhs = nl_checked_node_view(f, left);
    const NLCheckedNodeId right = lhs->next_argument;
    const NLIntegerType *integer =
        copy_call_integer_type(f->context, lhs->type);
    const NLIntegerOp op = nl_integer_read_op(f->source, node->name);
    const bool shift = nl_integer_shift(op);
    const NLCheckedNodeId actuals[] = {left, right};
    for (size_t i = 0; i < 2; ++i)
        if (!copy_call_emit_expression(stream, f, actuals[i], depth, plan) ||
            !v0_indent(stream, depth) ||
            fprintf(stream, "const %s nl_int_%zu_%zu = ",
                    shift && i ? "size_t" : integer->c_type, id, i) < 0 ||
            !copy_call_emit_value(stream, f, actuals[i], depth, plan) ||
            fputs(";\n", stream) < 0)
            return false;
    const bool signed_type = integer->family == NL_INTEGER_SIGNED;
    bool guard = false;
    if (shift) {
        NLSemanticValueView count;
        if (!copy_call_scalar_value(f, nl_checked_node_view(f, right), &count))
            return false;
        guard = !count.scalar_known || count.scalar_value >= integer->bits;
    }
    if (nl_integer_divrem(op) || (signed_type && nl_integer_arithmetic(op))) {
        const NLCheckedNodeView *rhs = nl_checked_node_view(f, right);
        NLSemanticValueView a, b;
        bool known;
        size_t bits;
        if (!copy_call_scalar_value(f, lhs, &a) ||
            !copy_call_scalar_value(f, rhs, &b))
            return false;
        guard = nl_integer_eval(integer, op, a, b, &known, &bits) !=
                NL_INTEGER_PROVEN;
    }
    if (guard && signed_type && !nl_integer_divrem(op))
        return copy_call_emit_signed_bits(stream, integer, op, id, depth);
    if (guard) {
        if (!v0_indent(stream, depth) ||
            fprintf(stream,
                    "const _Bool nl_division_invalid_%zu = nl_int_%zu_1 ", id,
                    id) < 0 ||
            (shift ? fprintf(stream, ">= %u", integer->bits)
                   : fputs("== 0", stream)) < 0)
            return false;
        if (signed_type && op == NL_INTEGER_DIV &&
            (fprintf(stream, " || (nl_int_%zu_0 == ", id) < 0 ||
             !copy_call_emit_integer_literal(
                 stream, integer, (size_t)nl_integer_sign(integer)) ||
             fprintf(stream, " && nl_int_%zu_1 == -1)", id) < 0))
            return false;
        if (fputs(";\n", stream) < 0)
            return false;
    }
    if (!v0_indent(stream, depth) || fputs("const ", stream) < 0 ||
        !copy_call_emit_type(stream, f->context, node->type) ||
        fprintf(stream, " nl_binary_%zu = ", id) < 0)
        return false;
    if (guard &&
        fprintf(stream, "nl_division_invalid_%zu ? (abort(), 0) : ", id) < 0)
        return false;
    if (op == NL_INTEGER_REM && signed_type &&
        fprintf(stream, "nl_int_%zu_1 == -1 ? 0 : ", id) < 0)
        return false;
    const char *wide = signed_type ? "intmax_t" : "uintmax_t";
    if (fputc('(', stream) < 0 ||
        !copy_call_emit_type(stream, f->context, node->type) ||
        fprintf(stream, ")((%s)nl_int_%zu_0 %s (%s)", wide, id,
                nl_integer_operators[op], wide) < 0)
        return false;
    /* The host optimizer must also see a legal divisor in speculatively
     * simplified C expressions from a short-circuited source arm. */
    return guard ? fprintf(stream,
                           "(nl_division_invalid_%zu ? 1 : nl_int_%zu_1));\n",
                           id, id) >= 0
                 : fprintf(stream, "nl_int_%zu_1);\n", id) >= 0;
}

static bool copy_call_zero_constant(const NLCheckedFragment *f,
                                    NLCheckedNodeId id)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    while (nl_ordinary_integer_conversion(f, f->context, node))
        node = nl_checked_node_view(f, node->first_argument);
    return (node->kind == NL_CHECKED_USIZE_LITERAL ||
            node->kind == NL_CHECKED_INTEGER_LITERAL ||
            node->kind == NL_CHECKED_U8_LITERAL ||
            node->kind == NL_CHECKED_U16_LITERAL) &&
           !node->scalar_result.value;
}

static bool copy_call_emit_operand(FILE *stream, const NLCheckedFragment *f,
                                   NLCheckedNodeId id, size_t depth,
                                   const char *side, NLCheckedNodeId operand,
                                   const CopyCallPlan *plan)
{
    return v0_indent(stream, depth) &&
           fprintf(stream, "const size_t nl_%s_%zu = ", side, id) >= 0 &&
           copy_call_emit_value(stream, f, operand, depth, plan) &&
           fputs(";\n", stream) >= 0;
}

static bool copy_call_emit_binary(FILE *stream, const NLCheckedFragment *f,
                                  NLCheckedNodeId id, size_t depth,
                                  const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const char *op;
    switch (node->kind) {
    case NL_CHECKED_ADDR_EQUALITY:
    case NL_CHECKED_UINTPTR_EQUALITY:
        op = "==";
        break;
    case NL_CHECKED_ADDR_INEQUALITY:
    case NL_CHECKED_UINTPTR_INEQUALITY:
        op = "!=";
        break;
    case NL_CHECKED_USIZE_ADDITION:
    case NL_CHECKED_UINTPTR_ADDITION:
        op = "+";
        break;
    case NL_CHECKED_USIZE_SUBTRACTION:
    case NL_CHECKED_UINTPTR_SUBTRACTION:
        op = "-";
        break;
    case NL_CHECKED_USIZE_MULTIPLICATION:
        op = "*";
        break;
    case NL_CHECKED_USIZE_DIVISION:
        op = "/";
        break;
    case NL_CHECKED_USIZE_REMAINDER:
    case NL_CHECKED_UINTPTR_REMAINDER:
        op = "%";
        break;
    default:
        op = nl_comparison_spelling(
            nl_checked_usize_comparison(f->source, node));
        break;
    }
    const NLCheckedNodeId lhs = node->first_argument;
    const NLCheckedNodeView *left = nl_checked_node_view(f, lhs);
    const NLCheckedNodeId rhs = left->next_argument;
    if (!op || !copy_call_emit_expression(stream, f, lhs, depth, plan))
        return false;
    /* Stage the evaluated left value before the right operand can run work
     * of its own. A right name or literal has no effects. An order against
     * the constant 0 uses an object, because C compilers warn that such an
     * unsigned comparison is always true or always false. */
    const NLCheckedNodeView *right = nl_checked_node_view(f, rhs);
    const bool order = *op == '<' || *op == '>';
    const bool capture_left = left->kind == NL_CHECKED_FIELD_READ ||
                              (order && copy_call_zero_constant(f, lhs)) ||
                              (right->kind != NL_CHECKED_IDENTIFIER &&
                               right->kind != NL_CHECKED_USIZE_LITERAL);
    const bool capture_right = order && copy_call_zero_constant(f, rhs);
    return (!capture_left ||
            copy_call_emit_operand(stream, f, id, depth, "left", lhs, plan)) &&
           copy_call_emit_expression(stream, f, rhs, depth, plan) &&
           (!capture_right ||
            copy_call_emit_operand(stream, f, id, depth, "right", rhs, plan)) &&
           v0_indent(stream, depth) && fputs("const ", stream) >= 0 &&
           copy_call_emit_type(stream, f->context, node->type) &&
           fprintf(stream, " nl_binary_%zu = ", id) >= 0 &&
           (capture_left ? fprintf(stream, "nl_left_%zu", id) >= 0
                         : copy_call_emit_value(stream, f, lhs, depth, plan)) &&
           fprintf(stream, " %s ", op) >= 0 &&
           (capture_right
                ? fprintf(stream, "nl_right_%zu", id) >= 0
                : copy_call_emit_value(stream, f, rhs, depth, plan)) &&
           fputs(";\n", stream) >= 0;
}

/* As for actuals, stage all member expressions in source order. Declaration
 * indices select the designated C members after evaluation. */
static bool copy_call_emit_product(FILE *stream, const NLCheckedFragment *f,
                                   NLCheckedNodeId id, size_t depth,
                                   const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    for (NLCheckedNodeId a = node->first_argument; a;) {
        const NLCheckedNodeView *field = nl_checked_node_view(f, a);
        if (!copy_call_emit_expression(stream, f, field->initializer, depth,
                                       plan) ||
            !v0_indent(stream, depth) ||
            !copy_call_emit_declaration(stream, f->context, field->type,
                                        false) ||
            fprintf(stream, " nl_member_%zu = ", a) < 0 ||
            !copy_call_emit_value(stream, f, field->initializer, depth, plan) ||
            fputs(";\n", stream) < 0)
            return false;
        a = field->next_argument;
    }
    if (!v0_indent(stream, depth) ||
        fprintf(stream, "const nl_type_%zu nl_product_%zu = {", node->type,
                id) < 0)
        return false;
    for (NLCheckedNodeId a = node->first_argument; a;) {
        const NLCheckedNodeView *field = nl_checked_node_view(f, a);
        if (fprintf(stream, " .f%zu = nl_member_%zu,", field->field_index, a) <
            0)
            return false;
        a = field->next_argument;
    }
    return fputs(" };\n", stream) >= 0;
}

static bool copy_call_emit_array(FILE *stream, const NLCheckedFragment *f,
                                 NLCheckedNodeId id, size_t depth,
                                 const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLTypeId member = f->context->types[node->type - 1].view.target;
    if (!node->argument_count)
        return v0_indent(stream, depth) &&
               fprintf(stream, "const nl_type_%zu nl_array_%zu = {0};\n",
                       node->type, id) >= 0;
    for (NLCheckedNodeId a = node->first_argument; a;) {
        const NLCheckedNodeView *init = nl_checked_node_view(f, a);
        if (!copy_call_emit_expression(stream, f, a, depth, plan) ||
            !v0_indent(stream, depth) || fputs("const ", stream) < 0 ||
            !copy_call_emit_type(stream, f->context, member) ||
            fprintf(stream, " nl_element_%zu = ", a) < 0 ||
            !copy_call_emit_value(stream, f, a, depth, plan) ||
            fputs(";\n", stream) < 0)
            return false;
        a = init->next_argument;
    }
    if (!v0_indent(stream, depth) ||
        fprintf(stream, "const nl_type_%zu nl_array_%zu = { .elements = {",
                node->type, id) < 0)
        return false;
    for (NLCheckedNodeId a = node->first_argument; a;) {
        if (fprintf(stream, " nl_element_%zu,", a) < 0)
            return false;
        a = nl_checked_node_view(f, a)->next_argument;
    }
    return fputs(" } };\n", stream) >= 0;
}

static bool copy_call_emit_change(FILE *stream, const NLCheckedFragment *f,
                                  NLCheckedNodeId id, size_t depth,
                                  const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeId ref = node->first_argument;
    const NLCheckedNodeId incoming =
        nl_checked_node_view(f, ref)->next_argument;
    const NLTypeId type = nl_checked_node_view(f, incoming)->type;
    return copy_call_emit_expression(stream, f, ref, depth, plan) &&
           copy_call_emit_expression(stream, f, incoming, depth, plan) &&
           v0_indent(stream, depth) && fputs("const ", stream) >= 0 &&
           copy_call_emit_type(stream, f->context, type) &&
           fprintf(stream, " nl_incoming_%zu = ", id) >= 0 &&
           copy_call_emit_value(stream, f, incoming, depth, plan) &&
           fputs(";\n", stream) >= 0 &&
           (node->kind == NL_CHECKED_STORE ||
            (v0_indent(stream, depth) && fputs("const ", stream) >= 0 &&
             copy_call_emit_type(stream, f->context, type) &&
             fprintf(stream, " nl_replace_old_%zu = *", id) >= 0 &&
             copy_call_emit_value(stream, f, ref, depth, plan) &&
             fputs(";\n", stream) >= 0 &&
             (type != plan->unit ||
              (v0_indent(stream, depth) &&
               fprintf(stream, "(void)nl_replace_old_%zu;\n", id) >= 0)))) &&
           v0_indent(stream, depth) && fputc('*', stream) != EOF &&
           copy_call_emit_value(stream, f, ref, depth, plan) &&
           fprintf(stream, " = nl_incoming_%zu;\n", id) >= 0;
}

static bool copy_call_emit_span(FILE *stream, const NLCheckedFragment *f,
                                NLCheckedNodeId id, size_t depth,
                                const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (!copy_call_emit_actuals(stream, f, id, depth, plan))
        return false;
    if (node->kind == NL_CHECKED_SPAN_LENGTH)
        return v0_indent(stream, depth) &&
               fprintf(stream,
                       "const size_t nl_span_length_%zu = "
                       "nl_actual_%zu_0.length;\n",
                       id, id) >= 0;

    size_t array_length = 0;
    NLTypeId heap_element = 0;
    if (node->kind == NL_CHECKED_ARRAY_SPAN) {
        const NLTypeId array =
            f->context
                ->types[nl_checked_node_view(f, node->first_argument)->type - 1]
                .view.target;
        const NLSemanticTypeView backing = f->context->types[array - 1].view;
        array_length = backing.element_count;
        heap_element = backing.owns_heap ? backing.target : 0;
        if (!array_length &&
            (!v0_indent(stream, depth) ||
             fprintf(stream, "(void)nl_actual_%zu_0;\n", id) < 0))
            return false;
    }
    if (!v0_indent(stream, depth) ||
        !copy_call_emit_declaration(stream, f->context, node->type, false) ||
        fprintf(stream, " nl_span_%zu = ", id) < 0)
        return false;
    switch (node->kind) {
    case NL_CHECKED_ARRAY_SPAN:
        if (heap_element) {
            if (fputs("{ (", stream) < 0 ||
                !copy_call_emit_type(stream, f->context, heap_element) ||
                fprintf(stream,
                        " *)nl_actual_%zu_0->data, nl_actual_%zu_0->length }",
                        id, id) < 0)
                return false;
            break;
        }
        if (array_length ? fprintf(stream, "{ nl_actual_%zu_0->elements, %zu }",
                                   id, array_length) < 0
                         : fputs("{ NULL, 0 }", stream) < 0)
            return false;
        break;
    case NL_CHECKED_SUBSPAN:
        /* Empty spans have no data pointer, even when derived from a span
         * that already has no storage. Do not form NULL + 0. */
        if (fprintf(stream,
                    "{ nl_actual_%zu_2 ? nl_actual_%zu_0.data + nl_actual_%zu_1"
                    " : NULL, nl_actual_%zu_2 }",
                    id, id, id, id) < 0)
            return false;
        break;
    case NL_CHECKED_SPAN_ELEMENT:
        if (fprintf(stream, "nl_actual_%zu_0.data + nl_actual_%zu_1", id, id) <
            0)
            return false;
        break;
    default:
        return false;
    }
    return fputs(";\n", stream) >= 0 && v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_span_%zu;\n", id) >= 0;
}

/* An empty span can have no data pointer, which memmove does not take. */
static bool copy_call_emit_copy_elements(FILE *stream,
                                         const NLCheckedFragment *f,
                                         NLCheckedNodeId id, size_t depth,
                                         const CopyCallPlan *plan)
{
    return copy_call_emit_actuals(stream, f, id, depth, plan) &&
           v0_indent(stream, depth) &&
           fprintf(stream, "if (nl_actual_%zu_0.length)\n", id) >= 0 &&
           v0_indent(stream, depth + 1) &&
           fprintf(stream,
                   "memmove(nl_actual_%zu_0.data, nl_actual_%zu_1.data, "
                   "nl_actual_%zu_0.length * sizeof(*nl_actual_%zu_0.data));\n",
                   id, id, id, id) >= 0;
}

/* The bytes of a Storage are those of its allocation, which memmove and the
 * character types can access whatever they hold. */
static bool copy_call_emit_raw_bytes(FILE *stream, const NLCheckedFragment *f,
                                     NLCheckedNodeId id, size_t depth,
                                     const CopyCallPlan *plan)
{
    const NLCheckedKind kind = nl_checked_node_view(f, id)->kind;
    if (!copy_call_emit_actuals(stream, f, id, depth, plan) ||
        !v0_indent(stream, depth))
        return false;
    switch (kind) {
    case NL_CHECKED_STORAGE_LEN:
        return fprintf(stream, "(void)nl_actual_%zu_0;\n", id) >= 0;
    case NL_CHECKED_STORAGE_READ_BYTE:
        return fprintf(stream,
                       "const uint8_t nl_raw_byte_%zu = "
                       "((const unsigned char *)*nl_actual_%zu_0)"
                       "[nl_actual_%zu_1];\n",
                       id, id, id) >= 0 &&
               v0_indent(stream, depth) &&
               fprintf(stream, "(void)nl_raw_byte_%zu;\n", id) >= 0;
    case NL_CHECKED_STORAGE_WRITE_BYTE:
        return fprintf(stream,
                       "((unsigned char *)*nl_actual_%zu_0)[nl_actual_%zu_1] "
                       "= nl_actual_%zu_2;\n",
                       id, id, id) >= 0;
    default:
        return fprintf(stream,
                       "memmove((unsigned char *)*nl_actual_%zu_0 + "
                       "nl_actual_%zu_1, (const unsigned char *)"
                       "*nl_actual_%zu_2 + nl_actual_%zu_3, "
                       "nl_actual_%zu_4);\n",
                       id, id, id, id, id) >= 0;
    }
}

static bool copy_call_emit_heap(FILE *stream, const NLCheckedFragment *f,
                                NLCheckedNodeId id, size_t depth,
                                const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeId arg = node->first_argument;
    if (!copy_call_emit_expression(stream, f, arg, depth, plan) ||
        !v0_indent(stream, depth))
        return false;
    if (node->kind == NL_CHECKED_RELEASE_HEAP)
        return fputs("nl_release_heap(", stream) >= 0 &&
               copy_call_emit_value(stream, f, arg, depth, plan) &&
               fputs(");\n", stream) >= 0;
    const NLTypeEntry *sum = &f->context->types[node->type - 1];
    const NLTypeId element =
        f->context->types[sum->variant_types[1] - 1].view.target;
    return copy_call_emit_type(stream, f->context, node->type) &&
           fprintf(stream, " nl_result_%zu = {.tag = 1};\n", id) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream, "if (nl_try_heap_array(&nl_result_%zu.", id) >= 0 &&
           copy_call_emit_variant_field(stream, sum, 1) &&
           fputs(", ", stream) >= 0 &&
           copy_call_emit_value(stream, f, arg, depth, plan) &&
           fputs(", sizeof(", stream) >= 0 &&
           copy_call_emit_type(stream, f->context, element) &&
           fputs(")))\n", stream) >= 0 && v0_indent(stream, depth + 1) &&
           fprintf(stream, "nl_result_%zu.tag = 2;\n", id) >= 0;
}

static bool copy_call_emit_trial(FILE *stream, const NLSemanticContext *c,
                                 const NLCheckedNodeView *trial,
                                 NLCheckedNodeId handle, size_t depth)
{
    const NLTypeId type = trial->allocation_target;
    return v0_indent(stream, depth) &&
           fputs("_Static_assert(sizeof(", stream) >= 0 &&
           copy_call_emit_type(stream, c, type) &&
           fprintf(stream, ") == %zu && _Alignof(", trial->allocation_size) >=
               0 &&
           copy_call_emit_type(stream, c, type) &&
           fprintf(
               stream,
               ") == %zu && _Alignof(max_align_t) >= %zu, \"grant layout\");\n",
               trial->allocation_alignment, trial->allocation_alignment) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream,
                   "const uintptr_t nl_grant_%zu = "
                   "(uintptr_t)nl_allocate_one(sizeof(",
                   handle) >= 0 &&
           copy_call_emit_type(stream, c, type) && fputs("));\n", stream) >= 0;
}

/* The existing success arm turns the one trial address into its checked
 * Allocation and Storage carriers. A bound trial was evaluated by its let. */
static bool copy_call_emit_grant_match(FILE *stream, const NLCheckedFragment *f,
                                       NLCheckedNodeId id, size_t depth,
                                       const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *trial = nl_checked_node_view(f, node->initializer);
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeId handle = trial->symbol ? node->initializer : id;
    const bool value = node->result_count && node->type != plan->unit;
    if ((value &&
         (!v0_indent(stream, depth) ||
          !copy_call_emit_type(stream, c, node->type) ||
          fprintf(stream, " nl_match_value_%zu_%zu;\n", depth, id) < 0)) ||
        (!trial->symbol &&
         !copy_call_emit_trial(stream, c, trial, handle, depth)) ||
        !v0_indent(stream, depth) ||
        fprintf(stream, "if (!nl_grant_%zu) {\n", handle) < 0)
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(f, id, i);
        const NLCheckedNodeView *root = nl_checked_node_view(arm, arm->root);
        const NLCheckedNodeView *block = nl_checked_node_view(arm, root->tail);
        const size_t inside = depth + 1;
        if (i) {
            const NLTypeId bundle =
                arm->context->bindings[root->symbol - 1].view.type;
            if (!v0_indent(stream, inside) ||
                !c17_map_local(stream, arm->context, root->symbol,
                               copy_call_local(plan, root->symbol)) ||
                fputs("const ", stream) < 0 ||
                !copy_call_emit_type(stream, arm->context, bundle) ||
                fprintf(
                    stream, " nl_local_%zu = {nl_grant_%zu, nl_grant_%zu};\n",
                    copy_call_local(plan, root->symbol), handle, handle) < 0 ||
                !v0_indent(stream, inside) ||
                fprintf(stream, "(void)nl_local_%zu;\n",
                        copy_call_local(plan, root->symbol)) < 0)
                return false;
        }
        if (!copy_call_emit_block(stream, arm, block, inside, plan) ||
            (value && !block->terminates &&
             (!v0_indent(stream, inside) ||
              fprintf(stream, "nl_match_value_%zu_%zu = ", depth, id) < 0 ||
              !copy_call_emit_value(stream, arm, block->tail, inside, plan) ||
              fputs(";\n", stream) < 0)) ||
            !v0_indent(stream, depth) ||
            fputs(i == 0 ? "} else {\n" : "}\n", stream) < 0)
            return false;
    }
    return true;
}

static bool copy_call_emit_grant_operation(FILE *stream,
                                           const NLCheckedFragment *f,
                                           NLCheckedNodeId id, size_t depth,
                                           const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (node->kind == NL_CHECKED_DOMAIN_CREATE)
        return true;
    const NLCheckedNodeId left = node->first_argument;
    if (!copy_call_emit_expression(stream, f, left, depth, plan))
        return false;
    /* Ending a Domain has no action of its own, but its operand may. */
    if (node->kind == NL_CHECKED_DOMAIN_FINALIZE)
        return nl_checked_node_view(f, left)->kind == NL_CHECKED_IDENTIFIER ||
               (v0_indent(stream, depth) && fputs("(void)", stream) >= 0 &&
                copy_call_emit_value(stream, f, left, depth, plan) &&
                fputs(";\n", stream) >= 0);
    switch (node->kind) {
    case NL_CHECKED_INTO_SLOT:
    case NL_CHECKED_ERASE_SLOT:
    case NL_CHECKED_DESTROY:
        return true;
    case NL_CHECKED_REF_FROM_PTR: {
        const NLSemanticTypeView ref = f->context->types[node->type - 1].view;
        return (!node->vouched ||
                (v0_indent(stream, depth) &&
                 fputs("/* unchecked: the author vouches for the target. */\n",
                       stream) >= 0)) &&
               v0_indent(stream, depth) &&
               copy_call_emit_declaration(stream, f->context, node->type,
                                          false) &&
               fprintf(stream, " nl_grant_ref_%zu = (%s", id,
                       ref.access == NL_ACCESS_WRITE ? "" : "const ") >= 0 &&
               copy_call_emit_type(stream, f->context, ref.target) &&
               fputs(" *)", stream) >= 0 &&
               copy_call_emit_value(stream, f, left, depth, plan) &&
               fputs(";\n", stream) >= 0;
    }
    default:
        break;
    }
    const NLCheckedNodeId right = nl_checked_node_view(f, left)->next_argument;
    if (!copy_call_emit_expression(stream, f, right, depth, plan) ||
        !v0_indent(stream, depth))
        return false;
    if (node->kind == NL_CHECKED_DEALLOCATE)
        return fputs("{\n", stream) >= 0 && v0_indent(stream, depth + 1) &&
               fputs("void (*volatile nl_release_one)(void *) = free;\n",
                     stream) >= 0 &&
               v0_indent(stream, depth + 1) &&
               fputs("nl_release_one((void *)", stream) >= 0 &&
               copy_call_emit_value(stream, f, left, depth + 1, plan) &&
               fputs(");\n", stream) >= 0 && v0_indent(stream, depth) &&
               fputs("}\n", stream) >= 0;
    return fputs("*(", stream) >= 0 &&
           copy_call_emit_type(stream, f->context,
                               nl_checked_node_view(f, right)->type) &&
           fputs(" *)", stream) >= 0 &&
           copy_call_emit_value(stream, f, left, depth, plan) &&
           fputs(" = ", stream) >= 0 &&
           copy_call_emit_value(stream, f, right, depth, plan) &&
           fputs(";\n", stream) >= 0;
}

static bool copy_call_emit_loan(FILE *stream, const NLCheckedFragment *f,
                                NLCheckedNodeId id, size_t depth,
                                const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *body = nl_checked_node_view(f, node->initializer);
    const NLCheckedLoanPlan *loan = &node->loan;
    const bool domain = copy_grant_domain_loan(f, node);
    const NLTypeId target = f->context->places[loan->place - 1].type;
    const bool result = node->result_count && node->type != plan->unit;
    if (result && (!v0_indent(stream, depth) ||
                   !copy_call_emit_type(stream, f->context, node->type) ||
                   fprintf(stream, " nl_loan_result_%zu;\n", id) < 0))
        return false;
    if (!v0_indent(stream, depth) || fputs("{\n", stream) < 0)
        return false;
    if (!domain &&
        (!v0_indent(stream, depth + 1) ||
         !c17_map_local(stream, f->context, loan->ref_symbol,
                        copy_call_local(plan, loan->ref_symbol)) ||
         (loan->access == NL_ACCESS_READ && fputs("const ", stream) < 0) ||
         !copy_call_emit_type(stream, f->context, target) ||
         fprintf(stream, " *const nl_local_%zu = ",
                 copy_call_local(plan, loan->ref_symbol)) < 0 ||
         (loan->from_ptr
              ? fputs("(const ", stream) < 0 ||
                    !copy_call_emit_type(stream, f->context, target) ||
                    fputs(" *)", stream) < 0
              : fputs("&", stream) < 0) ||
         fprintf(stream, "nl_local_%zu", copy_call_local(plan, loan->source)) <
             0 ||
         (node->field.present &&
          fprintf(stream, ".f%zu", node->field.index) < 0) ||
         fputs(";\n", stream) < 0 || !v0_indent(stream, depth + 1) ||
         fprintf(stream, "(void)nl_local_%zu;\n",
                 copy_call_local(plan, loan->ref_symbol)) < 0))
        return false;
    if (!copy_call_emit_block(stream, f, body, depth + 1, plan))
        return false;
    if (result &&
        (!v0_indent(stream, depth + 1) ||
         fprintf(stream, "nl_loan_result_%zu = ", id) < 0 ||
         !copy_call_emit_value(stream, f, body->tail, depth + 1, plan) ||
         fputs(";\n", stream) < 0))
        return false;
    return v0_indent(stream, depth) && fputs("}\n", stream) >= 0;
}

static bool copy_call_emit_operation(FILE *stream, const NLCheckedFragment *f,
                                     NLCheckedNodeId id, size_t depth,
                                     const CopyCallPlan *plan)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedKind kind = node->kind;
    if (kind == NL_CHECKED_TRY_ALLOCATE_ONE && node->symbol)
        return copy_call_emit_trial(stream, f->context, node, id, depth);
    if (kind == NL_CHECKED_NUMERIC_CONVERSION ||
        kind == NL_CHECKED_ADDRESS_DATA_CONVERSION)
        return copy_call_emit_expression(stream, f, node->first_argument, depth,
                                         plan);
    if (kind == NL_CHECKED_ASSERT)
        return plan->assume_contracts ||
               (copy_call_emit_expression(stream, f, node->initializer, depth,
                                          plan) &&
                v0_indent(stream, depth) && fputs("if (!(", stream) >= 0 &&
                copy_call_emit_value(stream, f, node->initializer, depth,
                                     plan) &&
                fputs(")) {\n", stream) >= 0 && v0_indent(stream, depth + 1) &&
                fputs("fputs(\"NewLang: assertion failed\\n\", stderr);\n",
                      stream) >= 0 &&
                v0_indent(stream, depth + 1) &&
                fputs("abort();\n", stream) >= 0 && v0_indent(stream, depth) &&
                fputs("}\n", stream) >= 0);
    if (kind == NL_CHECKED_BLOCK)
        return copy_call_emit_nested_block(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_LOOP)
        return copy_call_emit_scalar_loop(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_REGISTERED_CALL)
        return copy_call_emit_invocation(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_AGGREGATE)
        return copy_call_emit_product(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_FIXED_ARRAY_CONSTRUCTOR)
        return copy_call_emit_array(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_ARRAY_SPAN || kind == NL_CHECKED_SUBSPAN ||
        kind == NL_CHECKED_SPAN_ELEMENT || kind == NL_CHECKED_SPAN_LENGTH)
        return copy_call_emit_span(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_COPY_ELEMENTS)
        return copy_call_emit_copy_elements(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_STORAGE_LEN ||
        kind == NL_CHECKED_STORAGE_READ_BYTE ||
        kind == NL_CHECKED_STORAGE_WRITE_BYTE ||
        kind == NL_CHECKED_COPY_RAW_BYTES)
        return copy_call_emit_raw_bytes(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_TRY_HEAP_ARRAY || kind == NL_CHECKED_RELEASE_HEAP)
        return copy_call_emit_heap(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_LOAN_HEADER)
        return copy_call_emit_loan(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_FIELD_REF)
        return copy_call_emit_expression(stream, f, node->first_argument, depth,
                                         plan) &&
               v0_indent(stream, depth) &&
               copy_call_emit_declaration(stream, f->context, node->type,
                                          false) &&
               fprintf(stream, " nl_field_ref_%zu = &(", id) >= 0 &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan) &&
               fprintf(stream, "->f%zu);\n", node->field.index) >= 0;
    if (kind == NL_CHECKED_DOMAIN_CREATE ||
        kind == NL_CHECKED_DOMAIN_FINALIZE || kind == NL_CHECKED_INTO_SLOT ||
        kind == NL_CHECKED_ERASE_SLOT || kind == NL_CHECKED_INITIALIZE ||
        kind == NL_CHECKED_DESTROY || kind == NL_CHECKED_REF_FROM_PTR ||
        kind == NL_CHECKED_DEALLOCATE)
        return copy_call_emit_grant_operation(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_LINK_READ)
        return copy_call_emit_expression(stream, f, node->first_argument, depth,
                                         plan) &&
               v0_indent(stream, depth) && fputs("const ", stream) >= 0 &&
               copy_call_emit_type(stream, f->context, node->type) &&
               fprintf(stream, " nl_read_%zu = *", id) >= 0 &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan) &&
               fputs(";\n", stream) >= 0 &&
               /* A unit result has no later use in the generated C. */
               (node->type != plan->unit ||
                (v0_indent(stream, depth) &&
                 fprintf(stream, "(void)nl_read_%zu;\n", id) >= 0));
    if (kind == NL_CHECKED_PTR_FROM_REF || kind == NL_CHECKED_ADDR_FROM_PTR)
        return copy_call_emit_expression(stream, f, node->first_argument, depth,
                                         plan);
    if (kind == NL_CHECKED_REPLACE || kind == NL_CHECKED_STORE)
        return copy_call_emit_change(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_IF)
        return copy_call_emit_selection(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_SUM_CONSTRUCTOR)
        return copy_call_emit_sum(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_MATCH)
        return nl_checked_node_view(f, node->initializer)->kind ==
                       NL_CHECKED_TRY_ALLOCATE_ONE
                   ? copy_call_emit_grant_match(stream, f, id, depth, plan)
                   : copy_call_emit_match(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_INTEGER_BINARY)
        return copy_call_emit_integer_binary(stream, f, id, depth, plan);
    if (kind == NL_CHECKED_BOOL_NEGATION)
        return copy_call_emit_expression(stream, f, node->first_argument, depth,
                                         plan) &&
               v0_indent(stream, depth) &&
               fprintf(stream, "const _Bool nl_binary_%zu = !", id) >= 0 &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan) &&
               fputs(";\n", stream) >= 0;
    if (kind == NL_CHECKED_INTEGER_NEGATION)
        return copy_call_emit_expression(stream, f, node->first_argument, depth,
                                         plan) &&
               v0_indent(stream, depth) && fputs("const ", stream) >= 0 &&
               copy_call_emit_type(stream, f->context, node->type) &&
               fprintf(stream, " nl_binary_%zu = (", id) >= 0 &&
               copy_call_emit_type(stream, f->context, node->type) &&
               fputs(")(UINTMAX_C(0) - (uintmax_t)", stream) >= 0 &&
               copy_call_emit_value(stream, f, node->first_argument, depth,
                                    plan) &&
               fputs(");\n", stream) >= 0;
    if (nl_if_field_scalar_operation(kind) ||
        copy_call_address_comparison(kind) ||
        copy_call_coordinate_comparison(kind) || nl_coordinate_operation(kind))
        return copy_call_emit_binary(stream, f, id, depth, plan);
    return true;
}

static bool copy_call_emit_expression(FILE *stream, const NLCheckedFragment *f,
                                      NLCheckedNodeId id, size_t depth,
                                      const CopyCallPlan *plan)
{
    const long from = c17_map_at(stream);
    return copy_call_emit_operation(stream, f, id, depth, plan) &&
           c17_map_range(stream, from, nl_checked_node_view(f, id)->span);
}

#include "c17_foreign_internal.h"

static bool copy_call_emit_function(FILE *stream, const CopyCallFunction *fn,
                                    const CopyCallPlan *plan, bool definition)
{
    if (plan->local_names)
        *plan->local_names = (CopyCallLocalNames){0};
    const NLCheckedFragment *f = fn->body;
    const NLFunctionEntry *decl = copy_call_declaration(fn);
    const long from = c17_map_at(stream);
    if (definition && !c17_map_function(decl, fn->id, fn->instance))
        return false;
    if (fputs("static ", stream) < 0 ||
        (decl->result == plan->unit
             ? fputs("void", stream) < 0
             : !copy_call_emit_declaration(stream, f->context, decl->result,
                                           true)) ||
        fputc(' ', stream) == EOF ||
        !copy_call_emit_name(stream, fn->id, fn->instance) ||
        fputc('(', stream) == EOF ||
        (decl->enters_cycle ? fprintf(stream, "const uintptr_t nl_stack%s",
                                      decl->count ? ", " : "") < 0
                            : !decl->count && fputs("void", stream) < 0))
        return false;
    for (size_t i = 0; i < decl->count; ++i)
        if ((i && fputs(", ", stream) < 0) ||
            (definition &&
             !c17_map_name(stream, decl->body->parameter_names[i],
                           copy_call_local(plan, fn->first_formal + i))) ||
            !copy_call_emit_declaration(
                stream, f->context, decl->parameters[i],
                copy_call_written(f, fn->first_formal + i)) ||
            fprintf(stream, " nl_local_%zu",
                    copy_call_local(plan, fn->first_formal + i)) < 0)
            return false;
    if (!definition)
        return fputs(");\n", stream) >= 0;
    if (fputs(")\n{\n", stream) < 0)
        return false;
    for (size_t i = 0; i < decl->count; ++i)
        if (fprintf(stream, "    (void)nl_local_%zu;\n",
                    copy_call_local(plan, fn->first_formal + i)) < 0)
            return false;
    if (decl->enters_cycle && !decl->summary &&
        fputs("    (void)nl_stack;\n", stream) < 0)
        return false;
    if (decl->summary &&
        fputs("    if ((uintptr_t)__builtin_frame_address(0) < nl_stack)\n"
              "        nl_recursion_limit();\n",
              stream) < 0)
        return false;
    if (decl->body->foreign)
        return copy_call_emit_foreign(stream, f->context, fn, decl, plan);
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    if (!copy_call_emit_block(stream, f, root, 1, plan))
        return false;
    if (!root->terminates &&
        !copy_call_emit_return(stream, f, root->tail, 1, plan))
        return false;
    return fputs("}\n\n", stream) >= 0 &&
           c17_map_range(stream, from, f->nodes[f->root - 1].span);
}

static bool copy_call_emit_sum_carrier(FILE *stream, const NLSemanticContext *c,
                                       NLTypeId id)
{
    const NLTypeEntry *sum = &c->types[id - 1];
    const size_t count = sum->view.variant_count;
    NLSumLayout layout;
    if (!nl_ordinary_sum_layout(c, sum->variant_types, count, &layout) ||
        fputs("typedef struct { uint8_t tag;", stream) < 0 ||
        (layout.payload_offset && fputs(" union {", stream) < 0))
        return false;
    for (size_t v = 0; v < count; ++v)
        if (sum->variant_types[v] &&
            (fputc(' ', stream) == EOF ||
             !copy_call_emit_type(stream, c, sum->variant_types[v]) ||
             fputc(' ', stream) == EOF ||
             !copy_call_emit_variant_field(stream, sum, v) ||
             fputc(';', stream) == EOF))
            return false;
    if ((layout.payload_offset && fputs(" };", stream) < 0) ||
        fprintf(stream,
                " } nl_type_%zu;\n"
                "_Static_assert(sizeof(nl_type_%zu) == %zu && "
                "_Alignof(nl_type_%zu) == %zu && "
                "offsetof(nl_type_%zu, tag) == 0, "
                "\"NewLang closed sum target layout\");\n",
                id, id, layout.size, id, layout.alignment, id) < 0)
        return false;
    for (size_t v = 0; v < count; ++v) {
        const NLTypeId payload = sum->variant_types[v];
        NLNominalLayout member;
        if (!payload)
            continue;
        if (!nl_ordinary_sum_payload_layout(c, payload, &member) ||
            fprintf(stream, "_Static_assert(offsetof(nl_type_%zu, ", id) < 0 ||
            !copy_call_emit_variant_field(stream, sum, v) ||
            fprintf(stream, ") == %zu && sizeof(", layout.payload_offset) < 0 ||
            !copy_call_emit_type(stream, c, payload) ||
            fprintf(stream, ") == %zu && _Alignof(", member.size) < 0 ||
            !copy_call_emit_type(stream, c, payload) ||
            fprintf(stream, ") == %zu, \"NewLang payload target layout\");\n",
                    member.alignment) < 0)
            return false;
    }
    return true;
}

static bool copy_call_emit_array_carrier(FILE *stream,
                                         const NLSemanticContext *c,
                                         NLTypeId id)
{
    const NLSemanticTypeView t = c->types[id - 1].view;
    if (fputs("typedef struct { ", stream) < 0)
        return false;
    if (t.element_count) {
        if (!copy_call_emit_type(stream, c, t.target) ||
            fprintf(stream, " elements[%zu]; ", t.element_count) < 0)
            return false;
    } else if (fputs("unsigned char empty; ", stream) < 0)
        return false;
    if (fprintf(stream,
                "} nl_type_%zu;\n"
                "_Static_assert(sizeof(nl_type_%zu) == %zu && "
                "_Alignof(nl_type_%zu) == %zu, "
                "\"NewLang Array target layout\");\n",
                id, id, t.size, id, t.alignment) < 0)
        return false;
    return true;
}

/* Every span of one element type shares these two types. A span type can
 * belong to the world of one arm or loop, but the Array type that it was lent
 * from belongs to every world. */
static bool copy_call_emit_span_carrier(FILE *stream,
                                        const NLSemanticContext *c,
                                        NLTypeId element)
{
    bool lent = false;
    for (NLTypeId i = element + 1; i <= c->type_count && !lent; ++i)
        lent = c->types[i - 1].view.target == element &&
               (nl_fixed_array_type(c, i) ||
                c->types[i - 1].view.kind == NL_TYPE_SPAN);
    if (!lent)
        return true;
    const NLAccessSyntax modes[] = {NL_ACCESS_READ, NL_ACCESS_WRITE};
    for (size_t i = 0; i < sizeof(modes) / sizeof(*modes); ++i) {
        if (fputs("typedef struct { ", stream) < 0 ||
            (modes[i] == NL_ACCESS_READ && fputs("const ", stream) < 0) ||
            !copy_call_emit_type(stream, c, element) ||
            fputs(" *data; size_t length; } ", stream) < 0 ||
            !copy_call_emit_span_type(stream, element, modes[i]) ||
            fputs(";\n", stream) < 0)
            return false;
    }
    return true;
}

/* A link can name a product before that product's own members exist, so type
 * IDs alone do not order the definitions. */
static bool copy_call_emit_product_carrier(FILE *stream,
                                           const NLSemanticContext *c,
                                           NLTypeId id, bool *emitted)
{
    if (emitted[id - 1] || !copy_call_value_product(c, id))
        return true;
    emitted[id - 1] = true;
    const NLTypeEntry *t = &c->types[id - 1];
    if (t->foreign)
        return fprintf(stream, "typedef struct nl_type_%zu nl_type_%zu;\n", id,
                       id) >= 0;
    for (size_t i = 0; i < t->view.field_count; ++i)
        if (!copy_call_emit_product_carrier(stream, c, t->field_types[i],
                                            emitted))
            return false;
    NLNominalLayout layout;
    return copy_call_layout(c, id, &layout) &&
           emit_nominal_carrier(stream, c, id, t->field_types,
                                t->view.field_count, &layout);
}

/* Functions that can enter each other again get the end of the stack that they
 * may use (section 29), and look at it before their body begins. No number of
 * calls serves both small frames and large ones. Only main and an entry from C
 * set it, so each thread has its own, and the functions that lead to a cycle
 * pass it on: several cycles in one chain of calls share it.
 * The frame address is of the real stack, also where ASan keeps locals in
 * another place. The stack has to hold this size, one more frame and the calls
 * that leave the cycle. */
static bool copy_call_emit_stack(FILE *stream, bool recurses)
{
    /* On a stack that grows up, no call would ever stop. */
    return fputs("#if !(defined(__GNUC__) || defined(__clang__)) || "
                 "!(defined(__x86_64__) || defined(__i386__) || "
                 "defined(__aarch64__) || defined(__arm__) || "
                 "defined(__riscv) || defined(__powerpc__) || "
                 "defined(__s390x__) || defined(__loongarch__))\n"
                 "#error \"NewLang recursion needs GCC or Clang, and a "
                 "processor whose stack is known to grow down\"\n"
                 "#endif\n"
                 "#ifndef NEWLANG_RECURSION_STACK\n"
                 "#define NEWLANG_RECURSION_STACK 1048576\n"
                 "#endif\n"
                 "_Static_assert((NEWLANG_RECURSION_STACK) > 0, "
                 "\"NEWLANG_RECURSION_STACK is a number of bytes\");\n"
                 "static inline uintptr_t nl_stack_end(void)\n"
                 "{\n"
                 "    return (uintptr_t)__builtin_frame_address(0) - "
                 "(NEWLANG_RECURSION_STACK);\n"
                 "}\n",
                 stream) >= 0 &&
           (!recurses ||
            fputs("static _Noreturn void nl_recursion_limit(void)\n"
                  "{\n"
                  "    fputs(\"NewLang: recursion limit reached; "
                  "NEWLANG_RECURSION_STACK sets it in bytes\\n\", stderr);\n"
                  "    abort();\n"
                  "}\n",
                  stream) >= 0);
}

static bool copy_call_emit_position(FILE *stream, const NLSource *source,
                                    size_t byte)
{
    size_t line, column;
    return nl_source_position(source, byte, &line, &column) &&
           fprintf(stream, "%zu:%zu", line, column) >= 0;
}

/* What the compiler has not proved, for whoever reviews the program. */
static bool copy_call_emit_promises(FILE *stream, const CopyCallPlan *plan)
{
    const NLPromises none = {0};
    const NLPromises *const all = plan->promises ? plan->promises : &none;
    for (size_t i = 0; i < all->count; ++i) {
        const NLPromise *const p = &all->items[i];
        if (fputs("/* unchecked ", stream) < 0 ||
            !copy_call_emit_position(stream, plan->source, p->promise) ||
            fputs(p->called ? ": the call at "
                            : ": the author vouches for the "
                              "target",
                  stream) < 0 ||
            (p->called &&
             (!copy_call_emit_position(stream, plan->source, p->call) ||
              fputs(" relies on it", stream) < 0)) ||
            fputs(" */\n", stream) < 0)
            return false;
    }
    return true;
}

static bool copy_call_emit(FILE *stream, const CopyCallPlan *plan,
                           size_t entry_function)
{
    const NLNominalUsizeTarget native = nl_native_usize_target();
    const bool runtime_assert = plan->uses_assertion && !plan->assume_contracts;
    if (!c17_map_types(plan->functions[plan->count - 1].body->context) ||
        fputs(NL_C17_GCC_VERSION_GUARD, stream) < 0 ||
        !copy_call_emit_promises(stream, plan) ||
        fputs("#include <stdint.h>\n\n" NL_C17_U8_TARGET_GUARD, stream) < 0 ||
        ((runtime_assert || plan->calls_foreign || plan->recurses) &&
         fputs("#include <stdio.h>\n", stream) < 0) ||
        ((runtime_assert || plan->calls_foreign || plan->uses_division_trap ||
          plan->uses_sum || plan->uses_grants || plan->uses_heap ||
          plan->recurses) &&
         fputs("#include <stdlib.h>\n", stream) < 0) ||
        ((plan->copies_elements || plan->copies_raw_bytes) &&
         fputs("#include <string.h>\n", stream) < 0) ||
        (plan->uses_usize &&
         !emit_usize_target(stream, &native,
                            plan->uses_product || plan->uses_sum ||
                                plan->uses_array || plan->uses_heap)) ||
        (plan->u16 &&
         fprintf(stream,
                 "_Static_assert(UINT16_MAX == 65535 && "
                 "sizeof(uint16_t) == %zu && _Alignof(uint16_t) == %zu, "
                 "\"NewLang requires the checked u16 target layout\");\n",
                 sizeof(uint16_t), _Alignof(uint16_t)) < 0))
        return false;
    if ((plan->uses_product || plan->uses_array || plan->uses_grants ||
         plan->uses_heap || plan->calls_foreign ||
         (plan->uses_sum && !plan->uses_usize)) &&
        fputs("#include <stddef.h>\n", stream) < 0)
        return false;
    /* The proofs use it as the largest length of a range. */
    if ((plan->uses_array || plan->uses_heap) &&
        fprintf(stream,
                "_Static_assert(PTRDIFF_MAX == INTMAX_C(%td), "
                "\"NewLang range size mismatch\");\n",
                PTRDIFF_MAX) < 0)
        return false;
    /* OneBacking is private to the checked success arm. Handles, pointers and
     * links carry the address value. Copying one after its storage ended reads
     * no expired C pointer; only a checked access converts it back. */
    if (plan->uses_grants &&
        fputs("typedef struct { uintptr_t f0, f1; } nl_grant_bundle;\n"
              "/* Preserve actual allocator outcomes through host "
              "optimization. */\n"
              "static void *(*volatile nl_allocate_one)(size_t) = malloc;\n",
              stream) < 0)
        return false;
    /* Every heap array has this carrier. An empty one holds no allocation, so
     * its address says nothing about a failure. One comparison refuses both an
     * empty and a too large request; with two, GCC 14 loses the relation of an
     * index to the length in a later loop. */
    if (plan->uses_heap &&
        fputs("typedef struct { void *data; size_t length; } nl_heap_array;\n",
              stream) < 0)
        return false;
    if (plan->tries_heap &&
        fputs("static void *(*volatile nl_allocate_zeroed)(size_t, size_t) = "
              "calloc;\n"
              "static inline _Bool nl_try_heap_array(nl_heap_array *array, "
              "size_t length, size_t size)\n"
              "{\n"
              "    array->data = NULL;\n"
              "    array->length = length;\n"
              "    if (length - 1 < PTRDIFF_MAX / size)\n"
              "        array->data = nl_allocate_zeroed(length, size);\n"
              "    return !length || array->data;\n"
              "}\n",
              stream) < 0)
        return false;
    if (plan->releases_heap &&
        fputs("static void (*volatile nl_release_zeroed)(void *) = free;\n"
              "static inline void nl_release_heap(nl_heap_array array)\n"
              "{\n"
              "    if (array.length)\n"
              "        nl_release_zeroed(array.data);\n"
              "}\n",
              stream) < 0)
        return false;
    if (plan->uses_product) {
        const NLSemanticContext *c =
            plan->functions[plan->count - 1].body->context;
        if (plan->uses_bool_layout &&
            fprintf(
                stream,
                "_Static_assert(sizeof(_Bool) == %zu && "
                "_Alignof(_Bool) == %zu, \"NewLang bool target layout\");\n",
                sizeof(bool), _Alignof(bool)) < 0)
            return false;
        bool emitted[NL_SEMANTIC_MAX_ENTRIES] = {false};
        for (NLTypeId i = 1; i <= c->type_count; ++i)
            if (nl_link_type(c, i) && !copy_call_emit_sum_carrier(stream, c, i))
                return false;
        for (NLTypeId i = 1; i <= c->type_count; ++i)
            if (!copy_call_emit_product_carrier(stream, c, i, emitted))
                return false;
    }
    if (plan->uses_sum) {
        const NLSemanticContext *c =
            plan->functions[plan->count - 1].body->context;
        for (size_t i = 0; i < plan->sum_count; ++i)
            if (!(plan->uses_product && nl_link_type(c, plan->sum_types[i])) &&
                !nl_span_option_type(c, plan->sum_types[i]) &&
                !copy_call_emit_sum_carrier(stream, c, plan->sum_types[i]))
                return false;
    }
    if (plan->uses_array) {
        const NLSemanticContext *c =
            plan->functions[plan->count - 1].body->context;
        for (NLTypeId i = 1; i <= c->type_count; ++i)
            if (nl_fixed_array_type(c, i) &&
                !c->types[i - 1].view.unknown_extent &&
                !copy_call_emit_array_carrier(stream, c, i))
                return false;
        for (NLTypeId i = 1; i <= c->type_count; ++i)
            if (!copy_call_emit_span_carrier(stream, c, i))
                return false;
        for (size_t i = 0; i < plan->sum_count; ++i)
            if (nl_span_option_type(c, plan->sum_types[i]) &&
                !copy_call_emit_sum_carrier(stream, c, plan->sum_types[i]))
                return false;
    }
    if (plan->calls_foreign && !foreign_emit_checks(stream))
        return false;
    bool limited = false, main_limited = false;
    for (size_t i = 0; i < plan->count; ++i) {
        const bool enters =
            copy_call_declaration(&plan->functions[i])->enters_cycle;
        limited |= enters;
        main_limited |= enters && plan->functions[i].id == entry_function;
    }
    if (limited && !copy_call_emit_stack(stream, plan->recurses))
        return false;
    for (size_t i = 0; i < plan->count; ++i) {
        const CopyCallFunction *const fn = &plan->functions[i];
        if (copy_call_declaration(fn)->body->foreign &&
            (!plan->library ||
             !foreign_emit_wrapper(stream, fn->body->context,
                                   copy_call_declaration(fn), plan->library) ||
             fputs(";\n", stream) < 0))
            return false;
    }
    for (size_t i = 0; i < plan->count; ++i)
        if (!copy_call_emit_function(stream, &plan->functions[i], plan, false))
            return false;
    if (fputc('\n', stream) == EOF)
        return false;
    for (size_t i = 0; i < plan->count; ++i)
        if (!copy_call_emit_function(stream, &plan->functions[i], plan, true))
            return false;
    return !entry_function ||
           fprintf(stream,
                   "int main(void)\n{\n    nl_fn_%zu(%s);\n    return 0;\n}\n",
                   entry_function, main_limited ? "nl_stack_end()" : "") >= 0;
}

typedef enum {
    COPY_CALL_INVALID,
    COPY_CALL_RESOURCE,
    COPY_CALL_UNSUPPORTED,
    COPY_CALL_READY
} CopyCallAdmission;

/* A carrier that holds a heap array names its definition, even when no
 * emitted function allocates or releases one. */
static void copy_call_hold(CopyCallPlan *plan, const NLSemanticContext *c,
                           NLTypeId member)
{
    const bool heap = nl_heap_array_type(c, member);
    plan->uses_heap |= heap;
    plan->uses_usize |= heap || member == plan->usize;
}

/* Nominal IDs precede payload resolution. Emit complete payload definitions
 * before their parents, irrespective of source order. */
static bool copy_call_collect_sum(CopyCallPlan *plan,
                                  const NLSemanticContext *c, NLTypeId type,
                                  unsigned char *state, size_t depth)
{
    if (state[type - 1] == 2)
        return true;
    if (state[type - 1] == 1 || depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    const NLTypeEntry *sum = &c->types[type - 1];
    NLSumLayout layout;
    if (!nl_ordinary_sum_layout(c, sum->variant_types, sum->view.variant_count,
                                &layout) ||
        layout.size != sum->view.size ||
        layout.alignment != sum->view.alignment)
        return false;
    state[type - 1] = 1;
    for (size_t v = 0; v < sum->view.variant_count; ++v) {
        const NLTypeId payload = sum->variant_types[v];
        if (payload)
            copy_call_hold(plan, c, payload);
        plan->uses_product |= copy_call_value_product(c, payload);
        if (nl_ordinary_copy_sum_type(c, payload) &&
            !copy_call_collect_sum(plan, c, payload, state, depth + 1))
            return false;
    }
    state[type - 1] = 2;
    plan->sum_types[plan->sum_count++] = type;
    return true;
}

/* Adds the functions that one entry reaches: main, or one that C calls. */
static CopyCallAdmission copy_call_enter(CopyCallPlan *plan,
                                         const NLCheckedFragment *entry,
                                         NLEntryEvidence evidence,
                                         bool ordinary_control, bool external)
{
    const NLSemanticContext *c = nl_checked_context(entry);
    if (evidence == NL_ENTRY_EVIDENCE_INVALID ||
        (ordinary_control && evidence != NL_ENTRY_EVIDENCE_WORLD))
        return COPY_CALL_INVALID;
    if (!copy_call_context(c) ||
        (nl_h_origin_has_sites(entry) && !nl_h_origin_copy_sites(entry)))
        return COPY_CALL_UNSUPPORTED;
    plan->entry = entry;
    plan->promises = c->promises;
    plan->unit = nl_semantic_unit_type(c);
    plan->u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    plan->u16 = nl_semantic_core_type(c, NL_TYPE_U16);
    plan->byte = nl_semantic_core_type(c, NL_TYPE_BYTE);
    plan->usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    plan->boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    plan->address = nl_semantic_core_type(c, NL_TYPE_ADDR);
    NLSemanticTypeView u16;
    if (plan->u16 &&
        (!nl_semantic_type_view(c, plan->u16, &u16) || !u16.layout_known ||
         u16.size != sizeof(uint16_t) || u16.alignment != _Alignof(uint16_t)))
        return COPY_CALL_INVALID;
    const NLCheckedNodeId id = nl_checked_root(entry);
    const NLCheckedNodeView *root = nl_checked_node_view(entry, id);
    CopyCallFrame frame = {.fragment = entry, .external = external};
    if (!root || root->kind != NL_CHECKED_REGISTERED_CALL || !root->function ||
        (!external && (root->type != plan->unit || root->argument_count ||
                       !predicate_name(entry, root->name, "main"))) ||
        entry->body_count != 1)
        return COPY_CALL_UNSUPPORTED;
    if (external) {
        for (NLCheckedNodeId arg = root->first_argument; arg;) {
            const NLCheckedNodeView *node = nl_checked_node_view(entry, arg);
            copy_call_remember(plan, node->symbol);
            arg = node->next_argument;
        }
    } else {
        plan->entry_function = root->function;
    }
    plan->world_sealed = evidence == NL_ENTRY_EVIDENCE_WORLD;
    nl_h_custody_hold(entry);
    const bool planned = copy_call_expression(plan, &frame, id, 0);
    nl_h_custody_release(entry);
    plan->visible_count = 0;
    for (size_t i = 0; i < plan->count; ++i) {
        const CopyCallFunction *fn = &plan->functions[i];
        if (fn->instance && plan->needs_shared_body[fn->id - 1])
            return COPY_CALL_UNSUPPORTED;
        if (!fn->instance)
            plan->awaited[fn->id - 1] = false;
    }
    for (size_t i = 0; planned && i < c->function_count; ++i)
        if (plan->awaited[i])
            return COPY_CALL_INVALID;
    if (!planned)
        return plan->range_oom ? COPY_CALL_RESOURCE : COPY_CALL_UNSUPPORTED;
    return COPY_CALL_READY;
}

/* Marks each function that the bodies of a marked one name in a call. */
static void export_mark_reached(const NLSemanticContext *c, bool *reached)
{
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < c->function_count; ++i) {
            const NLFunctionBody *const body = c->functions[i].body;
            if (!reached[i] || !body || body->foreign)
                continue;
            for (const NLSyntaxNode *n = body->syntax->nodes; n;
                 n = n->owned_next)
                for (size_t j = 0; j < c->function_count; ++j)
                    if (n->view.kind == NL_SYNTAX_EXPR_CALL && !reached[j] &&
                        nl_source_word(body->source, n->view.data.call.callee,
                                       c->functions[j].name))
                        more = reached[j] = true;
        }
    }
}

/* A call in the text of a function that the C has. */
typedef struct {
    size_t caller, callee, byte;
} CopyCallSite;

static int copy_call_promise_order(const void *left, const void *right)
{
    const NLPromise *const a = left, *const b = right;
    if (a->promise != b->promise)
        return a->promise < b->promise ? -1 : 1;
    if (a->called != b->called)
        return a->called ? 1 : -1;
    return (a->call > b->call) - (a->call < b->call);
}

/* Adds what relies on a promise only through a call that did not walk the body
 * of its function: every call of that function, and so on. The text says which
 * these are, so they do not depend on what a call went by, nor on the way that
 * the entries are checked. Then the promises are put in the order of the text,
 * each once, without those of functions that the C does not have. */
static bool copy_call_complete_promises(const CopyCallPlan *plan,
                                        const NLSemanticContext *c)
{
    NLPromises *const all = plan->promises;
    if (!all || !all->count)
        return !all || !all->failed;
    const size_t functions = c->function_count, noted = all->count;
    bool *const reached = calloc(functions, sizeof(*reached));
    bool *const relies = calloc(functions, sizeof(*relies));
    CopyCallSite *sites = NULL;
    size_t count = 0;
    bool ok = reached && relies;
    for (size_t i = 0; ok && i < plan->count; ++i)
        reached[plan->functions[i].id - 1] = true;
    if (ok)
        export_mark_reached(c, reached);
    for (int counted = 0; ok && counted < 2; ++counted) {
        if (counted && !(sites = calloc(count + 1, sizeof(*sites))))
            ok = false;
        count = 0;
        for (size_t i = 0; ok && i < functions; ++i) {
            const NLFunctionBody *const body = c->functions[i].body;
            if (!reached[i] || !body || body->foreign)
                continue;
            for (const NLSyntaxNode *n = body->syntax->nodes; n;
                 n = n->owned_next)
                for (size_t j = 0;
                     n->view.kind == NL_SYNTAX_EXPR_CALL && j < functions; ++j)
                    if (nl_source_word(body->source, n->view.data.call.callee,
                                       c->functions[j].name)) {
                        if (counted)
                            sites[count] = (CopyCallSite){
                                i, j, body->start + n->view.span.start_byte};
                        ++count;
                    }
        }
    }
    for (size_t i = 0; ok && i < noted; ++i) {
        const size_t promise = all->items[i].promise;
        size_t first = 0;
        while (all->items[first].promise != promise)
            ++first;
        if (first != i)
            continue;
        memset(relies, 0, functions * sizeof(*relies));
        for (size_t j = i; j < noted; ++j)
            if (all->items[j].promise == promise)
                relies[all->items[j].function - 1] = true;
        for (bool more = true; more;) {
            more = false;
            for (size_t j = 0; j < count; ++j)
                if (relies[sites[j].callee] && !relies[sites[j].caller])
                    more = relies[sites[j].caller] = true;
        }
        for (size_t j = 0; j < count; ++j)
            if (relies[sites[j].callee])
                nl_promises_note(all,
                                 (NLPromise){.promise = promise,
                                             .called = true,
                                             .call = sites[j].byte,
                                             .function = sites[j].caller + 1});
    }
    ok = ok && !all->failed;
    if (ok) {
        size_t kept = 0;
        for (size_t i = 0; i < all->count; ++i)
            if (reached[all->items[i].function - 1])
                all->items[kept++] = all->items[i];
        qsort(all->items, kept, sizeof(*all->items), copy_call_promise_order);
        all->count = 0;
        for (size_t i = 0; i < kept; ++i)
            if (!i || copy_call_promise_order(&all->items[i],
                                              &all->items[all->count - 1]))
                all->items[all->count++] = all->items[i];
    }
    free(reached);
    free(relies);
    free(sites);
    return ok;
}

/* Collects the carriers of the functions that the plan holds. */
static CopyCallAdmission copy_call_complete(CopyCallPlan *plan,
                                            const NLSemanticContext *c)
{
    if (!copy_call_complete_promises(plan, c))
        return COPY_CALL_RESOURCE;
    for (size_t i = 0; i < plan->count; ++i) {
        const NLFunctionEntry *const declaration =
            copy_call_declaration(&plan->functions[i]);
        for (size_t j = 0; j < declaration->count; ++j)
            copy_call_name_type(plan, c, declaration->parameters[j]);
        copy_call_name_type(plan, c, declaration->result);
    }
    if (plan->uses_sum)
        for (NLTypeId i = 1; i <= c->type_count; ++i)
            plan->uses_array |= nl_span_option_type(c, i);
    if (plan->uses_array) {
        for (NLTypeId i = 1; i <= c->type_count; ++i) {
            if (!nl_fixed_array_type(c, i) &&
                c->types[i - 1].view.kind != NL_TYPE_SPAN)
                continue;
            const NLTypeId element = c->types[i - 1].view.target;
            plan->uses_sum |= nl_ordinary_copy_sum_type(c, element);
            plan->uses_product |= nl_ordinary_copy_product_type(c, element);
            plan->uses_usize |= element == plan->usize;
        }
    }
    if (plan->uses_sum) {
        unsigned char state[NL_SEMANTIC_MAX_ENTRIES] = {0};
        if (!plan->world_sealed || c->type_count > NL_SEMANTIC_MAX_ENTRIES)
            return COPY_CALL_INVALID;
        for (NLTypeId i = 1; i <= c->type_count; ++i)
            if (nl_ordinary_sum_type(c, i) &&
                !copy_call_collect_sum(plan, c, i, state, 0))
                return COPY_CALL_INVALID;
    }
    if (!plan->uses_product)
        return COPY_CALL_READY;
    if (!plan->world_sealed)
        return COPY_CALL_UNSUPPORTED;
    for (NLTypeId i = 1; i <= c->type_count; ++i) {
        NLNominalLayout layout;
        if (!copy_call_value_product(c, i))
            continue;
        if (!copy_call_layout(c, i, &layout))
            return COPY_CALL_UNSUPPORTED;
        const NLTypeEntry *t = &c->types[i - 1];
        for (size_t j = 0; j < t->view.field_count; ++j) {
            copy_call_hold(plan, c, t->field_types[j]);
            plan->uses_bool_layout |= t->field_types[j] == plan->boolean;
        }
    }
    return COPY_CALL_READY;
}

static CopyCallAdmission copy_call_prepare(CopyCallPlan *plan,
                                           const NLCheckedFragment *entry,
                                           NLEntryEvidence evidence,
                                           bool ordinary_control)
{
    const CopyCallAdmission admission =
        copy_call_enter(plan, entry, evidence, ordinary_control, false);
    return admission == COPY_CALL_READY
               ? copy_call_complete(plan, nl_checked_context(entry))
               : admission;
}

#endif
