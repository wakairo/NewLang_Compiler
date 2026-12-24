#include "newlang/copy_body.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "semantic_internal.h"
#include "unchecked_ref_internal.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define INVALID NL_CHECK_ANALYSIS_PRECISION_LIMIT
/* Issuance anchors are private, not writable public views or host inputs.
 * The completed graph seal authenticates identity, not lost lifetime state:
 * those facts are captured independently while the original is still live. */
#include "copy_body_internal.h"
#include "copy_old_result_internal.h"
#include "if_field_internal.h"
#include "linear_break_internal.h"
#include "numeric_conversion_internal.h"
#include "pure_u8_internal.h"
static void destroy(NLCheckedFragment *);

/* A retained world address does not freeze its present function table. Check
 * each world's own table and bound before even forming an element pointer. */
static const NLFunctionEntry *function_entry(const NLSemanticContext *c,
                                             size_t function)
{
    return c && c->functions && function && function <= c->function_count
               ? &c->functions[function - 1]
               : NULL;
}

static NLCheckStatus signature_seal(const NLSemanticContext *c,
                                    CopySignatureSet *s)
{
    if (!c || s->entries || c->function_count > NL_SEMANTIC_MAX_ENTRIES ||
        (c->function_count && !c->functions))
        return INVALID;
    s->functions = c->functions;
    s->count = c->function_count;
    if (s->count && !(s->entries = calloc(s->count, sizeof(*s->entries))))
        return NL_CHECK_OUT_OF_MEMORY;
    for (size_t i = 0; i < s->count; ++i) {
        const NLFunctionEntry *f = &c->functions[i];
        if (f->kind == NL_CHECKED_REGISTERED_CALL &&
            (f->count > NL_SEMANTIC_MAX_PARAMETERS ||
             (f->count && !f->parameters)))
            return INVALID;
        s->entries[i] =
            (CopySignatureOrigin){.parameters = f->parameters,
                                  .count = f->count,
                                  .name_length = f->name ? strlen(f->name) : 0,
                                  .name = f->name,
                                  .body = f->body,
                                  .kind = f->kind};
    }
    return NL_CHECK_OK;
}

static bool signature_origin(const NLSemanticContext *c,
                             const CopySignatureSet *s)
{
    if (!c || c->functions != s->functions || c->function_count != s->count ||
        (s->count && (!s->functions || !s->entries)))
        return false;
    for (size_t i = 0; i < s->count; ++i) {
        const NLFunctionEntry *f = &c->functions[i];
        const CopySignatureOrigin *o = &s->entries[i];
        if (f->parameters != o->parameters || f->count != o->count ||
            f->kind != o->kind || f->body != o->body || f->name != o->name ||
            (o->name && o->name[o->name_length]))
            return false;
    }
    return true;
}

void nl_copy_state_destroy(NLCopyCallAnchor *a)
{
    free(a->places);
    free(a->values);
    free(a->scopes);
    free(a->bindings);
}
NLCheckStatus nl_copy_state_anchor(const NLSemanticContext *c,
                                   NLCopyCallAnchor *a)
{
    a->place_count = c->place_count;
    a->value_count = c->value_count;
    a->scope_count = c->scope_count;
    a->binding_count = c->binding_count;
#define SAVE(member, count)                                                    \
    do {                                                                       \
        if (a->count) {                                                        \
            a->member = malloc(a->count * sizeof(*a->member));                 \
            if (!a->member)                                                    \
                return NL_CHECK_OUT_OF_MEMORY;                                 \
            memcpy(a->member, c->member, a->count * sizeof(*a->member));       \
        }                                                                      \
    } while (0)
    SAVE(places, place_count);
    SAVE(values, value_count);
    SAVE(scopes, scope_count);
#undef SAVE
    if (a->binding_count) {
        a->bindings = malloc(a->binding_count * sizeof(*a->bindings));
        if (!a->bindings)
            return NL_CHECK_OUT_OF_MEMORY;
        for (size_t i = 0; i < a->binding_count; ++i)
            a->bindings[i] = c->bindings[i].view;
    }
    return NL_CHECK_OK;
}
bool nl_copy_state_matches(const NLSemanticContext *c,
                           const NLCopyCallAnchor *a)
{
    if (!c || c->place_count != a->place_count ||
        c->value_count != a->value_count || c->scope_count != a->scope_count ||
        c->binding_count != a->binding_count)
        return false;
    if ((a->place_count &&
         memcmp(c->places, a->places, a->place_count * sizeof(*a->places))) ||
        (a->value_count &&
         memcmp(c->values, a->values, a->value_count * sizeof(*a->values))) ||
        (a->scope_count &&
         memcmp(c->scopes, a->scopes, a->scope_count * sizeof(*a->scopes))))
        return false;
    for (size_t i = 0; i < a->binding_count; ++i)
        if (memcmp(&c->bindings[i].view, &a->bindings[i], sizeof(*a->bindings)))
            return false;
    return true;
}
static NLCheckStatus capture_readonly(NLCheckedFragment *f,
                                      const NLCheckedFragment *caller,
                                      NLCheckedNodeId id, NLSymbolId symbol,
                                      const NLSemanticContext *c, bool local,
                                      size_t bindings, size_t places,
                                      size_t scope_floor)
{
    const NLCheckedNodeView *call = nl_checked_node_view(caller, id);
    const NLFunctionEntry *fn = call ? function_entry(c, call->function) : NULL;
    const NLCheckedNodeView *a =
        call ? nl_checked_node_view(caller, call->first_argument) : NULL;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    if (f->copy_body || !fn || !fn->parameters || fn->count != 1 ||
        fn->parameters[0] != u8 || fn->result != u8 ||
        fn->body != f->body_owner || !fn->body || fn->body->count != 1 ||
        !fn->body->parameter_names[0] || !symbol || symbol > c->binding_count ||
        call->argument_count != 1 || !a || a->next_argument ||
        a->result_count != 1 || a->type != u8 ||
        !nl_copy_plain(c, a->results[0].value, u8) ||
        c->bindings[symbol - 1].view.type != u8 ||
        !nl_copy_plain(c, c->bindings[symbol - 1].view.value, u8))
        return INVALID;
    NLCopyBodyProof *p = calloc(1, sizeof(*p));
    if (!p)
        return NL_CHECK_OUT_OF_MEMORY;
    f->copy_body = p;
    f->destroy_copy_body = destroy;
    p->owner = f;
    p->body = f->body_owner;
    p->source = f->source;
    p->caller = caller;
    p->call = id;
    p->readonly_parameter = symbol;
    p->readonly_local = local;
    p->binding_floor = bindings;
    p->place_floor = places;
    p->scope_floor = scope_floor;
    p->readonly_syntax = p->body->syntax;
    p->readonly_argument = call->first_argument;
    p->arguments[0] = *a;
    p->parameter_types[0] = u8;
    p->readonly_plan_name = p->body->parameter_names[0];
    NLCheckStatus status = nl_sem_clone(c, &p->entry);
    if (status == NL_CHECK_OK) {
        p->readonly_storage = *p->entry;
        p->readonly_entry_parameters =
            p->entry->functions[call->function - 1].parameters;
        p->readonly_name = p->entry->bindings[symbol - 1].name;
        status = nl_copy_state_anchor(p->entry, &p->entry_anchor);
        if (status == NL_CHECK_OK && local)
            status = signature_seal(p->entry, &p->entry_signatures);
    }
    return status;
}
NLCheckStatus nl_copy_body_readonly(NLCheckedFragment *f,
                                    const NLCheckedFragment *caller,
                                    NLCheckedNodeId id, NLSymbolId symbol,
                                    const NLSemanticContext *c)
{
    return capture_readonly(f, caller, id, symbol, c, false, 0, 0, 0);
}
NLCheckStatus nl_copy_body_local_entry(NLCheckedFragment *f,
                                       const NLCheckedFragment *caller,
                                       NLCheckedNodeId id, NLSymbolId symbol,
                                       const NLSemanticContext *c,
                                       size_t bindings, size_t places,
                                       size_t scope_floor)
{
    return capture_readonly(f, caller, id, symbol, c, true, bindings, places,
                            scope_floor);
}
static void destroy(NLCheckedFragment *f)
{
    NLCopyBodyProof *p = f->copy_body;
    if (!p)
        return;
    while (p->first) {
        CopyEvent *e = p->first;
        p->first = e->next;
        nl_semantic_destroy(e->before);
        nl_semantic_destroy(e->after);
        free(e->scopes_before);
        free(e->scopes_after);
        free(e->before_signatures.entries);
        free(e->after_signatures.entries);
        free(e);
    }
    nl_semantic_destroy(p->normal_end);
    nl_copy_state_destroy(&p->normal_end_anchor);
    nl_semantic_destroy(p->entry);
    nl_semantic_destroy(p->handoff);
    nl_copy_state_destroy(&p->entry_anchor);
    nl_copy_state_destroy(&p->handoff_anchor);
    nl_copy_state_destroy(&p->local_caller_anchor);
    nl_semantic_destroy(p->pending);
    nl_semantic_destroy(p->exit);
    free(p->exit_scopes);
    free(p->nodes);
    free(p->caller_nodes);
    free(p->entry_signatures.entries);
    free(p->exit_signatures.entries);
    free(p->handoff_signatures.entries);
    free(p->caller_signatures.entries);
    free(p);
}
static NLCheckStatus scopes(const NLSemanticContext *c,
                            NLSemanticScopeView **out, size_t *count)
{
    *count = c->scope_count;
    if (!*count)
        return NL_CHECK_OK;
    *out = malloc(*count * sizeof(**out));
    if (!*out)
        return NL_CHECK_OUT_OF_MEMORY;
    memcpy(*out, c->scopes, *count * sizeof(**out));
    return NL_CHECK_OK;
}
bool nl_copy_trio(const NLSemanticContext *c, NLPlaceId root,
                  NLSemanticPlaceView out[3])
{
    if (!c || !root || root > c->place_count)
        return false;
    const NLSemanticPlaceView r = c->places[root - 1];
    if (!r.live || !r.independent_root || !r.implicit_local ||
        r.parent_aggregate || r.parent_sum || r.governing_domain ||
        r.placement.region || !r.current_fact || !r.current_value ||
        r.current_value > c->value_count || r.fixed_field_count != 2 ||
        !nl_ordinary_copy_product_type(c, r.type))
        return false;
    out[0] = r;
    for (size_t i = 0; i < 2; ++i) {
        const NLPlaceId id = r.fixed_fields[i];
        if (!id || id > c->place_count || id == root ||
            (i && id == r.fixed_fields[0]))
            return false;
        out[i + 1] = c->places[id - 1];
        const NLSemanticPlaceView f = out[i + 1];
        if (!nl_fixed_live(c, id) || f.independent_root ||
            f.parent_aggregate != root ||
            f.parent_incarnation != r.incarnation ||
            f.parent_field_index != i || f.governing_domain || f.parent_sum ||
            f.payload_occurrence || f.placement.region || !f.current_fact ||
            !f.current_value || f.current_value > c->value_count ||
            f.type != nl_semantic_core_type(c, NL_TYPE_U8))
            return false;
    }
    return true;
}
static bool policy_source(const NLCheckedFragment *f)
{
    const NLFunctionBody *fn = f->body_owner;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(fn->syntax));
    if (!root || root->kind != NL_SYNTAX_BLOCK)
        return false;
    const NLSyntaxNode *first = root->data.block.items;
    const NLSyntaxNode *second = nl_syntax_next_argument(first);
    const NLSyntaxView *selected = nl_syntax_node_view(first);
    const NLSyntaxView *old = nl_syntax_node_view(second);
    const NLSyntaxView *tail = nl_syntax_node_view(root->data.block.tail);
    if (!selected || selected->kind != NL_SYNTAX_BINDING || !old ||
        old->kind != NL_SYNTAX_BINDING || nl_syntax_next_argument(second) ||
        !tail || tail->kind != NL_SYNTAX_EXPR_NAME)
        return false;
    const NLSyntaxView *choice =
        nl_syntax_node_view(selected->data.binding.initializer);
    const NLSyntaxView *change =
        nl_syntax_node_view(old->data.binding.initializer);
    if (!choice || !change || change->kind != NL_SYNTAX_EXPR_CALL ||
        change->data.call.argument_count != 2 ||
        !predicate_name(f, change->data.call.callee, "replace"))
        return false;
    const NLSyntaxView *writer =
        nl_syntax_node_view(change->data.call.arguments);
    const NLSyntaxView *mode = nl_syntax_node_view(
        nl_syntax_next_argument(change->data.call.arguments));
    if (!writer || writer->kind != NL_SYNTAX_EXPR_NAME ||
        !predicate_name(f, writer->data.name, fn->parameter_names[0]) ||
        !mode || mode->kind != NL_SYNTAX_EXPR_NAME)
        return false;
    if (choice->kind == NL_SYNTAX_EXPR_CALL) {
        const NLSyntaxView *arg =
            nl_syntax_node_view(choice->data.call.arguments);
        return choice->data.call.argument_count == 1 && arg &&
               arg->kind == NL_SYNTAX_EXPR_NAME &&
               predicate_name(f, arg->data.name, fn->parameter_names[1]);
    }
    if (choice->kind != NL_SYNTAX_IF)
        return false;
    const NLSyntaxView *test =
        nl_syntax_node_view(choice->data.conditional.condition);
    const NLSyntaxView *a =
        nl_syntax_node_view(choice->data.conditional.then_block);
    const NLSyntaxView *b =
        nl_syntax_node_view(choice->data.conditional.else_block);
    if (!test || test->kind != NL_SYNTAX_USIZE_LESS_THAN || !a || !b ||
        a->kind != NL_SYNTAX_BLOCK || b->kind != NL_SYNTAX_BLOCK ||
        a->data.block.items || b->data.block.items)
        return false;
    const NLSyntaxView *left = nl_syntax_node_view(test->data.equality.left);
    const NLSyntaxView *right = nl_syntax_node_view(test->data.equality.right);
    const NLSyntaxView *yes = nl_syntax_node_view(a->data.block.tail);
    const NLSyntaxView *no = nl_syntax_node_view(b->data.block.tail);
    return left && left->kind == NL_SYNTAX_EXPR_NAME &&
           predicate_name(f, left->data.name, fn->parameter_names[1]) &&
           right && right->kind == NL_SYNTAX_USIZE_LITERAL && yes &&
           yes->kind == NL_SYNTAX_U8_LITERAL && no &&
           no->kind == NL_SYNTAX_U8_LITERAL;
}

static bool policy_writer(const NLCopyBodyProof *p)
{
    return p->formal_write &&
           p->parameter_types[1] ==
               nl_semantic_core_type(p->entry, NL_TYPE_USIZE);
}

NLCheckStatus nl_copy_body_parameters(NLCheckedFragment *f,
                                      const NLCheckedFragment *caller,
                                      NLCheckedNodeId call,
                                      const NLSymbolId parameters[2],
                                      const NLSemanticContext *c)
{
    const NLCheckedNodeView *n = nl_checked_node_view(caller, call);
    const NLFunctionEntry *fn = n ? function_entry(c, n->function) : NULL;
    if (!fn)
        return NL_CHECK_OK;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    if (fn->count != 2 ||
        (fn->parameters[1] != u8 &&
         (fn->parameters[1] != nl_semantic_core_type(c, NL_TYPE_USIZE) ||
          fn->result != u8 || !policy_source(f))))
        return NL_CHECK_OK;
    const NLSemanticTypeView t = c->types[fn->parameters[0] - 1].view;
    if (t.kind != NL_TYPE_REF || t.target != u8 ||
        t.access != NL_ACCESS_WRITE || t.is_exclusive)
        return NL_CHECK_OK;
    const NLCheckedNodeView *a =
        nl_checked_node_view(caller, n->first_argument);
    const NLCheckedNodeView *b =
        a ? nl_checked_node_view(caller, a->next_argument) : NULL;
    if (!a || !b || a->kind != NL_CHECKED_IDENTIFIER || a->result_count != 1 ||
        b->result_count != 1 || b->next_argument || !a->results[0].value ||
        a->results[0].value > c->value_count)
        return NL_CHECK_OK;
    const NLReferenceFacts ref = c->values[a->results[0].value - 1].reference;
    NLCheckedNodeId loan = 0;
    for (size_t i = 1; i <= caller->count; ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(caller, i);
        if (v->kind != NL_CHECKED_LOAN_HEADER || v->loan.scope != ref.scope ||
            !v->field.present)
            continue;
        /* Scope and referent select the existing lexical loan. Validation
         * later checks the completed block's actual Copy path to the call. */
        const bool scoped_copy =
            fn->result == u8 && fn->parameters[1] == u8 && v->loan.ref_symbol &&
            a->symbol > v->loan.ref_symbol && a->value_use == NL_VALUE_COPIED &&
            v->loan.implicit_local && !v->loan.from_ptr &&
            !v->loan.is_exclusive && v->loan.access == NL_ACCESS_WRITE &&
            v->loan.place == ref.place &&
            v->loan.incarnation == ref.incarnation;
        if (v->loan.ref_symbol == a->symbol || scoped_copy) {
            if (loan)
                return NL_CHECK_OK;
            loan = i;
        }
    }
    if (!loan)
        return NL_CHECK_OK;
    const NLCheckedNodeView *l = nl_checked_node_view(caller, loan);
    NLSemanticPlaceView trio_entry[3];
    if (!nl_copy_trio(c, l->field.parent, trio_entry))
        return NL_CHECK_OK;
    NLCopyBodyProof *p = calloc(1, sizeof(*p));
    if (!p)
        return NL_CHECK_OUT_OF_MEMORY;
    f->copy_body = p;
    f->destroy_copy_body = destroy;
    p->owner = f;
    p->caller = caller;
    p->call = call;
    p->body = f->body_owner;
    p->source = f->source;
    p->formal_write = true;
    p->unit_call = fn->result == 1;
    p->binding_floor = parameters[0] - 1;
    p->place_floor = c->bindings[parameters[0] - 1].view.place - 1;
    p->scope_floor = c->scope_count;
    p->parameters = (NLCopyBodyParameters){
        .loan = loan,
        .arguments = {n->first_argument, a->next_argument},
        .parameters = {parameters[0], parameters[1]},
        .field = l->field};
    p->arguments[0] = *a;
    p->arguments[1] = *b;
    p->loan_node = *l;
    p->parameter_types[0] = fn->parameters[0];
    p->parameter_types[1] = fn->parameters[1];
    NLCheckStatus status = nl_sem_clone(c, &p->entry);
    if (status == NL_CHECK_OK)
        status = nl_copy_state_anchor(c, &p->entry_anchor);
    p->parameters.entry = p->entry;
    return status;
}
static bool copy_record_root(const NLSemanticContext *c, NLPlaceId root)
{
    NLSemanticPlaceView members[3];
    return nl_copy_trio(c, root, members);
}
NLCheckStatus nl_copy_body_before(NLCheckedFragment *f, NLCheckedNodeId id,
                                  const NLSemanticContext *c, NLPlaceId root)
{
    NLCopyBodyProof *p = f->copy_body;
    if (!p || !copy_record_root(c, root))
        return NL_CHECK_OK;
    if (p->pending || p->sealed)
        return NL_CHECK_INTERNAL_ERROR;
    p->pending_node = id;
    return nl_sem_clone(c, &p->pending);
}
NLCheckStatus nl_copy_body_event(NLCheckedFragment *f, NLCheckedNodeId id,
                                 const NLSemanticContext *c, bool placement)
{
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    if (!n || !f->body_owner)
        return NL_CHECK_OK;
    NLCopyBodyProof *p = f->copy_body;
    NLSymbolId binding = 0;
    NLPlaceId root = 0;
    if (placement) {
        /* This receipt describes the two u8 fields of one record. Every
         * other placement stays in the ordinary Copy and element checks, as
         * the reads and changes of such a place do below. */
        if (n->kind != NL_CHECKED_BINDING || !n->symbol ||
            n->symbol > c->binding_count)
            return NL_CHECK_OK;
        binding = n->symbol;
        root = c->bindings[binding - 1].view.place;
        if (!copy_record_root(c, root))
            return NL_CHECK_OK;
        if (!p) {
            p = calloc(1, sizeof(*p));
            if (!p)
                return NL_CHECK_OUT_OF_MEMORY;
            f->copy_body = p;
            f->destroy_copy_body = destroy;
            p->owner = f;
            p->body = f->body_owner;
            p->source = f->source;
        }
    } else {
        if (!p)
            return NL_CHECK_OK;
        root = n->field.parent;
        if (!copy_record_root(c, root))
            return NL_CHECK_OK;
    }
    if (p->sealed || p->view.event_count >= NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_RESOURCE_LIMIT;
    CopyEvent *e = calloc(1, sizeof(*e));
    if (!e)
        return NL_CHECK_OUT_OF_MEMORY;
    if (p->last)
        p->last->next = e;
    else
        p->first = e;
    p->last = e;
    ++p->view.event_count;
    e->view.kind = placement                          ? NL_COPY_BODY_INITIALIZE
                   : n->kind == NL_CHECKED_FIELD_READ ? NL_COPY_BODY_READ
                                                      : NL_COPY_BODY_CHANGE;
    e->view.node = id;
    e->view.binding = binding;
    e->view.field = n->field;
    e->view.result = n->result_count ? n->results[0].value : 0;
    if (placement) {
        e->view.field.parent = root;
        e->view.field.base = binding;
    }
    if (e->view.kind == NL_COPY_BODY_CHANGE) {
        if (!p->pending || p->pending_node != id)
            return NL_CHECK_INTERNAL_ERROR;
        e->before = p->pending;
        p->pending = NULL;
        const NLCheckedNodeView *a = nl_checked_node_view(f, n->first_argument);
        const NLCheckedNodeView *b =
            a ? nl_checked_node_view(f, a->next_argument) : NULL;
        if (!b || b->result_count != 1)
            return NL_CHECK_INTERNAL_ERROR;
        e->view.incoming = b->results[0].value;
    }
    NLCheckStatus s = nl_sem_clone(c, &e->after);
    if (s != NL_CHECK_OK)
        return s;
    e->view.before = e->before;
    e->view.after = e->after;
    e->issued = e->view;
    if (!nl_copy_trio(c, root, e->post) ||
        (e->before && !nl_copy_trio(e->before, root, e->pre)))
        return NL_CHECK_INTERNAL_ERROR;
    for (size_t i = 0; i < 3; ++i) {
        e->post_values[i] = c->values[e->post[i].current_value - 1];
        if (e->before)
            e->pre_values[i] = e->before->values[e->pre[i].current_value - 1];
    }
    if (e->view.result)
        e->result = c->values[e->view.result - 1];
    if (e->view.incoming)
        e->incoming = e->before->values[e->view.incoming - 1];
    s = scopes(c, &e->scopes_after, &e->after_count);
    if (s == NL_CHECK_OK && e->before)
        s = scopes(e->before, &e->scopes_before, &e->before_count);
    if (s == NL_CHECK_OK && p->readonly_local) {
        e->after_storage = *e->after;
        s = signature_seal(e->after, &e->after_signatures);
        if (s == NL_CHECK_OK && e->before) {
            e->before_storage = *e->before;
            s = signature_seal(e->before, &e->before_signatures);
        }
    }
    return s;
}
NLCheckStatus nl_copy_body_current(NLCheckedFragment *f, NLCheckedNodeId loop)
{
    NLCopyBodyProof *p = f->copy_body;
    const NLCheckedNodeView *n = nl_checked_node_view(f, loop);
    if (!p || p->sealed || p->formal_write || p->current_loop || !n ||
        n->kind != NL_CHECKED_LOOP || !f->linear_breaks)
        return INVALID;
    p->current_loop = loop;
    return NL_CHECK_OK;
}

NLCheckStatus nl_copy_body_forward_current(NLCheckedFragment *f,
                                           const NLCheckedFragment *child,
                                           NLCheckedNodeId id)
{
    NLCopyBodyProof *p = f->copy_body;
    const NLCopyBodyProof *q = child->copy_body;
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    if (!p || p->sealed || p->formal_write ||
        (p->readonly_parameter &&
         (!p->entry ||
          memcmp(p->entry, &p->readonly_storage, sizeof(*p->entry)))) ||
        p->current_loop || p->current_call || f->body_count || !p->first ||
        p->first->view.kind != NL_COPY_BODY_INITIALIZE || !q || !q->sealed ||
        q->caller != f || q->call != id || !q->readonly_parameter ||
        !q->current_loop || !n || n->kind != NL_CHECKED_REGISTERED_CALL ||
        !n->body_backed || n->argument_count != 1 || n->result_count != 1 ||
        n->terminates)
        return INVALID;
    p->current_call = id;
    return NL_CHECK_OK;
}

NLCheckStatus nl_copy_body_exit(NLCheckedFragment *f,
                                const NLSemanticContext *c, NLCheckedResult r)
{
    NLCopyBodyProof *p = f->copy_body;
    if (!p)
        return NL_CHECK_OK;
    if (p->exit)
        return NL_CHECK_OK; /* richer branching will not pass the graph gate */
    p->view.result = r;
    NLCheckStatus s = nl_sem_clone(c, &p->exit);
    if (s == NL_CHECK_OK)
        s = scopes(c, &p->exit_scopes, &p->scope_count);
    if (s == NL_CHECK_OK && p->readonly_local)
        s = signature_seal(p->exit, &p->exit_signatures);
    p->view.live_exit = p->exit;
    return s;
}
NLCheckStatus nl_copy_body_seal_calls(NLCheckedFragment *f)
{
    /* Each completed parent authenticates the entire caller graph. At the
     * inner call's return the surrounding loan/body was still being checked.
     * Stage every direct child's copy before publishing any attachment. This
     * also closes completed match-arm callers without importing parent worlds.
     * No recursion or partially built graph is a completed call witness. */
    if (!f->body_count)
        return NL_CHECK_OK;
    NLCheckedNodeView **pending = calloc(f->body_count, sizeof(*pending));
    if (!pending)
        return NL_CHECK_OUT_OF_MEMORY;
    NLCheckStatus status = NL_CHECK_OK;
    for (size_t i = 0; i < f->body_count; ++i) {
        NLCopyBodyProof *child = f->bodies[i]->copy_body;
        if (!child ||
            (!child->formal_write && !child->readonly_parameter &&
             !child->current_call) ||
            !child->sealed)
            continue;
        if (child->caller != f || child->caller_nodes || !f->count ||
            f->count > NL_SEMANTIC_MAX_ENTRIES) {
            status = NL_CHECK_INTERNAL_ERROR;
            goto failure;
        }
        pending[i] = malloc(f->count * sizeof(*f->nodes));
        if (!pending[i]) {
            status = NL_CHECK_OUT_OF_MEMORY;
            goto failure;
        }
        memcpy(pending[i], f->nodes, f->count * sizeof(*f->nodes));
        if (child->readonly_local) {
            status = signature_seal(f->context, &child->caller_signatures);
            if (status == NL_CHECK_OK)
                status = nl_copy_state_anchor(f->context,
                                              &child->local_caller_anchor);
            if (status != NL_CHECK_OK)
                goto failure;
            child->local_caller_world = f->context;
            child->local_caller_storage = *f->context;
        }
    }
    for (size_t i = 0; i < f->body_count; ++i) {
        if (!pending[i])
            continue;
        NLCopyBodyProof *child = f->bodies[i]->copy_body;
        child->caller_nodes = pending[i];
        child->caller_nodes_origin = f->nodes;
        child->caller_count = f->count;
        child->caller_root = f->root;
        child->caller_source = f->source;
        child->caller_body = f->body_owner;
    }
    free(pending);
    return NL_CHECK_OK;
failure:
    for (size_t i = 0; i < f->body_count; ++i)
        free(pending[i]);
    free(pending);
    for (size_t i = 0; i < f->body_count; ++i) {
        NLCopyBodyProof *p = f->bodies[i]->copy_body;
        if (p && p->readonly_local && !p->caller_nodes) {
            free(p->caller_signatures.entries);
            p->caller_signatures = (CopySignatureSet){0};
            nl_copy_state_destroy(&p->local_caller_anchor);
            p->local_caller_anchor = (NLCopyCallAnchor){0};
        }
    }
    return status;
}
NLCheckStatus nl_copy_body_seal(NLCheckedFragment *f,
                                const NLCheckedFragment *caller,
                                NLCheckedNodeId call, size_t function,
                                const NLSemanticContext *c)
{
    const NLCheckStatus completed = nl_copy_body_seal_calls(f);
    if (completed != NL_CHECK_OK)
        return completed;
    NLCopyBodyProof *p = f->copy_body;
    if (!p)
        return NL_CHECK_OK;
    if (!p->exit || p->pending || !f->count ||
        f->count > NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_OK; /* unproved richer body stays backend unsupported */
    if (p->current_loop) {
        size_t originals = 0;
        for (const CopyEvent *e = p->first; e; e = e->next) {
            originals += e->view.kind == NL_COPY_BODY_INITIALIZE;
            if (e->view.kind == NL_COPY_BODY_CHANGE)
                return INVALID;
        }
        if (originals != 1)
            return INVALID;
    }
    const NLCheckStatus joined = nl_if_call_seal_two_normal(f, c);
    if (joined != NL_CHECK_OK)
        return joined;
    if (p->formal_write || p->readonly_local) {
        NLCheckStatus status = nl_sem_clone(c, &p->handoff);
        if (status == NL_CHECK_OK)
            status = nl_copy_state_anchor(c, &p->handoff_anchor);
        if (status != NL_CHECK_OK)
            return status;
        if (p->readonly_local) {
            p->handoff_storage = *p->handoff;
            status = signature_seal(p->handoff, &p->handoff_signatures);
            if (status != NL_CHECK_OK)
                return status;
        } else {
            p->parameters.handoff = p->handoff;
            p->issued_parameters = p->parameters;
            p->call_node = *nl_checked_node_view(caller, call);
        }
    }
    p->nodes = malloc(f->count * sizeof(*p->nodes));
    if (!p->nodes)
        return NL_CHECK_OUT_OF_MEMORY;
    memcpy(p->nodes, f->nodes, f->count * sizeof(*p->nodes));
    p->nodes_origin = f->nodes;
    p->count = f->count;
    p->caller = caller;
    p->call = call;
    p->view.body = f;
    p->view.function = function;
    p->view.root = f->root;
    if (p->readonly_parameter)
        p->readonly_exit_storage = *p->exit;
    p->sealed = true;
    return NL_CHECK_OK;
}

/* Retrieving sealed history is independent of current caller admission.
 * The ledger supplies the original body, never an untrusted current table. */
static const NLCopyBodyProof *
proof_for_observation(const NLCheckedFragment *caller, NLCheckedNodeId id)
{
    const NLCheckedFragment *f = nl_h_custody_observe_body(caller, id);
    const NLCopyBodyProof *p = f ? f->copy_body : NULL;
    return p && p->sealed && p->owner == f && p->caller == caller &&
                   p->call == id
               ? p
               : NULL;
}
/* Validators must still admit the present graph before trusting its proof. */
static const NLCopyBodyProof *
proof_for_validation(const NLCheckedFragment *caller, NLCheckedNodeId id)
{
    const NLCheckedFragment *f = nl_checked_call_body(caller, id);
    const NLCopyBodyProof *p = f ? f->copy_body : NULL;
    return p && p->sealed && p->owner == f && p->caller == caller &&
                   p->call == id
               ? p
               : NULL;
}

/* Only an existing, sealed Copy record and canonical child slot are used.
 * No current/Copy validator is called here, avoiding a wrapper/inner cycle. */
bool nl_copy_body_forward_origin(const NLCheckedFragment *f)
{
    if (!f || !nl_h_custody_borrow_valid(f))
        return false;
    const NLCopyBodyProof *p = f->copy_body;
    if (!p || !p->sealed || p->owner != f || !p->current_call ||
        p->current_loop || p->formal_write || !p->caller ||
        !nl_h_custody_borrow_valid(p->caller) || f->source != p->source ||
        f->body_owner != p->body || !p->nodes || f->nodes != p->nodes_origin ||
        f->count != p->count || f->capacity < f->count ||
        f->count > NL_SEMANTIC_MAX_ENTRIES || f->root != p->view.root ||
        f->body_count != 1 || f->arm_count || !f->bodies || !f->body_calls ||
        f->body_calls[0] != p->current_call ||
        memcmp(f->nodes, p->nodes, p->count * sizeof(*p->nodes)) ||
        !p->caller_nodes || p->caller->nodes != p->caller_nodes_origin ||
        p->caller->count != p->caller_count ||
        p->caller->capacity < p->caller_count ||
        p->caller_count > NL_SEMANTIC_MAX_ENTRIES ||
        p->caller->root != p->caller_root ||
        p->caller->source != p->caller_source ||
        p->caller->body_owner != p->caller_body ||
        memcmp(p->caller->nodes, p->caller_nodes,
               p->caller_count * sizeof(*p->caller_nodes)) ||
        nl_checked_call_body(p->caller, p->call) != f ||
        !nl_h_custody_result_valid(p->caller, p->call))
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(p->caller, p->call);
    const NLCheckedFragment *child = nl_checked_call_body(f, p->current_call);
    const NLCheckedNodeView *argument =
        p->readonly_parameter
            ? nl_checked_node_view(p->caller, p->readonly_argument)
            : NULL;
    const bool incoming =
        p->readonly_parameter
            ? (p->entry &&
               !memcmp(p->entry, &p->readonly_storage, sizeof(*p->entry)) &&
               call && call->argument_count == 1 &&
               call->first_argument == p->readonly_argument && argument &&
               !memcmp(argument, &p->arguments[0], sizeof(*argument)))
            : (call && !call->argument_count && !call->first_argument);
    return call && call->kind == NL_CHECKED_REGISTERED_CALL &&
           call->body_backed && !call->terminates && incoming &&
           call->result_count == 1 && call->function == p->view.function &&
           call->results[0].type == p->view.result.type &&
           call->results[0].value == p->view.result.value && child &&
           child == f->bodies[0] && child->copy_body &&
           child->copy_body->current_loop &&
           child->copy_body->readonly_parameter &&
           nl_h_custody_result_valid(f, p->current_call);
}
bool nl_checked_copy_body_view(const NLCheckedFragment *c, NLCheckedNodeId id,
                               NLCopyBodyView *out)
{
    const NLCopyBodyProof *p = proof_for_observation(c, id);
    if (!p || policy_writer(p) || !out)
        return false;
    *out = p->view;
    return true;
}
bool nl_checked_copy_body_parameters(const NLCheckedFragment *c,
                                     NLCheckedNodeId id,
                                     NLCopyBodyParameters *out)
{
    const NLCopyBodyProof *p = proof_for_observation(c, id);
    if (!p || !p->formal_write || policy_writer(p) || !out)
        return false;
    *out = p->parameters;
    return true;
}
static bool same_parameters(const NLCopyBodyParameters *a,
                            const NLCopyBodyParameters *b)
{
    return a->entry == b->entry && a->handoff == b->handoff &&
           a->loan == b->loan &&
           !memcmp(a->arguments, b->arguments, sizeof(a->arguments)) &&
           !memcmp(a->parameters, b->parameters, sizeof(a->parameters)) &&
           !memcmp(&a->field, &b->field, sizeof(a->field));
}
NLCheckStatus
nl_checked_copy_body_parameters_validate(const NLCheckedFragment *c,
                                         NLCheckedNodeId id,
                                         const NLCopyBodyParameters *v)
{
    const NLCopyBodyProof *p = proof_for_validation(c, id);
    if (!p || !p->formal_write || policy_writer(p) ||
        (v && !same_parameters(v, &p->issued_parameters)))
        return INVALID;
    return p->unit_call ? nl_checked_copy_unit_validate(c, id, NULL)
                        : nl_checked_copy_body_validate(c, id, NULL);
}
static const CopyEvent *event_at(const NLCopyBodyProof *p, size_t index)
{
    if (!p || index >= p->view.event_count)
        return NULL;
    const CopyEvent *e = p->first;
    for (size_t i = 0; e && i < index; ++i)
        e = e->next;
    return e;
}
bool nl_checked_copy_body_event(const NLCheckedFragment *c, NLCheckedNodeId id,
                                size_t index, NLCopyBodyEventView *out)
{
    const NLCopyBodyProof *p = proof_for_observation(c, id);
    const CopyEvent *e = p && !policy_writer(p) ? event_at(p, index) : NULL;
    if (!e || !out)
        return false;
    *out = e->view;
    return true;
}
static bool same_event(const NLCopyBodyEventView *a,
                       const NLCopyBodyEventView *b)
{
    return a->kind == b->kind && a->node == b->node && a->before == b->before &&
           a->after == b->after && a->binding == b->binding &&
           a->result == b->result && a->incoming == b->incoming &&
           memcmp(&a->field, &b->field, sizeof(a->field)) == 0;
}
bool nl_copy_plain(const NLSemanticContext *c, NLValueId id, NLTypeId t)
{
    if (!id || id > c->value_count)
        return false;
    const NLSemanticValueView v = c->values[id - 1];
    return v.type == t && v.dependencies == NL_DEPENDENCY_FREE &&
           !v.value_dependency_count && !v.reference_count &&
           !v.reference.place && !v.reference.scope && !v.domain &&
           !v.slot_place && !v.allocation_region && !v.occupancy.region &&
           !v.field_count && !v.sum_payload && !v.sum_owner;
}
static bool same_places(const NLSemanticPlaceView a[3],
                        const NLSemanticPlaceView b[3])
{
    return memcmp(a, b, 3 * sizeof(*a)) == 0;
}
static bool same_values(const NLSemanticContext *c,
                        const NLSemanticPlaceView a[3],
                        const NLSemanticValueView issued[3])
{
    for (size_t i = 0; i < 3; ++i)
        if (memcmp(&c->values[a[i].current_value - 1], &issued[i],
                   sizeof(issued[i])))
            return false;
    return true;
}
static bool intrinsic(const NLSemanticValueView *a,
                      const NLSemanticValueView *b)
{
    return a->type == b->type && a->scalar_known == b->scalar_known &&
           a->scalar_value == b->scalar_value;
}

/* This reads the actual callee graph and the original Copy receipt. The
 * scalar walk validates both owned IF arms without merging their worlds. */
static bool policy_contents(const NLCopyBodyProof *p, NLCopyPolicyWriter *out)
{
    if (!p || !policy_writer(p) || p->view.event_count != 1 || !p->first ||
        p->first->view.kind != NL_COPY_BODY_CHANGE || !p->exit)
        return false;
    const NLCheckedFragment *f = p->owner;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    if (!root || root->kind != NL_CHECKED_BLOCK || root->terminates ||
        root->item_count != 2)
        return false;
    const NLCheckedNodeView *selected =
        nl_checked_node_view(f, root->first_item);
    const NLCheckedNodeView *old =
        selected ? nl_checked_node_view(f, selected->next_item) : NULL;
    const NLCheckedNodeView *tail = nl_checked_node_view(f, root->tail);
    if (!selected || selected->kind != NL_CHECKED_BINDING || !old ||
        old->kind != NL_CHECKED_BINDING || old->next_item || !tail ||
        tail->kind != NL_CHECKED_IDENTIFIER ||
        tail->value_use != NL_VALUE_COPIED || tail->symbol != old->symbol ||
        old->initializer != p->first->view.node)
        return false;
    const NLCheckedNodeView *change = nl_checked_node_view(f, old->initializer);
    const NLCheckedNodeView *ref =
        change ? nl_checked_node_view(f, change->first_argument) : NULL;
    const NLCheckedNodeView *mode =
        ref ? nl_checked_node_view(f, ref->next_argument) : NULL;
    if (!change || change->kind != NL_CHECKED_REPLACE || !ref ||
        ref->kind != NL_CHECKED_IDENTIFIER ||
        ref->symbol != p->parameters.parameters[0] || !mode ||
        mode->kind != NL_CHECKED_IDENTIFIER ||
        mode->symbol != selected->symbol ||
        mode->value_use != NL_VALUE_COPIED || mode->next_argument)
        return false;
    const NLCheckedNodeView *choice =
        nl_checked_node_view(f, selected->initializer);
    const NLSymbolId budget = p->parameters.parameters[1];
    if (!choice || !budget || budget > p->exit->binding_count ||
        budget > p->entry->binding_count)
        return false;

    const NLTypeId usize = p->parameter_types[1];
    const NLValueId input = p->entry->bindings[budget - 1].view.value;
    const NLValueId formal = p->exit->bindings[budget - 1].view.value;
    if (input != formal || !nl_copy_plain(p->entry, input, usize) ||
        !nl_copy_plain(p->exit, formal, usize) ||
        !intrinsic(&p->entry->values[input - 1], &p->exit->values[formal - 1]))
        return false;
    PredicateWalk walk = {.body = f,
                          .context = p->exit,
                          .formal = budget,
                          .quantity = usize,
                          .boolean =
                              nl_semantic_core_type(p->exit, NL_TYPE_BOOL),
                          .u8 = nl_semantic_core_type(p->exit, NL_TYPE_U8),
                          .parameter = usize};
    const NLCheckedFragment *selection_body = f;
    NLCheckedNodeId selection = selected->initializer, selector_call = 0;
    if (choice->kind == NL_CHECKED_REGISTERED_CALL) {
        const NLCheckedNodeView *arg =
            nl_checked_node_view(f, choice->first_argument);
        NLPureU8WriterPolicy policy;
        if (f->arm_count || f->body_count != 1 || !f->body_calls ||
            f->body_calls[0] != selection || !arg ||
            arg->kind != NL_CHECKED_IDENTIFIER || arg->symbol != budget ||
            !predicate_scalar(&walk, choice->first_argument) ||
            !nl_pure_u8_writer_policy_at(f, p->exit, selection, &policy))
            return false;
        selector_call = selection;
        selection = policy.threshold.selection;
        selection_body = policy.threshold.body;
    } else {
        const NLCheckedNodeView *test =
            nl_checked_node_view(f, choice->initializer);
        const NLCheckedNodeView *left =
            test ? nl_checked_node_view(f, test->first_argument) : NULL;
        const NLCheckedNodeView *right =
            left ? nl_checked_node_view(f, left->next_argument) : NULL;
        if (f->arm_count != 2 || f->body_count ||
            choice->kind != NL_CHECKED_IF || choice->normal_arms != 2 ||
            !test || test->kind != NL_CHECKED_USIZE_LESS_THAN || !left ||
            left->kind != NL_CHECKED_IDENTIFIER || left->symbol != budget ||
            !right || right->kind != NL_CHECKED_USIZE_LITERAL ||
            !predicate_scalar(&walk, selection))
            return false;
    }
    *out = (NLCopyPolicyWriter){.body = f,
                                .selection_body = selection_body,
                                .writer = ref->symbol,
                                .budget = budget,
                                .selected = selected->symbol,
                                .loan = p->parameters.loan,
                                .selection = selection,
                                .selector_call = selector_call,
                                .change = p->first->view.field};
    return true;
}

bool nl_copy_policy_writer(const NLCheckedFragment *f, NLCheckedNodeId id,
                           NLCopyPolicyWriter *out)
{
    return out && policy_contents(proof_for_observation(f, id), out);
}

typedef struct {
    const NLCopyBodyProof *proof;
    const NLCheckedFragment *f;
    const CopyEvent *next;
    bool *seen;
    NLSemanticPlaceView *model;
    NLSymbolId *bound;
    size_t events, depth;
    NLCheckedNodeId policy_selection, policy_call, return_operand;
    NLTypeId u8, byte;
    NLCheckStatus status;
    bool current_seen, octet_used, formal_ref_copied;
} Replay;
static const NLCheckedNodeView *take(Replay *r, NLCheckedNodeId id)
{
    if (!id || id > r->f->count || r->seen[id])
        return NULL;
    r->seen[id] = true;
    return &r->f->nodes[id - 1];
}

/* The live Copy keeps the entire checked reference package. Only its local
 * carrier can differ. Callers verify the binding path in the owned graph. */
static NLValueId write_ref_copy(const NLSemanticContext *world,
                                const NLCheckedNodeView *n, NLTypeId ref)
{
    NLSemanticBindingView binding;
    NLSemanticValueView original, copy;
    NLSemanticScopeView scope;
    if (!n || n->kind != NL_CHECKED_IDENTIFIER || n->type != ref ||
        n->value_use != NL_VALUE_COPIED || n->result_count != 1 ||
        n->results[0].type != ref ||
        !nl_semantic_binding_view(world, n->symbol, &binding) ||
        binding.availability != NL_AVAILABLE || binding.type != ref ||
        binding.value == n->results[0].value ||
        !nl_semantic_value_view(world, binding.value, &original) ||
        !nl_semantic_value_view(world, n->results[0].value, &copy) ||
        original.reference_count || !original.reference.readable ||
        !original.reference.writable ||
        original.reference.occurrence_dependency ||
        original.reference.provenance != NL_PROVENANCE_VALID ||
        !nl_semantic_scope_view(world, original.reference.scope, &scope) ||
        !scope.active)
        return 0;
    copy.carrier = original.carrier;
    copy.owner_place = original.owner_place;
    return nl_node_value_same(original, copy) ? binding.value : 0;
}

static bool formal_ref_copy(const Replay *r, const NLCheckedNodeView *n,
                            const NLSemanticContext *world)
{
    const NLCopyBodyProof *p = r->proof;
    if (!p->formal_write || p->unit_call || p->parameter_types[1] != r->u8)
        return false;
    const NLValueId value = write_ref_copy(world, n, p->parameter_types[0]);
    if (!value)
        return false;
    if (n->symbol == p->parameters.parameters[0])
        return value == p->entry->bindings[n->symbol - 1].view.value;
    if (n->symbol <= p->entry->binding_count ||
        n->symbol > p->exit->binding_count)
        return false;
    const NLCheckedNodeView *bound =
        nl_checked_node_view(r->f, r->bound[n->symbol]);
    const NLCheckedNodeView *init =
        bound ? nl_checked_node_view(r->f, bound->initializer) : NULL;
    return init && init->result_count == 1 && init->results[0].value == value;
}

static bool modeled(Replay *r, const NLSemanticPlaceView a[3], NLPlaceId root)
{
    return root && root <= r->proof->exit->place_count && r->model[root].live &&
           a[0].fixed_fields[0] <= r->proof->exit->place_count &&
           a[0].fixed_fields[1] <= r->proof->exit->place_count &&
           memcmp(&r->model[root], &a[0], sizeof(a[0])) == 0 &&
           memcmp(&r->model[a[0].fixed_fields[0]], &a[1], sizeof(a[1])) == 0 &&
           memcmp(&r->model[a[0].fixed_fields[1]], &a[2], sizeof(a[2])) == 0;
}
static void install(Replay *r, NLPlaceId root, const NLSemanticPlaceView a[3])
{
    r->model[root] = a[0];
    for (size_t i = 0; i < 2; ++i)
        r->model[a[0].fixed_fields[i]] = a[i + 1];
}
static const CopyEvent *next_event(Replay *r, NLCheckedNodeId id,
                                   NLCopyBodyEventKind kind)
{
    const CopyEvent *e = r->next;
    if (!e || e->view.node != id || e->view.kind != kind ||
        !same_event(&e->view, &e->issued) || e->view.after != e->after ||
        e->view.before != e->before ||
        e->after->scope_count != e->after_count ||
        (e->after_count && memcmp(e->after->scopes, e->scopes_after,
                                  e->after_count * sizeof(*e->scopes_after))) ||
        (e->before &&
         (e->before->scope_count != e->before_count ||
          (e->before_count &&
           memcmp(e->before->scopes, e->scopes_before,
                  e->before_count * sizeof(*e->scopes_before))))) ||
        nl_sem_validate(e->after) != NL_CHECK_OK)
        return NULL;
    NLSemanticPlaceView after[3];
    const NLPlaceId root = e->view.field.parent;
    if (!nl_copy_trio(e->after, root, after) || !same_places(after, e->post) ||
        !same_values(e->after, after, e->post_values))
        return NULL;
    if (e->view.result &&
        (e->view.result > e->after->value_count ||
         memcmp(&e->after->values[e->view.result - 1], &e->result,
                sizeof(e->result)) ||
         e->view.result > r->proof->exit->value_count ||
         !intrinsic(&e->result, &r->proof->exit->values[e->view.result - 1])))
        return NULL;
    if (kind != NL_COPY_BODY_INITIALIZE) {
        NLSemanticPlaceView before[3];
        if (kind == NL_COPY_BODY_READ) {
            if (!modeled(r, after, root))
                return NULL;
        } else if (!nl_copy_trio(e->before, root, before) ||
                   !same_places(before, e->pre) ||
                   !same_values(e->before, before, e->pre_values) ||
                   !modeled(r, before, root) || !e->view.incoming ||
                   e->view.incoming > e->before->value_count ||
                   memcmp(&e->before->values[e->view.incoming - 1],
                          &e->incoming, sizeof(e->incoming))) {
            return NULL;
        }
    }
    r->next = e->next;
    ++r->events;
    return e;
}

/* Entry members belong to the caller or its fresh readonly formal. Local
 * construction/loans/Change may only extend that frame, never rewrite it. */
static bool local_prefix(const NLCopyBodyProof *p, const NLSemanticContext *c)
{
    const NLSemanticContext *e = p->entry;
    if (!c || c->place_count < e->place_count ||
        c->value_count < e->value_count ||
        c->binding_count < e->binding_count ||
        c->scope_count < e->scope_count || !nl_copy_same_types(e, c))
        return false;
    for (size_t i = 0; i < e->place_count; ++i)
        if (memcmp(&e->places[i], &c->places[i], sizeof(e->places[i])))
            return false;
    for (size_t i = 0; i < e->value_count; ++i)
        if (!nl_node_value_same(e->values[i], c->values[i]))
            return false;
    for (size_t i = 0; i < e->binding_count; ++i)
        if (e->bindings[i].hidden != c->bindings[i].hidden ||
            memcmp(&e->bindings[i].view, &c->bindings[i].view,
                   sizeof(e->bindings[i].view)))
            return false;
    for (size_t i = 0; i < e->scope_count; ++i)
        if (memcmp(&e->scopes[i], &c->scopes[i], sizeof(e->scopes[i])))
            return false;
    return true;
}

static bool local_preflight(const NLCopyBodyProof *p,
                            const NLCheckedFragment *caller)
{
    const NLSemanticContext *current = nl_checked_context(caller);
    if (!p->readonly_local || !p->readonly_parameter || p->formal_write ||
        p->current_loop || p->current_call || !p->entry || !p->exit ||
        current != p->local_caller_world || !current ||
        memcmp(current, &p->local_caller_storage, sizeof(*current)) ||
        !nl_copy_state_matches(current, &p->local_caller_anchor) ||
        !p->handoff || p->body->syntax != p->readonly_syntax ||
        memcmp(p->entry, &p->readonly_storage, sizeof(*p->entry)) ||
        memcmp(p->exit, &p->readonly_exit_storage, sizeof(*p->exit)) ||
        memcmp(p->handoff, &p->handoff_storage, sizeof(*p->handoff)) ||
        !signature_origin(p->entry, &p->entry_signatures) ||
        !signature_origin(p->exit, &p->exit_signatures) ||
        !signature_origin(p->handoff, &p->handoff_signatures) ||
        !signature_origin(nl_checked_context(caller), &p->caller_signatures) ||
        !nl_copy_state_matches(p->handoff, &p->handoff_anchor))
        return false;
    size_t initializes = 0, changes = 0;
    NLPlaceId original = 0;
    for (const CopyEvent *e = p->first; e; e = e->next) {
        if (!e->after ||
            memcmp(e->after, &e->after_storage, sizeof(*e->after)) ||
            !signature_origin(e->after, &e->after_signatures) ||
            !local_prefix(p, e->after) ||
            (e->before &&
             (memcmp(e->before, &e->before_storage, sizeof(*e->before)) ||
              !signature_origin(e->before, &e->before_signatures) ||
              !local_prefix(p, e->before))))
            return false;
        if (e->view.kind == NL_COPY_BODY_INITIALIZE) {
            if (++initializes != 1 || original ||
                e->view.field.parent <= p->entry->place_count ||
                e->view.binding <= p->entry->binding_count)
                return false;
            original = e->view.field.parent;
        }
        if (!original || e->view.field.parent != original)
            return false;
        changes += e->view.kind == NL_COPY_BODY_CHANGE;
    }
    return initializes == 1 && changes == 1 && local_prefix(p, p->exit);
}

/* Follow only Copy aliases already consumed by the SAME replay to its one
 * real scoped Change. Equal u8 bits or the formal itself are not old-result
 * lineage, and this introduces no second state/effect walker. */
static bool local_old_tail(const Replay *r, NLCheckedNodeId id)
{
    for (size_t steps = 0; steps < r->f->count; ++steps) {
        const NLCheckedNodeView *n = nl_checked_node_view(r->f, id);
        if (!n)
            return false;
        if (n->kind == NL_CHECKED_IDENTIFIER) {
            if (!n->symbol || n->symbol > r->proof->exit->binding_count ||
                !r->bound[n->symbol])
                return false;
            const NLCheckedNodeView *binding =
                nl_checked_node_view(r->f, r->bound[n->symbol]);
            if (!binding || binding->initializer >= id)
                return false;
            id = binding->initializer;
        } else if (n->kind == NL_CHECKED_LOAN_HEADER) {
            const NLCheckedNodeView *block =
                nl_checked_node_view(r->f, n->initializer);
            if (!block || block->kind != NL_CHECKED_BLOCK)
                return false;
            id = block->tail;
        } else if (n->kind == NL_CHECKED_REPLACE) {
            for (const CopyEvent *e = r->proof->first; e; e = e->next)
                if (e->view.kind == NL_COPY_BODY_CHANGE)
                    return e->view.node == id && n->result_count == 1 &&
                           n->results[0].value == e->view.result;
            return false;
        } else
            return false;
    }
    return false;
}

static NLCheckStatus local_end(const NLCopyBodyProof *p)
{
    NLSemanticContext *c = NULL;
    NLCheckStatus status = nl_sem_clone(p->exit, &c);
    if (status == NL_CHECK_OK)
        status = nl_copy_end_locals(c, p->binding_floor, p->place_floor,
                                    p->scope_floor);
    if (status == NL_CHECK_OK) {
        for (size_t i = p->scope_floor; i < c->scope_count; ++i)
            c->scopes[i].active = false;
        if (!nl_copy_state_matches(c, &p->handoff_anchor) ||
            c->last_value_fact != p->handoff->last_value_fact ||
            c->last_incarnation != p->handoff->last_incarnation)
            status = INVALID;
    }
    nl_semantic_destroy(c);
    return status;
}
static bool field_at(const NLSemanticContext *c, const NLCheckedField *e)
{
    NLSemanticPlaceView a[3];
    if (!nl_copy_trio(c, e->parent, a) || !e->present ||
        !e->dependency_compatible || e->index >= 2 || e->base == 0 ||
        e->base > c->binding_count ||
        c->bindings[e->base - 1].view.place != e->parent)
        return false;
    const NLSemanticPlaceView child = a[e->index + 1];
    return e->nominal == a[0].type && e->type == child.type &&
           e->child == a[0].fixed_fields[e->index] &&
           e->parent_incarnation == a[0].incarnation &&
           e->child_incarnation == child.incarnation &&
           e->parent_fact == a[0].current_fact &&
           e->child_fact == child.current_fact &&
           e->old_value == child.current_value && !e->payload_occurrence &&
           !e->post_payload_occurrence;
}
static bool expression(Replay *, NLCheckedNodeId, const NLCheckedNodeView *);
static bool scalar_as(const Replay *r, NLCheckedNodeId id, NLTypeId type)
{
    const NLCheckedNodeView *n = &r->f->nodes[id - 1];
    return n->type == type && n->result_count == 1 &&
           n->results[0].type == type &&
           nl_copy_plain(r->proof->exit, n->results[0].value, type);
}
static bool scalar(const Replay *r, NLCheckedNodeId id)
{
    return scalar_as(r, id, r->u8);
}
static bool local_octet(const Replay *r, NLTypeId type)
{
    return type == r->u8 || (r->byte && type == r->byte);
}

/* Replay the actual named operand before checking its fresh nominal
 * conversion result. This adds no replacement or field proof. */
static bool replay_octet_conversion(Replay *r, NLCheckedNodeId id,
                                    const NLCheckedNodeView *n)
{
    if (!r->byte || !local_octet(r, n->type) || n->argument_count != 1 ||
        !n->first_argument || n->first_argument >= id ||
        !scalar_as(r, id, n->type) || !n->has_scalar_result ||
        n->scalar_result.type != n->type)
        return false;
    const NLCheckedNodeView *operand =
        nl_checked_node_view(r->f, n->first_argument);
    if (!operand || operand->kind != NL_CHECKED_IDENTIFIER ||
        operand->next_argument || !local_octet(r, operand->type) ||
        operand->type == n->type || !expression(r, n->first_argument, NULL) ||
        operand->results[0].value == n->results[0].value)
        return false;
    const NLSemanticContext *exit = r->proof->exit;
    const NLSemanticValueView input =
        exit->values[operand->results[0].value - 1];
    const NLSemanticValueView output = exit->values[n->results[0].value - 1];
    const NLSemanticTypeKind source =
        operand->type == r->byte ? NL_TYPE_BYTE : NL_TYPE_U8;
    const NLSemanticTypeKind target =
        n->type == r->byte ? NL_TYPE_BYTE : NL_TYPE_U8;
    return input.scalar_known && output.scalar_known &&
           n->scalar_result.known &&
           input.scalar_value == output.scalar_value &&
           output.scalar_value == n->scalar_result.value &&
           nl_scalar_conversion_fits(source, target, input.scalar_value);
}
static bool expression(Replay *r, NLCheckedNodeId id,
                       const NLCheckedNodeView *loan)
{
    if (++r->depth > NL_SEMANTIC_MAX_DEPTH)
        return false;
    const NLCheckedNodeView *n = take(r, id);
    bool ok = false;
    if (!n)
        goto done;
    switch (n->kind) {
    case NL_CHECKED_IF: {
        if (id != r->policy_selection)
            break;
        /* policy_contents checked exactly this condition and its two pure
         * arms. Count each parent operand in the ordered Copy replay. */
        const NLCheckedNodeView *test = take(r, n->initializer);
        const NLCheckedNodeView *left =
            test ? take(r, test->first_argument) : NULL;
        ok = left && take(r, left->next_argument) && scalar(r, id);
        break;
    }
    case NL_CHECKED_REGISTERED_CALL: {
        if (id == r->policy_call) {
            /* The read-only child and exact formal Copy were authenticated
             * by policy_contents. Replay consumes only its caller operand. */
            ok = take(r, n->first_argument) && scalar(r, id);
            break;
        }
        if (id != r->proof->current_call || loan || r->current_seen ||
            !nl_copy_body_forward_origin(r->f) || !scalar(r, id) ||
            n->argument_count != 1 || !n->first_argument ||
            !expression(r, n->first_argument, NULL))
            break;
        const NLCheckedNodeView *arg =
            nl_checked_node_view(r->f, n->first_argument);
        const NLCheckedFragment *child = nl_checked_call_body(r->f, id);
        NLCopyBodyView copy;
        if (!arg || arg->next_argument || !child ||
            !nl_checked_copy_body_view(r->f, id, &copy))
            break;
        r->status = nl_checked_copy_body_validate(r->f, id, &copy);
        if (r->status != NL_CHECK_OK)
            break;
        const NLCopyBodyProof *q = child->copy_body;
        const CopyEvent *first = r->proof->first;
        NLSemanticPlaceView entry[3], exit[3];
        if (!first || first->view.kind != NL_COPY_BODY_INITIALIZE ||
            !nl_copy_trio(q->entry, first->view.field.parent, entry) ||
            !nl_copy_trio(q->exit, first->view.field.parent, exit) ||
            memcmp(entry, exit, sizeof(entry)) ||
            !modeled(r, entry, first->view.field.parent) ||
            copy.result.value != n->results[0].value ||
            copy.result.type != n->results[0].type)
            break;
        r->current_seen = true;
        ok = true;
        break;
    }
    case NL_CHECKED_LOOP: {
        if (id != r->proof->current_loop || r->current_seen || loan ||
            r->proof->formal_write)
            break;
        NLLinearBreakView v = {0};
        r->status = nl_linear_break_validate(r->f, id, &v);
        if (r->status != NL_CHECK_OK)
            break;
        NLSemanticPlaceView entry[3], post[3];
        if (!v.changing_current || !v.terminal_old || v.paired_current ||
            v.scalar_loop || v.terminal_call || v.incoming_call ||
            v.incoming_if || v.preloop_call || !scalar(r, id) ||
            v.result.type != n->results[0].type ||
            v.result.value != n->results[0].value ||
            !nl_copy_plain(v.post_world, v.result.value, r->u8) ||
            !intrinsic(&v.post_world->values[v.result.value - 1],
                       &r->proof->exit->values[v.result.value - 1]) ||
            !nl_copy_trio(v.entry_world, v.root, entry) ||
            !nl_copy_trio(v.post_world, v.root, post) ||
            !modeled(r, entry, v.root))
            break;
        const NLCheckedNodeView *phase = take(r, v.initial_node);
        const NLTypeId quantity =
            nl_semantic_core_type(r->proof->exit, NL_TYPE_USIZE);
        if (!phase || phase->kind != NL_CHECKED_USIZE_LITERAL ||
            !phase->has_scalar_result || !phase->scalar_result.known ||
            phase->type != quantity || phase->result_count != 1 ||
            phase->scalar_result.value != v.initial_phase ||
            !nl_copy_plain(r->proof->exit, phase->results[0].value, quantity))
            break;
        /* The existing cyclic validator owns all iteration/Break effects.
         * Consume that one relation at the exact ordered prefix, then continue
         * the ordinary read/Copy/exit replay from its authenticated post. */
        install(r, v.root, post);
        r->current_seen = true;
        ok = true;
        break;
    }
    case NL_CHECKED_U8_LITERAL:
        ok = scalar(r, id) && n->has_scalar_result && n->scalar_result.known &&
             n->scalar_result.value <= 255 &&
             r->proof->exit->values[n->results[0].value - 1].scalar_known &&
             n->scalar_result.value ==
                 r->proof->exit->values[n->results[0].value - 1].scalar_value;
        break;
    case NL_CHECKED_NUMERIC_CONVERSION:
        ok = !loan && replay_octet_conversion(r, id, n);
        r->octet_used |= ok;
        break;
    case NL_CHECKED_IDENTIFIER:
        if (r->proof->readonly_parameter &&
            n->symbol == r->proof->readonly_parameter) {
            const NLValueId value =
                r->proof->entry->bindings[n->symbol - 1].view.value;
            ok = scalar(r, id) && n->value_use == NL_VALUE_COPIED &&
                 intrinsic(&r->proof->exit->values[n->results[0].value - 1],
                           &r->proof->entry->values[value - 1]);
            break;
        }
        if (r->proof->formal_write &&
            n->symbol == r->proof->parameters.parameters[1]) {
            const NLValueId v =
                r->proof->entry->bindings[n->symbol - 1].view.value;
            ok = scalar(r, id) && n->value_use == NL_VALUE_COPIED &&
                 intrinsic(&r->proof->exit->values[n->results[0].value - 1],
                           &r->proof->entry->values[v - 1]);
            break;
        }
        ok = local_octet(r, n->type) && scalar_as(r, id, n->type) &&
             n->value_use == NL_VALUE_COPIED && n->symbol &&
             n->symbol <= r->proof->exit->binding_count && r->bound[n->symbol];
        if (ok) {
            const NLCheckedNodeView *b = &r->f->nodes[r->bound[n->symbol] - 1];
            const NLCheckedNodeView *v = &r->f->nodes[b->initializer - 1];
            ok = v->result_count == 1 &&
                 intrinsic(&r->proof->exit->values[n->results[0].value - 1],
                           &r->proof->exit->values[v->results[0].value - 1]);
        }
        break;
    case NL_CHECKED_FIELD_READ: {
        const CopyEvent *e = next_event(r, id, NL_COPY_BODY_READ);
        ok = scalar(r, id) && e && n->field.access == NL_ACCESS_READ &&
             field_at(e->after, &n->field) &&
             n->field.old_value != n->results[0].value &&
             e->view.result == n->results[0].value &&
             nl_copy_plain(e->after, e->view.result, r->u8) &&
             e->after->values[e->view.result - 1].scalar_value ==
                 e->after->values[n->field.old_value - 1].scalar_value &&
             memcmp(&n->field, &e->view.field, sizeof(n->field)) == 0;
        break;
    }
    case NL_CHECKED_BINDING: {
        const NLCheckedNodeView *v = nl_checked_node_view(r->f, n->initializer);
        const bool ref_copy = !loan && r->proof->formal_write && v &&
                              v->type == r->proof->parameter_types[0];
        if (ref_copy ? (!take(r, n->initializer) ||
                        !formal_ref_copy(r, v, r->proof->exit))
                     : !expression(r, n->initializer, loan))
            break;
        const NLCheckedNodeView *recv = take(r, n->first_argument);
        if (!recv || recv->kind != NL_CHECKED_RECEIVER || recv->next_argument ||
            n->argument_count != 1 || recv->symbol != n->symbol ||
            recv->type != v->type || !n->symbol ||
            n->symbol > r->proof->exit->binding_count || r->bound[n->symbol])
            break;
        r->bound[n->symbol] = id;
        if (v->kind == NL_CHECKED_AGGREGATE) {
            const CopyEvent *e = next_event(r, id, NL_COPY_BODY_INITIALIZE);
            if (!e || e->view.binding != n->symbol ||
                e->after->bindings[n->symbol - 1].view.value !=
                    v->results[0].value ||
                e->post[0].current_value != v->results[0].value ||
                e->post[0].type != v->type ||
                r->model[e->view.field.parent].live)
                break;
            for (NLCheckedNodeId a = v->first_argument; a;) {
                const NLCheckedNodeView *member = &r->f->nodes[a - 1];
                if (e->post[member->field_index + 1].current_value !=
                    r->f->nodes[member->initializer - 1].results[0].value)
                    goto done;
                a = member->next_argument;
            }
            install(r, e->view.field.parent, e->post);
        } else if (ref_copy) {
            NLSemanticBindingView live, ended;
            NLSemanticPlaceView place;
            if (!nl_semantic_binding_view(r->proof->exit, n->symbol, &live) ||
                live.availability != NL_AVAILABLE ||
                live.value != v->results[0].value ||
                !nl_semantic_binding_view(r->proof->handoff, n->symbol,
                                          &ended) ||
                ended.availability != NL_CONSUMED ||
                ended.place != live.place ||
                !nl_semantic_place_view(r->proof->handoff, ended.place,
                                        &place) ||
                place.live)
                break;
            r->formal_ref_copied = true;
        } else if (!local_octet(r, v->type) ||
                   !scalar_as(r, n->initializer, v->type)) {
            break;
        }
        ok = true;
        break;
    }
    case NL_CHECKED_AGGREGATE: {
        if (!nl_ordinary_copy_product_type(r->proof->exit, n->type) ||
            n->argument_count != 2)
            break;
        bool indices[2] = {false, false};
        size_t count = 0;
        ok = true;
        for (NLCheckedNodeId a = n->first_argument; a;) {
            const NLCheckedNodeView *v = take(r, a);
            if (!v || v->kind != NL_CHECKED_AGGREGATE_FIELD ||
                v->field_index >= 2 || indices[v->field_index] ||
                !expression(r, v->initializer, loan) ||
                !scalar(r, v->initializer)) {
                ok = false;
                break;
            }
            indices[v->field_index] = true;
            ++count;
            a = v->next_argument;
        }
        ok = ok && count == 2;
        break;
    }
    case NL_CHECKED_STATEMENT:
        ok = expression(r, n->initializer, loan);
        break;
    case NL_CHECKED_BLOCK: {
        if (id != r->proof->view.root && (!loan || id != loan->initializer))
            break;
        size_t count = 0;
        ok = true;
        for (NLCheckedNodeId i = n->first_item; i;) {
            if (!expression(r, i, loan)) {
                ok = false;
                break;
            }
            ++count;
            i = r->f->nodes[i - 1].next_item;
        }
        ok = ok && count == n->item_count &&
             (!n->tail || expression(r, n->tail, loan));
        break;
    }
    case NL_CHECKED_LOAN_HEADER: {
        const NLCheckedNodeView *block =
            nl_checked_node_view(r->f, n->initializer);
        const NLCheckedNodeView *tail =
            block ? nl_checked_node_view(r->f, block->tail) : NULL;
        ok = n->field.present && n->loan.implicit_local &&
             n->loan.access == NL_ACCESS_WRITE && !n->loan.is_exclusive &&
             !n->loan.from_ptr && n->loan.body_nonescape_proved &&
             n->loan.normal_result_forwarded && n->loan.scope &&
             n->loan.scope <= r->proof->exit->scope_count &&
             !r->proof->exit->scopes[n->loan.scope - 1].active && block &&
             !block->terminates && tail && tail->kind == NL_CHECKED_REPLACE &&
             block->result_count == 1 && n->result_count == 1 &&
             n->results[0].value == block->results[0].value &&
             n->results[0].value == tail->results[0].value &&
             n->loan.ref_symbol && expression(r, n->initializer, n) &&
             scalar(r, id);
        break;
    }
    case NL_CHECKED_REPLACE: {
        const bool formal = r->proof->formal_write && !loan;
        if ((!loan && !formal) || n->argument_count != 2 || !scalar(r, id))
            break;
        const NLCheckedNodeView *a = take(r, n->first_argument);
        if (!a || a->kind != NL_CHECKED_IDENTIFIER ||
            (!formal && a->symbol != loan->loan.ref_symbol) ||
            a->value_use != NL_VALUE_COPIED || a->result_count != 1 ||
            !a->next_argument || !expression(r, a->next_argument, loan) ||
            !scalar(r, a->next_argument))
            break;
        const CopyEvent *e = next_event(r, id, NL_COPY_BODY_CHANGE);
        if (!e || !field_at(e->before, &n->field) ||
            (!formal && !field_at(e->before, &loan->field)) ||
            (formal ? r->proof->parameters.field.child : loan->loan.place) !=
                n->field.child ||
            (formal ? r->proof->parameters.field.child_incarnation
                    : loan->loan.incarnation) != n->field.child_incarnation ||
            !a->results[0].value ||
            a->results[0].value > e->before->value_count)
            break;
        const NLReferenceFacts ref =
            e->before->values[a->results[0].value - 1].reference;
        const NLScopeId scope =
            formal ? r->proof->loan_node.loan.scope : loan->loan.scope;
        if (!scope || scope > e->before->scope_count ||
            !e->before->scopes[scope - 1].active || !ref.writable ||
            ref.provenance != NL_PROVENANCE_VALID || !ref.readable ||
            ref.occurrence_dependency || ref.scope != scope ||
            ref.place != n->field.child ||
            ref.incarnation != n->field.child_incarnation ||
            e->view.result != n->field.old_value ||
            n->results[0].value != e->view.result ||
            e->view.incoming !=
                r->f->nodes[a->next_argument - 1].results[0].value ||
            n->field.parent_post_fact != e->post[0].current_fact ||
            n->field.child_post_fact !=
                e->post[n->field.index + 1].current_fact)
            break;
        if (formal) {
            const NLSemanticContext *entry = r->proof->entry;
            if (a->symbol != r->proof->parameters.parameters[0] &&
                !formal_ref_copy(r, a, e->before))
                break;
            const NLValueId fv =
                entry->bindings[r->proof->parameters.parameters[0] - 1]
                    .view.value;
            const NLSemanticValueView v =
                e->before->values[a->results[0].value - 1];
            if (v.type != entry->values[fv - 1].type || v.reference_count ||
                v.dependencies != NL_DEPENDENCY_FREE ||
                v.value_dependency_count ||
                memcmp(&v.reference, &entry->values[fv - 1].reference,
                       sizeof(v.reference)))
                break;
        }
        NLSemanticContext *replay = NULL;
        r->status = nl_sem_clone(e->before, &replay);
        if (r->status == NL_CHECK_OK)
            r->status = nl_fixed_change(replay, n->field.child,
                                        e->view.incoming, false);
        NLSemanticPlaceView actual[3];
        ok = r->status == NL_CHECK_OK &&
             nl_copy_trio(replay, n->field.parent, actual) &&
             same_places(actual, e->post);
        nl_semantic_destroy(replay);
        if (ok)
            install(r, n->field.parent, e->post);
        break;
    }
    case NL_CHECKED_RETURN:
        ok = n->terminates && !n->next_item &&
             expression(r, n->initializer, loan) && scalar(r, n->initializer) &&
             n->returned.type == r->proof->view.result.type &&
             n->returned.value == r->proof->view.result.value &&
             n->returned.value ==
                 r->f->nodes[n->initializer - 1].results[0].value;
        if (ok)
            r->return_operand = n->initializer;
        break;
    default:
        break;
    }
done:
    --r->depth;
    return ok;
}
static bool same_body_view(const NLCopyBodyView *a, const NLCopyBodyView *b)
{
    return a->body == b->body && a->function == b->function &&
           a->event_count == b->event_count && a->root == b->root &&
           a->result.type == b->result.type &&
           a->result.value == b->result.value && a->live_exit == b->live_exit;
}
static bool same_type_view(const NLSemanticTypeView *a,
                           const NLSemanticTypeView *b, bool learned_core)
{
    return a->kind == b->kind && a->is_copy == b->is_copy &&
           a->is_discardable == b->is_discardable && a->target == b->target &&
           a->access == b->access && a->is_exclusive == b->is_exclusive &&
           a->variant_count == b->variant_count &&
           a->field_count == b->field_count &&
           a->element_count == b->element_count &&
           ((a->layout_known == b->layout_known && a->size == b->size &&
             a->alignment == b->alignment) ||
            (learned_core && a->kind != NL_TYPE_NOMINAL &&
             a->layout_known != b->layout_known));
}

static bool same_types(const NLSemanticContext *c,
                       const NLSemanticContext *reference, bool learned_core)
{
    if (!c || !reference)
        return false;
    for (size_t i = 0;
         i < (reference->type_count < c->type_count ? reference->type_count
                                                    : c->type_count);
         ++i) {
        const NLTypeEntry *a = &c->types[i], *b = &reference->types[i];
        if (!same_type_view(&a->view, &b->view, learned_core) ||
            memcmp(a->field_types, b->field_types, sizeof(a->field_types)) ||
            memcmp(a->variant_types, b->variant_types,
                   sizeof(a->variant_types)) ||
            a->recursive_header != b->recursive_header ||
            a->nominal_family != b->nominal_family ||
            a->nominal_argument != b->nominal_argument ||
            a->incomplete != b->incomplete ||
            a->view.field_count > NL_SEMANTIC_MAX_FIELDS ||
            a->view.variant_count > NL_SEMANTIC_MAX_VARIANTS)
            return false;
        for (size_t j = 0; j < a->view.field_count; ++j)
            if (!a->field_names[j] || !b->field_names[j] ||
                strcmp(a->field_names[j], b->field_names[j]))
                return false;
    }
    return true;
}

bool nl_copy_same_types(const NLSemanticContext *c,
                        const NLSemanticContext *reference)
{
    return same_types(c, reference, false);
}

/* A core layout is installed when one arm first allocates the type. It is a
 * fact of the type, so an arm that never asked for it still agrees. */
bool nl_copy_same_arm_types(const NLSemanticContext *arm,
                            const NLSemanticContext *entry)
{
    return same_types(arm, entry, true);
}

/* Validate actual->formal substitution against the issuance-time caller
 * world, not final ended locals, equal scalars, or names as authority. */
/* M5.1: a unit call may be the sole statement of the caller's scoped body.
 * parameter_entry first authenticates this entire source-issued caller graph.
 * Still reconstruct its exact effect/order boundary here: no tail, bindings,
 * second statement, shared call, or orphan operation inside this loan. The
 * wrapper discards no Copy/ref result and cannot terminate the caller. The
 * callee's RETURN target is checked separately by the unit/IF replay proof. */
static bool unit_statement_link(const NLCopyBodyProof *p,
                                const NLCheckedFragment *caller,
                                const NLCheckedNodeView *block,
                                const NLCheckedNodeView *call)
{
    if (!p->unit_call || block->tail || block->item_count != 1 ||
        block->next_item || !block->first_item || call->next_item ||
        call->next_argument)
        return false;
    const NLCheckedNodeView *statement =
        nl_checked_node_view(caller, block->first_item);
    if (!statement || statement->kind != NL_CHECKED_STATEMENT ||
        statement->initializer != p->call || statement->type != 1 ||
        statement->result_count || statement->terminates ||
        statement->next_item || statement->tail || statement->first_item ||
        statement->item_count || statement->first_argument ||
        statement->argument_count || statement->next_argument ||
        statement->has_scalar_result || statement->has_reference_result ||
        !(p->parameters.loan < p->call &&
          p->call < p->parameters.arguments[0] &&
          p->parameters.arguments[0] < p->parameters.arguments[1] &&
          p->parameters.arguments[1] < block->first_item) ||
        statement->span.start_byte != call->span.start_byte ||
        statement->span.end_byte <= call->span.end_byte ||
        block->span.start_byte >= statement->span.start_byte ||
        block->span.end_byte <= statement->span.end_byte)
        return false;
    NLSourceView suffix;
    if (!nl_source_view(
            caller->source,
            (NLSourceSpan){call->span.end_byte, statement->span.end_byte},
            &suffix) ||
        !suffix.length || suffix.bytes[suffix.length - 1] != ';')
        return false;
    const NLCheckedNodeView *loan =
        nl_checked_node_view(caller, p->parameters.loan);
    const NLCheckedNodeId allowed[] = {
        loan->initializer, p->call, p->parameters.arguments[0],
        p->parameters.arguments[1], block->first_item};
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedNodeView *arg =
            nl_checked_node_view(caller, p->parameters.arguments[a]);
        if (!arg || arg->span.start_byte <= call->span.start_byte ||
            arg->span.end_byte >= call->span.end_byte ||
            arg->span.end_byte <= arg->span.start_byte || arg->initializer ||
            arg->first_item || arg->tail || arg->item_count ||
            arg->first_argument || arg->argument_count ||
            (a == 0 ? arg->kind != NL_CHECKED_IDENTIFIER
                    : (arg->kind != NL_CHECKED_U8_LITERAL &&
                       arg->kind != NL_CHECKED_IDENTIFIER &&
                       arg->kind != NL_CHECKED_FIELD_READ)))
            return false;
    }
    if (p->arguments[0].span.end_byte > p->arguments[1].span.start_byte)
        return false;
    for (size_t i = 0; i < caller->count; ++i) {
        const NLCheckedNodeView *n = &caller->nodes[i];
        const NLCheckedNodeId id = i + 1;
        if (n->span.start_byte >= block->span.start_byte &&
            n->span.end_byte <= block->span.end_byte) {
            bool found = false;
            for (size_t j = 0; j < sizeof(allowed) / sizeof(*allowed); ++j)
                found = found || id == allowed[j];
            if (!found)
                return false;
        }
        /* A call is executed once through this wrapper, never also through
         * a tail/argument/second item in the same source graph. */
        if (n->tail == p->call || n->first_item == p->call ||
            n->next_item == p->call || n->first_argument == p->call ||
            n->next_argument == p->call ||
            (n->initializer == p->call && id != block->first_item))
            return false;
    }
    return true;
}

/* The sealed loan block owns this entire straight-line prefix. Every new
 * local receives a live Copy of the preceding name, starting at the loan
 * binder and ending at the actual operand. No other item is skipped. */
static bool caller_ref_copies(const NLCopyBodyProof *p,
                              const NLCheckedFragment *caller,
                              const NLCheckedNodeView *loan,
                              const NLCheckedNodeView *block)
{
    const NLTypeId ref = p->parameter_types[0];
    const NLCheckedNodeView *arg = &p->arguments[0];
    const NLSemanticContext *entry = p->entry;
    if (p->unit_call || policy_writer(p) || block->tail != p->call ||
        !block->item_count || block->item_count > caller->count)
        return false;
    NLSymbolId previous = loan->loan.ref_symbol;
    size_t count = 0;
    for (NLCheckedNodeId id = block->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(caller, id);
        if (!item || ++count > block->item_count || id >= p->call ||
            item->kind != NL_CHECKED_BINDING || item->terminates ||
            item->argument_count != 1 || item->symbol <= previous ||
            item->initializer >= id ||
            (item->next_item && item->next_item <= id))
            return false;
        const NLCheckedNodeView *init =
            nl_checked_node_view(caller, item->initializer);
        const NLCheckedNodeView *receiver =
            nl_checked_node_view(caller, item->first_argument);
        NLSemanticBindingView binding;
        if (!receiver || receiver->kind != NL_CHECKED_RECEIVER ||
            receiver->symbol != item->symbol || receiver->type != ref ||
            receiver->next_argument || !write_ref_copy(entry, init, ref) ||
            init->symbol != previous ||
            !nl_semantic_binding_view(entry, receiver->symbol, &binding) ||
            binding.availability != NL_AVAILABLE || binding.type != ref ||
            binding.value != init->results[0].value)
            return false;
        previous = receiver->symbol;
        id = item->next_item;
    }
    return count == block->item_count && arg->symbol == previous &&
           write_ref_copy(entry, arg, ref);
}

static NLSymbolId caller_u8_copy(const NLSemanticContext *c,
                                 const NLCheckedNodeView *use, NLTypeId u8)
{
    NLSemanticBindingView source;
    if (!use || use->kind != NL_CHECKED_IDENTIFIER ||
        use->value_use != NL_VALUE_COPIED || use->terminates ||
        use->type != u8 || use->result_count != 1 ||
        use->results[0].type != u8 ||
        !nl_semantic_binding_view(c, use->symbol, &source) ||
        source.type != u8 || source.value == use->results[0].value ||
        !nl_copy_plain(c, source.value, u8) ||
        !nl_copy_plain(c, use->results[0].value, u8) ||
        !intrinsic(&c->values[source.value - 1],
                   &c->values[use->results[0].value - 1]))
        return 0;
    return use->symbol;
}

/* Link the finished loan result to the actual old value in the sealed
 * caller graph. The callee and its sole Change still undergo normal replay.
 * Matching scalar values alone do not identify the writer's result. */
static bool caller_old_copy_link(const NLCopyBodyProof *p,
                                 const NLCheckedFragment *caller,
                                 const NLCheckedNodeView *loan,
                                 const NLCheckedNodeView *block)
{
    const NLSemanticContext *c = nl_checked_context(caller);
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    NLSemanticScopeView scope;
    if (policy_writer(p) || !loan->field.present || loan->type != u8 ||
        block->type != u8 || !block->item_count ||
        block->item_count > caller->count ||
        !nl_semantic_scope_view(c, loan->loan.scope, &scope) || scope.active ||
        p->view.event_count != 1 || !p->first ||
        p->first->view.kind != NL_COPY_BODY_CHANGE ||
        !copy_old_result(&p->view, &p->first->view, u8))
        return false;

    bool from_writer[NL_SEMANTIC_MAX_ENTRIES + 1] = {false};
    bool seen_writer = false;
    size_t count = 0;
    for (NLCheckedNodeId i = block->first_item; i;) {
        const NLCheckedNodeView *item = nl_checked_node_view(caller, i);
        if (!item || ++count > block->item_count || i >= block->tail ||
            item->kind != NL_CHECKED_BINDING || item->terminates ||
            item->argument_count != 1 || !item->symbol ||
            item->symbol > NL_SEMANTIC_MAX_ENTRIES || item->initializer >= i ||
            (item->next_item && item->next_item <= i))
            return false;
        const NLCheckedNodeView *init =
            nl_checked_node_view(caller, item->initializer);
        const NLCheckedNodeView *receiver =
            nl_checked_node_view(caller, item->first_argument);
        NLSemanticBindingView binding;
        if (!receiver || receiver->kind != NL_CHECKED_RECEIVER ||
            receiver->symbol != item->symbol || receiver->type != u8 ||
            receiver->next_argument || !init || init->terminates ||
            init->type != u8 || init->result_count != 1 ||
            init->results[0].type != u8 ||
            !nl_semantic_binding_view(c, item->symbol, &binding) ||
            binding.type != u8 || binding.value != init->results[0].value ||
            !nl_copy_plain(c, binding.value, u8))
            return false;
        if (item->initializer == p->call) {
            if (seen_writer)
                return false;
            seen_writer = true;
            from_writer[item->symbol] = true;
        } else if (init->kind != NL_CHECKED_U8_LITERAL) {
            const NLSymbolId source = caller_u8_copy(c, init, u8);
            if (!source || source > NL_SEMANTIC_MAX_ENTRIES)
                return false;
            from_writer[item->symbol] = from_writer[source];
        }
        i = item->next_item;
    }
    const NLCheckedNodeView *tail = nl_checked_node_view(caller, block->tail);
    const NLSymbolId selected = caller_u8_copy(c, tail, u8);
    return count == block->item_count && seen_writer && selected &&
           selected <= NL_SEMANTIC_MAX_ENTRIES && from_writer[selected] &&
           block->results[0].type == u8 && loan->results[0].type == u8 &&
           block->results[0].value == tail->results[0].value &&
           loan->results[0].value == tail->results[0].value;
}

static bool parameter_entry(const NLCopyBodyProof *p,
                            const NLCheckedFragment *caller,
                            const NLCheckedNodeView *call)
{
    if (!p || !caller || !call)
        return false;
    const NLSemanticContext *entry = p->entry;
    const NLSemanticContext *current = nl_checked_context(caller);
    const NLFunctionEntry *fn = function_entry(entry, call->function);
    const NLFunctionEntry *now = function_entry(current, call->function);
    if (!fn || !now)
        return false;
    if (!p->caller_nodes || caller->source != p->caller_source ||
        caller->body_owner != p->caller_body ||
        caller->nodes != p->caller_nodes_origin ||
        caller->count != p->caller_count || caller->root != p->caller_root ||
        memcmp(caller->nodes, p->caller_nodes,
               p->caller_count * sizeof(*caller->nodes)) ||
        !same_parameters(&p->parameters, &p->issued_parameters) ||
        p->parameters.entry != p->entry ||
        p->parameters.handoff != p->handoff ||
        !nl_copy_state_matches(p->entry, &p->entry_anchor) ||
        !nl_copy_state_matches(p->handoff, &p->handoff_anchor) ||
        nl_sem_validate(p->entry) != NL_CHECK_OK ||
        nl_sem_validate(p->handoff) != NL_CHECK_OK ||
        memcmp(call, &p->call_node, sizeof(*call)) ||
        !field_at(p->entry, &p->parameters.field))
        return false;
    if (fn->count != 2 || !fn->parameters || !fn->body ||
        fn->body->count != 2 || fn->caller_effects ||
        memcmp(fn->parameters, p->parameter_types,
               sizeof(p->parameter_types)) ||
        fn->parameters[0] == 0 || fn->parameters[0] > entry->type_count ||
        call->argument_count != 2 ||
        call->first_argument != p->parameters.arguments[0] ||
        (fn->parameters[1] != nl_semantic_core_type(entry, NL_TYPE_U8) &&
         !policy_writer(p)))
        return false;
    /* The current registry entry, not only its address/signature, must still
     * select the original CHECK-issued callable. History supplies no right to
     * a replacement plan or a different result/effect/owner category. */
    if (fn->body != p->body || now->body != p->body ||
        fn->kind != NL_CHECKED_REGISTERED_CALL || now->kind != fn->kind ||
        fn->result != call->type || now->result != fn->result ||
        now->caller_effects != fn->caller_effects ||
        now->hidden_dependencies != fn->hidden_dependencies ||
        now->owner_receiver != fn->owner_receiver ||
        now->owner_producer != fn->owner_producer ||
        now->custody_recipient != fn->custody_recipient ||
        nl_checked_context(p->owner) != current ||
        p->owner->body_owner != p->body || p->owner->source != p->source ||
        p->body->source != p->source || now->count != 2 || !now->parameters ||
        memcmp(now->parameters, p->parameter_types, sizeof(p->parameter_types)))
        return false;
    const NLSemanticTypeView t = entry->types[fn->parameters[0] - 1].view;
    if (t.kind != NL_TYPE_REF ||
        t.target != nl_semantic_core_type(entry, NL_TYPE_U8) ||
        t.access != NL_ACCESS_WRITE || t.is_exclusive)
        return false;
    const NLCheckedNodeView *loan =
        nl_checked_node_view(caller, p->parameters.loan);
    if (!loan || loan->kind != NL_CHECKED_LOAN_HEADER ||
        memcmp(&loan->field, &p->parameters.field, sizeof(loan->field)) ||
        loan->loan.source != p->loan_node.loan.source ||
        loan->loan.ref_symbol != p->loan_node.loan.ref_symbol ||
        loan->loan.place != p->parameters.field.child ||
        loan->loan.incarnation != p->parameters.field.child_incarnation ||
        loan->loan.scope != p->loan_node.loan.scope || !loan->loan.scope ||
        loan->loan.scope > entry->scope_count ||
        !entry->scopes[loan->loan.scope - 1].active ||
        !loan->loan.implicit_local || loan->loan.from_ptr ||
        loan->loan.is_exclusive || loan->loan.access != NL_ACCESS_WRITE ||
        !loan->loan.body_nonescape_proved ||
        !loan->loan.normal_result_forwarded)
        return false;
    const NLCheckedNodeView *block =
        nl_checked_node_view(caller, loan->initializer);
    if (p->unit_call) {
        size_t uses = 0;
        for (size_t i = 0; i < caller->count; ++i) {
            const NLCheckedNodeView *n = &caller->nodes[i];
            uses += (n->tail == p->call) + (n->initializer == p->call) +
                    (n->first_item == p->call) + (n->next_item == p->call) +
                    (n->first_argument == p->call) +
                    (n->next_argument == p->call);
        }
        /* In either spelling, the genuine call has exactly one executing
         * parent. A wrapper plus a second tail would execute it twice. */
        if (uses != 1)
            return false;
    }
    if (!block || block->kind != NL_CHECKED_BLOCK || block->terminates ||
        block->result_count != (p->unit_call ? 0U : 1U) ||
        loan->result_count != block->result_count)
        return false;
    if (p->unit_call) {
        if (block->type != 1 || loan->type != 1 || call->type != 1 ||
            call->result_count ||
            (block->tail != p->call &&
             !unit_statement_link(p, caller, block, call)))
            return false;
    } else if (block->tail == p->call) {
        if (block->results[0].value != call->results[0].value ||
            loan->results[0].value != call->results[0].value)
            return false;
    } else if (!caller_old_copy_link(p, caller, loan, block))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *arg =
            nl_checked_node_view(caller, p->parameters.arguments[i]);
        const NLSymbolId symbol = p->parameters.parameters[i];
        if (!arg || memcmp(arg, &p->arguments[i], sizeof(*arg)) ||
            arg->result_count != 1 ||
            arg->parameter_type != fn->parameters[i] || !symbol ||
            symbol > entry->binding_count ||
            entry->bindings[symbol - 1].view.type != fn->parameters[i] ||
            entry->bindings[symbol - 1].view.value != arg->results[0].value ||
            entry->bindings[symbol - 1].view.availability != NL_AVAILABLE ||
            symbol > p->handoff->binding_count ||
            p->handoff->bindings[symbol - 1].view.availability != NL_CONSUMED ||
            !p->handoff->bindings[symbol - 1].hidden ||
            strcmp(entry->bindings[symbol - 1].name,
                   fn->body->parameter_names[i]) ||
            arg->results[0].value > entry->value_count)
            return false;
    }
    if (p->parameters.parameters[0] == p->parameters.parameters[1] ||
        p->arguments[0].kind != NL_CHECKED_IDENTIFIER ||
        (p->arguments[0].symbol != loan->loan.ref_symbol &&
         !caller_ref_copies(p, caller, loan, block)) ||
        p->arguments[0].value_use != NL_VALUE_COPIED ||
        p->arguments[0].next_argument != p->parameters.arguments[1] ||
        p->arguments[1].next_argument)
        return false;
    for (size_t i = 0; i < 2; ++i) {
        NLValueId v = p->arguments[i].results[0].value;
        if (!v || v > current->value_count ||
            !intrinsic(&entry->values[v - 1], &current->values[v - 1]))
            return false;
    }
    const NLSemanticValueView v =
        entry->values[p->arguments[0].results[0].value - 1];
    return v.type == fn->parameters[0] && !v.reference_count &&
           v.dependencies == NL_DEPENDENCY_FREE && !v.value_dependency_count &&
           !v.domain && !v.allocation_region && !v.slot_place &&
           !v.occupancy.region && v.reference.place == loan->loan.place &&
           v.reference.incarnation == loan->loan.incarnation &&
           v.reference.scope == loan->loan.scope && v.reference.readable &&
           v.reference.writable &&
           v.reference.provenance == NL_PROVENANCE_VALID &&
           !v.reference.occurrence_dependency &&
           nl_copy_plain(entry, p->arguments[1].results[0].value,
                         fn->parameters[1]);
}
static bool readonly_entry(const NLCopyBodyProof *p,
                           const NLCheckedFragment *caller,
                           const NLCheckedNodeView *call)
{
    const NLSemanticContext *e = p->entry, *c = nl_checked_context(caller);
    const NLSymbolId symbol = p->readonly_parameter;
    if (!e || !p->exit ||
        memcmp(p->exit, &p->readonly_exit_storage, sizeof(*p->exit)) ||
        memcmp(e, &p->readonly_storage, sizeof(*e)) ||
        !nl_copy_state_matches(e, &p->entry_anchor) || !symbol ||
        symbol > e->binding_count || symbol > p->exit->binding_count ||
        call->argument_count != 1 ||
        call->first_argument != p->readonly_argument || !p->caller_nodes ||
        caller->nodes != p->caller_nodes_origin ||
        caller->count != p->caller_count || caller->root != p->caller_root ||
        caller->source != p->caller_source ||
        caller->body_owner != p->caller_body ||
        memcmp(caller->nodes, p->caller_nodes,
               p->caller_count * sizeof(*p->caller_nodes)))
        return false;
    const NLFunctionEntry *issued = function_entry(e, call->function),
                          *now = function_entry(c, call->function);
    const NLCheckedNodeView *a =
        nl_checked_node_view(caller, p->readonly_argument);
    if (!issued || !now || issued->parameters != p->readonly_entry_parameters ||
        issued->count != 1 || !issued->parameters ||
        issued->parameters[0] != p->parameter_types[0] || now->count != 1 ||
        !now->parameters || now->parameters[0] != p->parameter_types[0] ||
        issued->body != p->body || now->body != p->body ||
        p->body->count != 1 ||
        p->body->parameter_names[0] != p->readonly_plan_name ||
        e->bindings[symbol - 1].name != p->readonly_name ||
        strcmp(p->readonly_name, p->readonly_plan_name) || !a ||
        memcmp(a, &p->arguments[0], sizeof(*a)) ||
        !nl_copy_plain(e, a->results[0].value, p->parameter_types[0]))
        return false;
    const NLSemanticBindingView b = e->bindings[symbol - 1].view;
    if (b.value != a->results[0].value ||
        a->parameter_type != p->parameter_types[0] || !b.place ||
        b.place > e->place_count || b.place > c->place_count ||
        !nl_copy_plain(e, b.value, p->parameter_types[0]) ||
        memcmp(&b, &p->exit->bindings[symbol - 1].view, sizeof(b)))
        return false;
    const NLSemanticPlaceView before = e->places[b.place - 1],
                              ended = p->readonly_local
                                          ? p->handoff->places[b.place - 1]
                                          : c->places[b.place - 1];
    return before.live && before.independent_root &&
           before.current_value == b.value && b.value <= p->exit->value_count &&
           nl_node_value_same(e->values[b.value - 1],
                              p->exit->values[b.value - 1]) &&
           !memcmp(&before, &p->exit->places[b.place - 1], sizeof(before)) &&
           !ended.live && !ended.current_value && !ended.current_fact &&
           ended.incarnation == before.incarnation;
}

bool nl_copy_body_local_contents(const NLCheckedFragment *caller,
                                 NLCheckedNodeId id, NLCopyLocalCall *out)
{
    const NLCopyBodyProof *p = proof_for_validation(caller, id);
    const NLCheckedNodeView *n = nl_checked_node_view(caller, id);
    if (!p || !out || !n || !local_preflight(p, caller) ||
        !readonly_entry(p, caller, n) || n->terminates ||
        n->kind != NL_CHECKED_REGISTERED_CALL || n->result_count != 1 ||
        n->function != p->view.function || !p->sealed ||
        p->owner->body_owner != p->body || p->owner->source != p->source)
        return false;
    *out = (NLCopyLocalCall){p->owner, p->readonly_parameter, p->view.function};
    return true;
}

NLCheckStatus nl_copy_body_local_validate(const NLCheckedFragment *caller,
                                          NLCheckedNodeId id)
{
    NLCopyLocalCall view;
    return nl_copy_body_local_contents(caller, id, &view)
               ? nl_checked_copy_body_validate(caller, id, NULL)
               : INVALID;
}
bool nl_copy_body_readonly_valid(const NLCheckedFragment *f)
{
    const NLCopyBodyProof *p = f ? f->copy_body : NULL;
    if (!p || !p->caller || p->caller->context != f->context ||
        p->caller->nodes != p->caller_nodes_origin ||
        p->caller->count != p->caller_count || !p->caller_nodes)
        return false;
    const NLCheckedNodeView *call =
        p && p->caller ? nl_checked_node_view(p->caller, p->call) : NULL;
    return p && p->sealed && p->owner == f && !p->formal_write &&
           p->readonly_parameter && (p->current_loop || p->current_call) &&
           call && readonly_entry(p, p->caller, call);
}

/* The ordered replay has already checked initialization, both current
 * fields and all Copy uses. Trace the actual result to a read of that
 * original using the same binding map and the issued read events. */
static bool read_field_result(const Replay *r, const NLCheckedNodeView *root,
                              const NLSemanticContext *caller)
{
    const NLCopyBodyProof *p = r->proof;
    const CopyEvent *init = p->first;
    if (p->formal_write || p->readonly_parameter || p->readonly_local ||
        p->current_loop || p->current_call || !init ||
        init->view.kind != NL_COPY_BODY_INITIALIZE ||
        !nl_h_custody_is_body(p->caller) || !nl_h_custody_is_body(r->f))
        return false;
    const NLControlExits *exits = nl_checked_control_exits(r->f);
    NLCheckedNodeId id = root->tail;
    if (root->terminates) {
        const NLControlExitView *edge = nl_control_exit_view(exits, 0);
        if (root->tail || root->result_count || !r->return_operand ||
            root->returned.type != r->u8 ||
            root->returned.value != p->view.result.value ||
            nl_control_exits_count(exits) != 1 || !edge ||
            edge->kind != NL_EXIT_RETURN || !edge->target ||
            edge->target != r->f->function_target || !edge->state ||
            edge->count != 1 || edge->values[0].type != r->u8 ||
            edge->values[0].value != p->view.result.value)
            return false;
        id = r->return_operand;
    } else if (nl_control_exits_count(exits)) {
        return false;
    }
    const NLCheckedNodeView *n = nl_checked_node_view(r->f, id);
    while (n && n->kind == NL_CHECKED_IDENTIFIER) {
        if (!n->symbol || n->symbol > p->exit->binding_count)
            return false;
        const NLCheckedNodeView *binding =
            nl_checked_node_view(r->f, r->bound[n->symbol]);
        if (!binding || binding->initializer >= id)
            return false;
        id = binding->initializer;
        n = nl_checked_node_view(r->f, id);
    }
    if (!n || n->kind != NL_CHECKED_FIELD_READ ||
        n->value_use != NL_VALUE_COPIED)
        return false;
    bool issued = false;
    for (const CopyEvent *e = init->next; e; e = e->next) {
        if (e->view.kind != NL_COPY_BODY_READ ||
            e->view.field.parent != init->view.field.parent ||
            e->view.field.base != init->view.binding)
            return false;
        issued |= e->view.node == id && e->view.result == n->results[0].value;
    }
    if (!issued)
        return false;
    /* Teardown ends the same original and both children. The dependency-free
     * scalar result itself remains valid in the caller. */
    const NLPlaceId places[] = {init->view.field.parent,
                                init->post[0].fixed_fields[0],
                                init->post[0].fixed_fields[1]};
    for (size_t i = 0; i < 3; ++i) {
        NLSemanticPlaceView ended;
        if (!nl_semantic_place_view(caller, places[i], &ended) || ended.live ||
            ended.current_fact || ended.current_value ||
            ended.incarnation != init->post[i].incarnation)
            return false;
    }
    return true;
}

typedef enum {
    COPY_REPLAY_CHANGE,
    COPY_REPLAY_POLICY,
    COPY_REPLAY_C17
} CopyReplay;

static NLCheckStatus copy_body_validate(const NLCheckedFragment *caller,
                                        NLCheckedNodeId id,
                                        const NLCopyBodyView *candidate,
                                        CopyReplay replay)
{
    if (!nl_h_unchecked_machine_only(caller))
        return INVALID;
    const bool policy = replay == COPY_REPLAY_POLICY;
    const NLCopyBodyProof *p = proof_for_validation(caller, id);
    if (!p || !caller->nodes || policy_writer(p) != policy ||
        (candidate && !same_body_view(candidate, &p->view)))
        return INVALID;
    const NLCheckedFragment *f = p->owner;
    if (p->readonly_local && !local_preflight(p, caller))
        return INVALID;
    if (!p->readonly_local && (p->readonly_parameter || p->current_call)) {
        /* Authenticate every current signature allocation BEFORE indexing a
         * current caller signature. This consumes the same current record. */
        const NLCheckedFragment *current =
            p->current_call ? nl_checked_call_body(f, p->current_call) : f;
        if (!current)
            return INVALID;
        const NLCheckStatus status = nl_linear_break_owner_validate(current);
        if (status != NL_CHECK_OK)
            return status;
    }
    const NLSemanticContext *c = nl_checked_context(caller);
    const NLCheckedNodeView *call = nl_checked_node_view(caller, id);
    const NLFunctionEntry *fn = call ? function_entry(c, call->function) : NULL;
    if (!fn || !call || call->kind != NL_CHECKED_REGISTERED_CALL ||
        !call->body_backed || call->terminates ||
        (!p->formal_write && !p->readonly_parameter &&
         (call->argument_count || call->first_argument)) ||
        call->result_count != 1 || call->function != p->view.function ||
        !call->function || call->function > c->function_count ||
        nl_checked_context(f) != c || f->body_owner != p->body ||
        f->source != p->source || f->source != p->body->source ||
        fn->body != p->body || fn->kind != NL_CHECKED_REGISTERED_CALL ||
        fn->caller_effects || fn->hidden_dependencies || fn->owner_receiver ||
        fn->owner_producer || fn->custody_recipient ||
        (!p->formal_write && !p->readonly_parameter &&
         (fn->count || p->body->count)) ||
        call->type != nl_semantic_core_type(c, NL_TYPE_U8) ||
        fn->result != call->type ||
        call->results[0].type != p->view.result.type ||
        call->results[0].value != p->view.result.value ||
        f->root != p->view.root || f->count != p->count ||
        f->nodes != p->nodes_origin || !p->nodes ||
        p->count > NL_SEMANTIC_MAX_ENTRIES ||
        memcmp(f->nodes, p->nodes, p->count * sizeof(*p->nodes)) ||
        (!policy && (f->arm_count != (p->current_loop ? 1u : 0u) ||
                     f->body_count != (p->current_call ? 1u : 0u))) ||
        (p->current_call && !nl_copy_body_forward_origin(f)) || p->pending ||
        p->exit != p->view.live_exit || !p->exit ||
        p->exit->place_count > NL_SEMANTIC_MAX_ENTRIES ||
        p->exit->binding_count > NL_SEMANTIC_MAX_ENTRIES ||
        p->exit->scope_count != p->scope_count ||
        (p->scope_count && memcmp(p->exit->scopes, p->exit_scopes,
                                  p->scope_count * sizeof(*p->exit_scopes))) ||
        c->type_count < p->exit->type_count ||
        !nl_copy_same_types(c, p->exit) || nl_sem_validate(c) != NL_CHECK_OK ||
        nl_sem_validate(p->exit) != NL_CHECK_OK)
        return INVALID;
    if (p->formal_write && (!nl_copy_same_types(p->entry, p->exit) ||
                            !nl_copy_same_types(p->handoff, p->exit) ||
                            !parameter_entry(p, caller, call)))
        return INVALID;
    if (p->readonly_parameter &&
        (p->formal_write ||
         (!p->current_loop && !p->current_call && !p->readonly_local) ||
         !readonly_entry(p, caller, call)))
        return INVALID;
    NLCopyPolicyWriter scalar_policy = {0};
    if (policy && !policy_contents(p, &scalar_policy))
        return INVALID;
    Replay r = {.proof = p,
                .f = f,
                .next = p->first,
                .policy_selection =
                    scalar_policy.selector_call ? 0 : scalar_policy.selection,
                .policy_call = scalar_policy.selector_call,
                .u8 = nl_semantic_core_type(c, NL_TYPE_U8),
                .byte = replay == COPY_REPLAY_C17 && !p->formal_write &&
                                !p->readonly_parameter && !p->readonly_local &&
                                !p->current_loop && !p->current_call
                            ? nl_semantic_core_type(c, NL_TYPE_BYTE)
                            : 0};
    r.seen = calloc(f->count + 1, sizeof(*r.seen));
    r.model = calloc(p->exit->place_count + 1, sizeof(*r.model));
    r.bound = calloc(p->exit->binding_count + 1, sizeof(*r.bound));
    NLCheckStatus status = NL_CHECK_OUT_OF_MEMORY;
    if (!r.seen || !r.model || !r.bound)
        goto done;
    status = INVALID;
    if (p->formal_write) {
        NLSemanticPlaceView initial[3];
        if (!nl_copy_trio(p->entry, p->parameters.field.parent, initial))
            goto done;
        install(&r, p->parameters.field.parent, initial);
    }
    if (!expression(&r, f->root, NULL) || r.next ||
        r.events != p->view.event_count)
        goto done;
    for (size_t i = 1; i <= f->count; ++i)
        if (!r.seen[i])
            goto done;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    if (!root || root->kind != NL_CHECKED_BLOCK)
        goto done;
    const bool ref_copied =
        r.formal_ref_copied ||
        (p->formal_write &&
         p->arguments[0].symbol != p->loan_node.loan.ref_symbol);
    if (ref_copied &&
        (r.events != 1 ||
         !local_old_tail(&r, root->terminates ? r.return_operand : root->tail)))
        goto done;
    if (!root->terminates) {
        const NLCheckedNodeView *tail = nl_checked_node_view(f, root->tail);
        if (!tail || tail->result_count != 1 ||
            tail->results[0].value != p->view.result.value ||
            root->result_count != 1 ||
            root->results[0].value != p->view.result.value)
            goto done;
        if ((p->readonly_local || policy) && !local_old_tail(&r, root->tail))
            goto done;
    }
    if ((p->current_loop || p->current_call) && !r.current_seen)
        goto done;
    bool changed = r.current_seen;
    for (const CopyEvent *e = p->first; e; e = e->next) {
        if (!nl_copy_same_types(e->after, p->exit))
            goto done;
        changed |= e->view.kind == NL_COPY_BODY_CHANGE;
        if (e->view.kind != NL_COPY_BODY_INITIALIZE)
            continue;
        NLSemanticPlaceView exit[3];
        if (!nl_copy_trio(p->exit, e->view.field.parent, exit) ||
            !modeled(&r, exit, e->view.field.parent))
            goto done;
    }
    if (changed
            ? r.octet_used
            : (replay != COPY_REPLAY_C17 || !read_field_result(&r, root, c)))
        goto done;
    for (size_t i = 0; i < p->exit->scope_count; ++i)
        if (p->exit->scopes[i].active &&
            ((!p->formal_write && !p->readonly_local) ||
             i >= p->entry->scope_count || !p->entry->scopes[i].active))
            goto done;
    if (p->readonly_local) {
        status = local_end(p);
        if (status != NL_CHECK_OK)
            goto done;
        status = INVALID;
    }
    if (p->formal_write) {
        NLSemanticPlaceView end[3];
        const NLPlaceId original = p->parameters.field.parent;
        if (!nl_copy_trio(p->exit, original, end) ||
            !modeled(&r, end, original) ||
            !nl_copy_trio(p->handoff, original, end) ||
            !modeled(&r, end, original))
            goto done;
        /* Every caller place retains its identity/state except the traced
         * root+child. Formal storage is callee-owned, not a caller change. */
        const NLPlaceId child = p->parameters.field.child;
        for (size_t i = 0; i < p->entry->place_count; ++i) {
            bool formal = false;
            for (size_t j = 0; j < 2; ++j)
                formal |= p->entry->bindings[p->parameters.parameters[j] - 1]
                              .view.place == i + 1;
            if (formal || i + 1 == original || i + 1 == child)
                continue;
            if (i >= p->handoff->place_count ||
                memcmp(&p->entry->places[i], &p->handoff->places[i],
                       sizeof(end[0])))
                goto done;
        }
        for (size_t i = 0; i < p->handoff->scope_count; ++i)
            if (p->handoff->scopes[i].active !=
                (i < p->entry->scope_count && p->entry->scopes[i].active))
                goto done;
    }
    /* Scalars keep identity/type/value after ordinary scope teardown. A
     * later caller operation cannot rewrite the issued return package. */
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        if (n->type != r.u8 || n->result_count != 1)
            continue;
        const NLValueId v = n->results[0].value;
        if (!nl_copy_plain(p->exit, v, r.u8) || !nl_copy_plain(c, v, r.u8) ||
            p->exit->values[v - 1].scalar_known !=
                c->values[v - 1].scalar_known ||
            p->exit->values[v - 1].scalar_value !=
                c->values[v - 1].scalar_value)
            goto done;
    }
    status = NL_CHECK_OK;
done:
    if (r.status != NL_CHECK_OK)
        status = r.status;
    free(r.seen);
    free(r.model);
    free(r.bound);
    return status;
}
NLCheckStatus nl_checked_copy_body_validate(const NLCheckedFragment *caller,
                                            NLCheckedNodeId id,
                                            const NLCopyBodyView *candidate)
{
    return copy_body_validate(caller, id, candidate, COPY_REPLAY_CHANGE);
}
NLCheckStatus nl_copy_body_c17_validate(const NLCheckedFragment *caller,
                                        NLCheckedNodeId id,
                                        const NLCopyBodyView *candidate)
{
    return copy_body_validate(caller, id, candidate, COPY_REPLAY_C17);
}
NLCheckStatus nl_copy_policy_writer_validate(const NLCheckedFragment *caller,
                                             NLCheckedNodeId id)
{
    return copy_body_validate(caller, id, NULL, COPY_REPLAY_POLICY);
}
NLCheckStatus
nl_checked_copy_body_event_validate(const NLCheckedFragment *caller,
                                    NLCheckedNodeId call, size_t index,
                                    const NLCopyBodyEventView *candidate)
{
    const CopyEvent *e = event_at(proof_for_validation(caller, call), index);
    if (!e || (candidate && !same_event(candidate, &e->issued)))
        return INVALID;
    return nl_checked_copy_body_validate(caller, call, NULL);
}

/* Replay the selected Copy/ref local teardown. Prefix caller places/scopes
 * are retained; ending a callee must not end the caller's scoped write loan. */
NLCheckStatus nl_copy_end_locals(NLSemanticContext *c, size_t bindings,
                                 size_t places, size_t scopes_floor)
{
    if (!c || bindings > c->binding_count || places > c->place_count ||
        scopes_floor > c->scope_count || c->domain_count || c->region_count ||
        c->occurrence_count)
        return INVALID;
    for (size_t i = bindings; i < c->binding_count; ++i) {
        NLBindingEntry *b = &c->bindings[i];
        if (b->hidden)
            continue;
        if (b->view.availability == NL_AVAILABLE) {
            if (!b->view.type || b->view.type > c->type_count ||
                !c->types[b->view.type - 1].view.is_copy ||
                !c->types[b->view.type - 1].view.is_discardable)
                return INVALID;
            NLCheckStatus s =
                nl_fixed_end_dependencies(c, b->view.place, bindings);
            if (s != NL_CHECK_OK)
                return s;
            nl_fixed_detach(c, b->view.place);
            nl_sem_end_value(c, b->view.value);
            NLSemanticPlaceView *place = &c->places[b->view.place - 1];
            place->live = false;
            place->current_value = place->current_fact =
                place->governing_domain = 0;
            b->view.availability = NL_CONSUMED;
        }
        b->hidden = true;
    }
    return nl_sem_function_exit(c, scopes_floor, places);
}
NLCheckStatus nl_copy_unit_entry_validate(const NLCheckedFragment *f)
{
    const NLCopyBodyProof *p = f ? f->copy_body : NULL;
    const NLCheckedNodeView *call =
        p ? nl_checked_node_view(p->caller, p->call) : NULL;
    if (!p || !p->unit_call || !p->formal_write || !p->sealed ||
        p->owner != f || proof_for_validation(p->caller, p->call) != p ||
        !call || !parameter_entry(p, p->caller, call))
        return INVALID;
    return NL_CHECK_OK;
}
bool nl_checked_copy_unit_view(const NLCheckedFragment *caller,
                               NLCheckedNodeId id, NLCopyUnitView *out)
{
    const NLCopyBodyProof *p = proof_for_observation(caller, id);
    if (!p || !p->unit_call || !out || !p->normal_end)
        return false;
    *out = (NLCopyUnitView){.parameters = p->parameters,
                            .body = p->owner,
                            .conditional = p->conditional,
                            .normal_end = p->normal_end,
                            .postcall = p->handoff,
                            .function = p->view.function};
    return true;
}
/* Rewalk the complete caller-independent callee prefix. Each value is read
 * in the actual IF-entry world; equal IDs in its forks are irrelevant. The
 * only effectful node here is the separately replay-validated IF. */
typedef struct {
    const NLCheckedFragment *f;
    const NLSemanticContext *world;
    NLCheckedNodeId conditional;
    bool *seen;
    NLValueId *bound;
    size_t depth;
} UnitPrefix;
static bool unit_prefix_walk(UnitPrefix *r, NLCheckedNodeId id)
{
    if (!id || id > r->f->count || r->seen[id] ||
        ++r->depth > NL_SEMANTIC_MAX_DEPTH) {
        if (id && id <= r->f->count && !r->seen[id])
            --r->depth;
        return false;
    }
    r->seen[id] = true;
    const NLCheckedNodeView *n = &r->f->nodes[id - 1];
    const NLSemanticContext *c = r->world;
    bool ok = false;
    if (id == r->conditional) {
        ok = unit_prefix_walk(r, n->initializer);
        /* Common replay subtree has already passed its own full graph walk. */
        for (size_t i = 0; ok && i < r->f->count; ++i) {
            const NLCheckedNodeView *a = &r->f->nodes[i];
            if (i + 1 != id && a->span.start_byte >= n->span.start_byte &&
                a->span.end_byte <= n->span.end_byte)
                r->seen[i + 1] = true;
        }
    } else if (n->kind == NL_CHECKED_BLOCK && id == r->f->root) {
        size_t count = 0;
        ok = !n->terminates && n->type == 1 && !n->result_count;
        for (NLCheckedNodeId item = n->first_item; ok && item;) {
            ok = unit_prefix_walk(r, item);
            ++count;
            if (!ok)
                break;
            item = r->f->nodes[item - 1].next_item;
        }
        ok = ok && count == n->item_count && unit_prefix_walk(r, n->tail);
    } else if (n->kind == NL_CHECKED_STATEMENT) {
        ok = n->initializer == r->conditional &&
             unit_prefix_walk(r, n->initializer);
    } else if (n->kind == NL_CHECKED_UNIT) {
        ok = n->type == 1 && !n->result_count;
    } else if (n->kind == NL_CHECKED_BINDING) {
        if (n->symbol && n->symbol <= c->binding_count &&
            !r->bound[n->symbol] && n->argument_count == 1 &&
            unit_prefix_walk(r, n->initializer)) {
            const NLCheckedNodeView *value =
                nl_checked_node_view(r->f, n->initializer);
            const NLCheckedNodeView *recv =
                nl_checked_node_view(r->f, n->first_argument);
            ok = recv && !r->seen[n->first_argument] &&
                 recv->kind == NL_CHECKED_RECEIVER &&
                 recv->symbol == n->symbol && !recv->next_argument &&
                 recv->type == value->type && value->result_count == 1 &&
                 value->type == nl_semantic_core_type(c, NL_TYPE_USIZE) &&
                 c->bindings[n->symbol - 1].view.value ==
                     value->results[0].value;
            if (ok) {
                r->seen[n->first_argument] = true;
                r->bound[n->symbol] = value->results[0].value;
            }
        }
    } else if (n->kind == NL_CHECKED_USIZE_LITERAL ||
               n->kind == NL_CHECKED_IDENTIFIER ||
               n->kind == NL_CHECKED_USIZE_LESS_THAN ||
               n->kind == NL_CHECKED_USIZE_EQUALITY) {
        const bool comparison = n->kind == NL_CHECKED_USIZE_LESS_THAN ||
                                n->kind == NL_CHECKED_USIZE_EQUALITY;
        NLTypeId type =
            nl_semantic_core_type(c, comparison ? NL_TYPE_BOOL : NL_TYPE_USIZE);
        if (n->type == type && n->result_count == 1 &&
            n->results[0].type == type &&
            nl_copy_plain(c, n->results[0].value, type)) {
            NLSemanticValueView value = c->values[n->results[0].value - 1];
            if (n->kind == NL_CHECKED_USIZE_LITERAL) {
                ok = n->has_scalar_result && n->scalar_result.known &&
                     n->scalar_result.type == type && value.scalar_known &&
                     value.scalar_value == n->scalar_result.value;
            } else if (n->kind == NL_CHECKED_IDENTIFIER) {
                NLValueId origin = n->symbol && n->symbol <= c->binding_count
                                       ? r->bound[n->symbol]
                                       : 0;
                ok = origin && n->value_use == NL_VALUE_COPIED &&
                     intrinsic(&value, &c->values[origin - 1]);
            } else {
                const NLCheckedNodeView *a =
                    nl_checked_node_view(r->f, n->first_argument);
                const NLCheckedNodeView *b =
                    a ? nl_checked_node_view(r->f, a->next_argument) : NULL;
                ok = n->argument_count == 2 && a && b && !b->next_argument &&
                     a->type == nl_semantic_core_type(c, NL_TYPE_USIZE) &&
                     b->type == a->type &&
                     unit_prefix_walk(r, n->first_argument) &&
                     unit_prefix_walk(r, a->next_argument);
                if (ok) {
                    NLSemanticValueView left =
                                            c->values[a->results[0].value - 1],
                                        right =
                                            c->values[b->results[0].value - 1];
                    ok = left.scalar_known && right.scalar_known &&
                         value.scalar_known &&
                         value.scalar_value ==
                             (size_t)(n->kind == NL_CHECKED_USIZE_EQUALITY
                                          ? left.scalar_value ==
                                                right.scalar_value
                                          : left.scalar_value <
                                                right.scalar_value);
                }
            }
        }
    }
    --r->depth;
    return ok;
}
static NLCheckStatus unit_prefix_field_validate(const NLCopyBodyProof *p,
                                                const NLIfFieldView *field)
{
    UnitPrefix r = {
        .f = p->owner, .world = field->entry, .conditional = p->conditional};
    r.seen = calloc(r.f->count + 1, sizeof(*r.seen));
    r.bound = calloc(r.world->binding_count + 1, sizeof(*r.bound));
    NLCheckStatus s = NL_CHECK_OUT_OF_MEMORY;
    if (r.seen && r.bound) {
        s = unit_prefix_walk(&r, r.f->root) ? NL_CHECK_OK : INVALID;
        for (size_t i = 1; s == NL_CHECK_OK && i <= r.f->count; ++i)
            if (!r.seen[i])
                s = INVALID;
    }
    free(r.seen);
    free(r.bound);
    return s;
}
static NLCheckStatus unit_prefix_validate(const NLCopyBodyProof *p,
                                          const NLIfReturnView *returned)
{
    return unit_prefix_field_validate(p, &returned->field);
}
NLCheckStatus nl_checked_copy_unit_validate(const NLCheckedFragment *caller,
                                            NLCheckedNodeId id,
                                            const NLCopyUnitView *candidate)
{
    if (!nl_h_unchecked_machine_only(caller))
        return INVALID;
    const NLCopyBodyProof *p = proof_for_validation(caller, id);
    if (!p || !p->unit_call)
        return INVALID;
    NLCopyUnitView v;
    if (!nl_checked_copy_unit_view(caller, id, &v) ||
        (candidate &&
         (candidate->body != v.body ||
          candidate->conditional != v.conditional ||
          candidate->normal_end != v.normal_end ||
          candidate->postcall != v.postcall ||
          candidate->function != v.function ||
          !same_parameters(&candidate->parameters, &v.parameters))))
        return INVALID;
    const NLCheckedFragment *f = p->owner;
    const NLCheckedNodeView *call = nl_checked_node_view(caller, id);
    const NLFunctionEntry *fn = function_entry(p->entry, v.function);
    if (!fn || !call || call->kind != NL_CHECKED_REGISTERED_CALL ||
        !call->body_backed || call->terminates || call->type != 1 ||
        call->result_count || call->function != v.function || !v.function ||
        v.function > p->entry->function_count || fn->result != 1 ||
        fn->body != p->body || f->source != p->source ||
        f->body_owner != p->body || p->source != p->body->source ||
        f->count != p->count || f->nodes != p->nodes_origin || !p->nodes ||
        memcmp(f->nodes, p->nodes, p->count * sizeof(*p->nodes)) ||
        f->root != p->view.root || f->body_count || f->arm_count != 2 ||
        !nl_copy_state_matches(p->normal_end, &p->normal_end_anchor) ||
        nl_copy_unit_entry_validate(f) != NL_CHECK_OK)
        return INVALID;
    NLIfReturnView returned = {0};
    NLIfFieldView field;
    const bool two_normal = nl_if_call_two_normal_view(f, &field);
    if (!two_normal) {
        if (!nl_checked_if_return_view(f, p->conditional, &returned))
            return INVALID;
        field = returned.field;
    }
    if (field.conditional != p->conditional ||
        field.root != v.parameters.field.parent ||
        field.child != v.parameters.field.child ||
        field.index != v.parameters.field.index)
        return INVALID;
    const NLCheckedNodeView *loan =
        nl_checked_node_view(caller, v.parameters.loan);
    if (!loan || !loan->loan.scope ||
        loan->loan.scope > caller->context->scope_count ||
        caller->context->scopes[loan->loan.scope - 1].active)
        return INVALID;
    /* Caller-visible readback uses the conservative postcall facts, not
     * either arm's numeric IDs. Stop at the next actual mutation. */
    size_t stop = SIZE_MAX;
    for (size_t i = 0; i < caller->count; ++i) {
        const NLCheckedNodeView *n = &caller->nodes[i];
        if (n->span.start_byte >= loan->span.end_byte &&
            (n->kind == NL_CHECKED_REPLACE ||
             n->kind == NL_CHECKED_REGISTERED_CALL ||
             n->kind == NL_CHECKED_IF) &&
            n->span.start_byte < stop)
            stop = n->span.start_byte;
    }
    for (size_t i = 0; i < caller->count; ++i) {
        const NLCheckedNodeView *n = &caller->nodes[i];
        if (n->kind != NL_CHECKED_FIELD_READ ||
            n->field.parent != v.parameters.field.parent ||
            n->span.start_byte < loan->span.end_byte ||
            n->span.start_byte >= stop)
            continue;
        if (!field_at(p->handoff, &n->field) || n->result_count != 1 ||
            !nl_copy_plain(caller->context, n->results[0].value, n->type) ||
            !intrinsic(&caller->context->values[n->results[0].value - 1],
                       &p->handoff->values[n->field.old_value - 1]))
            return INVALID;
    }
    NLCheckStatus s =
        two_normal
            ? nl_checked_if_field_validate(f, p->conditional, &field)
            : nl_checked_if_return_validate(f, p->conditional, &returned);
    if (s != NL_CHECK_OK)
        return s;
    s = two_normal ? unit_prefix_field_validate(p, &field)
                   : unit_prefix_validate(p, &returned);
    if (s != NL_CHECK_OK || !p->exit || p->pending)
        return s == NL_CHECK_OK ? INVALID : s;
    NLSemanticPlaceView a[3], b[3];
    if (!nl_copy_trio(p->exit, v.parameters.field.parent, a) ||
        !nl_copy_trio(field.post, v.parameters.field.parent, b) ||
        memcmp(a, b, sizeof(a)))
        return INVALID;
    NLSemanticContext *replay = NULL;
    s = nl_sem_clone(p->exit, &replay);
    if (s == NL_CHECK_OK)
        s = nl_copy_end_locals(replay, p->binding_floor, p->place_floor,
                               p->scope_floor);
    if (s == NL_CHECK_OK &&
        !nl_copy_state_matches(replay, &p->normal_end_anchor))
        s = INVALID;
    if (s == NL_CHECK_OK && !two_normal) {
        NLValueId value = 0;
        s = nl_fixed_change_dependencies(replay, v.parameters.field.child, 0);
        if (s == NL_CHECK_OK)
            s = nl_sem_new_value(
                replay,
                (NLSemanticValueView){
                    .type = nl_semantic_core_type(replay, NL_TYPE_U8)},
                &value);
        if (s == NL_CHECK_OK)
            s = nl_fixed_change(replay, v.parameters.field.child, value, false);
        for (size_t j = 0; s == NL_CHECK_OK && j < replay->binding_count; ++j)
            if (replay->bindings[j].view.place == v.parameters.field.parent &&
                replay->bindings[j].view.availability == NL_AVAILABLE)
                replay->bindings[j].view.value =
                    replay->places[v.parameters.field.parent - 1].current_value;
    }
    if (s == NL_CHECK_OK && !nl_copy_state_matches(replay, &p->handoff_anchor))
        s = INVALID;
    nl_semantic_destroy(replay);
    return s;
}
