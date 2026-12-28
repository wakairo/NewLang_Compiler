#include "division_usize_internal.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "if_field_internal.h"
#include "integer_guard_internal.h"
#include "scalar_comparison_internal.h"
#include "unchecked_ref_internal.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define INVALID NL_CHECK_ANALYSIS_PRECISION_LIMIT
static NLIfFieldProof *find(const NLCheckedFragment *f, NLCheckedNodeId id)
{
    for (NLIfFieldProof *p = f ? f->if_fields : NULL; p; p = p->next)
        if (p->view.conditional == id && p->owner == f)
            return p;
    return NULL;
}
static NLIfFieldProof *parent(const NLCheckedFragment *f)
{
    NLIfFieldProof *p = f ? find(f->if_parent, f->if_parent_node) : NULL;
    if (p && f->if_arm_index < 2 && p->arms[f->if_arm_index] == f)
        return p;
    for (p = f ? f->if_fields : NULL; p; p = p->next)
        if (p->replaying)
            return p;
    return NULL;
}
static size_t track(const NLIfFieldProof *p, const NLCheckedFragment *f)
{
    return f == p->owner ? 2 : f->if_arm_index;
}
static NLIfFieldArm *stream(NLIfFieldProof *p, size_t a)
{
    return a == 2 ? &p->replay : &p->view.arms[a];
}
static const NLSemanticPlaceView *copy_root(const NLSemanticContext *c,
                                            NLPlaceId root)
{
    if (!c || !root || root > c->place_count)
        return NULL;
    const NLSemanticPlaceView *r = &c->places[root - 1];
    if (!r->live || !r->independent_root || !r->implicit_local ||
        r->parent_aggregate || r->parent_sum || r->governing_domain ||
        r->placement.region || !r->current_fact ||
        !nl_ordinary_copy_product_type(c, r->type) ||
        r->fixed_field_count != c->types[r->type - 1].view.field_count ||
        !nl_ordinary_copy_package(c, r->type, r->current_value, root, 0))
        return NULL;
    return r;
}

/* Compare current places within one replay, whose snapshots share the
 * same identity space. The ordinary fixed validator checks place/package
 * correspondence in each snapshot before this comparison is used. */
static bool same_tree(const NLSemanticContext *a, const NLSemanticContext *b,
                      NLPlaceId place, size_t depth)
{
    if (!place || place > a->place_count || place > b->place_count ||
        depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    const NLSemanticPlaceView *x = &a->places[place - 1];
    const NLSemanticPlaceView *y = &b->places[place - 1];
    if (memcmp(x, y, sizeof(*x)) ||
        !nl_list_holds(x->fixed_fields, x->fixed_field_count) ||
        !x->current_value || x->current_value > a->value_count ||
        y->current_value > b->value_count ||
        !nl_node_value_same(a->values[x->current_value - 1],
                            b->values[y->current_value - 1]))
        return false;
    for (size_t i = 0; i < x->fixed_field_count; ++i)
        if (!same_tree(a, b, x->fixed_fields[i], depth + 1))
            return false;
    return true;
}
static size_t target_index(const NLIfFieldProof *p, NLPlaceId root,
                           NLPlaceId child)
{
    for (size_t i = 0; i < p->target_count; ++i)
        if (p->targets[i].root == root && p->targets[i].child == child)
            return i;
    return SIZE_MAX;
}
static bool target_root(const NLIfFieldProof *p, NLPlaceId root)
{
    for (size_t i = 0; i < p->target_count; ++i)
        if (p->targets[i].root == root)
            return true;
    return false;
}
static bool target_place(const NLIfFieldProof *p, NLPlaceId place)
{
    if (!place || place > p->entry->place_count)
        return false;
    for (size_t i = 0; i < p->target_count; ++i)
        if (nl_fixed_overlap(p->entry, p->targets[i].child, place))
            return true;
    return false;
}
static bool same_targets(const NLIfFieldProof *p, const NLSemanticContext *a,
                         const NLSemanticContext *b, NLPlaceId except)
{
    for (size_t i = 0; i < p->target_count; ++i) {
        const NLPlaceId root = p->targets[i].root;
        if (root != except && !same_tree(a, b, root, 0))
            return false;
    }
    return true;
}
static NLCheckStatus append_target(NLIfFieldProof *p, NLPlaceId root,
                                   NLPlaceId child)
{
    if (p->target_count == NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_RESOURCE_LIMIT;
    if (p->target_count == p->target_capacity) {
        const size_t capacity = p->target_capacity ? p->target_capacity * 2 : 2;
        NLIfFieldTarget *targets =
            realloc(p->targets, capacity * sizeof(*p->targets));
        if (!targets)
            return NL_CHECK_OUT_OF_MEMORY;
        p->targets = targets;
        p->target_capacity = capacity;
    }
    p->targets[p->target_count++] =
        (NLIfFieldTarget){.root = root, .child = child};
    return NL_CHECK_OK;
}
/* Frees the worlds that a proof keeps, and what it knows of them. */
static void drop_worlds(NLIfFieldProof *p)
{
    nl_semantic_destroy(p->entry);
    nl_semantic_destroy(p->post);
    p->entry = p->post = NULL;
    nl_copy_state_destroy(&p->entry_anchor);
    nl_copy_state_destroy(&p->post_anchor);
    for (size_t a = 0; a < 2; ++a) {
        nl_semantic_destroy(p->exits[a].live);
        nl_copy_state_destroy(&p->exits[a].live_anchor);
        nl_copy_state_destroy(&p->exits[a].ended_anchor);
        nl_copy_state_destroy(&p->arm_anchor[a]);
        p->exits[a] = (NLIfFieldExit){0};
    }
    for (size_t a = 0; a < 3; ++a) {
        nl_semantic_destroy(p->pending[a]);
        p->pending[a] = NULL;
        while (p->first[a]) {
            NLIfFieldTrace *e = p->first[a];
            p->first[a] = e->next;
            nl_semantic_destroy(e->before);
            nl_semantic_destroy(e->after);
            nl_copy_state_destroy(&e->pre_anchor);
            nl_copy_state_destroy(&e->post_anchor);
            free(e);
        }
        p->last[a] = NULL;
    }
}
static void destroy(NLCheckedFragment *f)
{
    while (f->if_fields) {
        NLIfFieldProof *p = f->if_fields;
        f->if_fields = p->next;
        drop_worlds(p);
        free(p->nodes[0]);
        free(p->nodes[1]);
        free(p->targets);
        free(p->parent_nodes);
        free(p);
    }
}
/* The choice has ended. Without a complete proof of it, nothing reads these
 * worlds again. The empty record stays, as a call asks for the only choice. */
void nl_if_field_close(NLCheckedFragment *f, NLCheckedNodeId id)
{
    NLIfFieldProof *p = find(f, id);
    if (p && !p->complete) {
        drop_worlds(p);
        p->arms[0] = p->arms[1] = NULL;
        p->ready = false;
        p->view = p->issued = (NLIfFieldView){.conditional = id};
        p->return_view = p->return_issued = (NLIfReturnView){0};
    }
}
NLCheckStatus nl_if_field_prepare(NLCheckedFragment *f, NLCheckedNodeId id,
                                  const NLSemanticContext *c)
{
    bool eligible = false;
    for (size_t i = 1; i <= c->place_count; ++i)
        if (copy_root(c, i)) {
            eligible = true;
            break;
        }
    if (!eligible)
        return NL_CHECK_OK;
    NLIfFieldProof *p = calloc(1, sizeof(*p));
    if (!p)
        return NL_CHECK_OUT_OF_MEMORY;
    p->owner = f;
    p->source = f->source;
    p->body = f->body_owner;
    p->view.conditional = id;
    p->view.condition = nl_checked_node_view(f, id)->initializer;
    p->next = f->if_fields;
    f->if_fields = p;
    f->destroy_if_fields = destroy;
    NLCheckStatus s = nl_sem_clone(c, &p->entry);
    if (s == NL_CHECK_OK)
        s = nl_copy_state_anchor(c, &p->entry_anchor);
    p->view.entry = p->entry;
    return s;
}
NLCheckStatus nl_if_field_fork(NLCheckedFragment *f, NLCheckedNodeId id,
                               size_t a, NLCheckedFragment *arm)
{
    NLIfFieldProof *p = find(f, id);
    if (!p)
        return NL_CHECK_OK;
    if (a >= 2 || p->arms[a] ||
        !nl_copy_state_matches(arm->context, &p->entry_anchor))
        return NL_CHECK_INTERNAL_ERROR;
    p->arms[a] = arm;
    p->view.arms[a].artifact = arm;
    p->view.arms[a].world = arm->context;
    return NL_CHECK_OK;
}
NLCheckStatus nl_if_field_before(NLCheckedFragment *f, NLCheckedNodeId id,
                                 const NLSemanticContext *c)
{
    NLIfFieldProof *p = parent(f);
    if (!p)
        return NL_CHECK_OK;
    /* This trace follows a Change by the old value it returns. A store
     * returns none, so the ordinary join answers for the whole choice. */
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    if (!n || n->kind != NL_CHECKED_REPLACE) {
        p->untraced = true;
        return NL_CHECK_OK;
    }
    /* Source primitive has not published its field yet. Capture any field
     * Change; planning later rejects foreign/non-nominal target histories. */
    size_t a = track(p, f);
    if (p->pending[a])
        return NL_CHECK_INTERNAL_ERROR;
    p->pending_node[a] = id;
    return nl_sem_clone(c, &p->pending[a]);
}
NLCheckStatus nl_if_field_event(NLCheckedFragment *f, NLCheckedNodeId id,
                                const NLSemanticContext *c)
{
    NLIfFieldProof *p = parent(f);
    if (!p)
        return NL_CHECK_OK;
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    if (!n || !n->field.present)
        return NL_CHECK_OK;
    if (n->kind != NL_CHECKED_REPLACE && n->kind != NL_CHECKED_FIELD_READ)
        return NL_CHECK_OK;
    const size_t a = track(p, f);
    if (stream(p, a)->event_count >= NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_RESOURCE_LIMIT;
    NLIfFieldTrace *e = calloc(1, sizeof(*e));
    if (!e)
        return NL_CHECK_OUT_OF_MEMORY;
    if (p->last[a])
        p->last[a]->next = e;
    else
        p->first[a] = e;
    p->last[a] = e;
    ++stream(p, a)->event_count;
    e->origin = f;
    e->stream_index = a;
    e->view = (NLIfFieldEvent){.node = id,
                               .change = n->kind == NL_CHECKED_REPLACE,
                               .field = n->field,
                               .result = n->results[0].value};
    if (e->view.change) {
        if (!p->pending[a] || p->pending_node[a] != id)
            return NL_CHECK_INTERNAL_ERROR;
        e->before = p->pending[a];
        p->pending[a] = NULL;
        const NLCheckedNodeView *arg =
            nl_checked_node_view(f, n->first_argument);
        const NLCheckedNodeView *value =
            arg ? nl_checked_node_view(f, arg->next_argument) : NULL;
        if (!value || value->result_count != 1)
            return NL_CHECK_INTERNAL_ERROR;
        e->view.incoming = value->results[0].value;
        ++stream(p, a)->change_count;
    }
    NLCheckStatus s = nl_sem_clone(c, &e->after);
    if (s == NL_CHECK_OK)
        s = nl_copy_state_anchor(c, &e->post_anchor);
    if (s == NL_CHECK_OK && e->before)
        s = nl_copy_state_anchor(e->before, &e->pre_anchor);
    e->view.before = e->before;
    e->view.after = e->after;
    e->issued = e->view;
    return s;
}
static bool frame_state(const NLIfFieldProof *p, const NLSemanticContext *after,
                        bool before_return)
{
    const NLSemanticContext *e = p->entry;
    if (after->place_count < e->place_count ||
        after->binding_count < e->binding_count ||
        after->scope_count < e->scope_count ||
        after->domain_count != e->domain_count ||
        after->region_count != e->region_count ||
        after->occurrence_count != e->occurrence_count)
        return false;
    for (size_t i = 0; i < e->place_count; ++i) {
        NLSemanticPlaceView a = e->places[i], b = after->places[i];
        if (target_place(p, i + 1)) {
            b.current_fact = a.current_fact;
            b.current_value = a.current_value;
        }
        if (memcmp(&a, &b, sizeof(a)))
            return false;
    }
    for (size_t i = 0; i < e->binding_count; ++i) {
        const NLBindingEntry *a = &e->bindings[i], *b = &after->bindings[i];
        const NLPlaceId place = a->view.place;
        const NLValueId value = target_root(p, place)
                                    ? after->places[place - 1].current_value
                                    : a->view.value;
        if (a->hidden != b->hidden || strcmp(a->name, b->name) ||
            a->view.availability != b->view.availability ||
            a->view.type != b->view.type || place != b->view.place ||
            value != b->view.value)
            return false;
    }
    for (size_t i = 0; i < e->scope_count; ++i)
        if (memcmp(&e->scopes[i], &after->scopes[i], sizeof(e->scopes[i])))
            return false;
    for (size_t i = e->scope_count; i < after->scope_count; ++i)
        if (after->scopes[i].active)
            return false;
    for (size_t i = e->place_count; i < after->place_count; ++i)
        if (after->places[i].live &&
            (!before_return ||
             !after->types[after->places[i].type - 1].view.is_copy ||
             !after->types[after->places[i].type - 1].view.is_discardable))
            return false;
    for (size_t i = 0; i < e->domain_count; ++i)
        if (memcmp(&e->domains[i], &after->domains[i], sizeof(e->domains[i])))
            return false;
    for (size_t i = 0; i < e->region_count; ++i)
        if (memcmp(&e->regions[i].view, &after->regions[i].view,
                   sizeof(e->regions[i].view)) ||
            !nl_raw_same_bytes(&e->regions[i], &after->regions[i]))
            return false;
    return true;
}
static bool frame(const NLIfFieldProof *p, const NLSemanticContext *after)
{
    return frame_state(p, after, false);
}

static bool describe_targets(NLIfFieldProof *p, bool legacy_pair)
{
    const NLSemanticContext *c = p->entry;
    if (!p->target_count)
        return false;
    for (size_t i = 0; i < p->target_count; ++i) {
        NLIfFieldTarget *target = &p->targets[i];
        const NLSemanticPlaceView *root = copy_root(c, target->root);
        NLSemanticPlaceView pair[3];
        if (!root || !target->child || target->child > c->place_count ||
            (legacy_pair && !nl_copy_trio(c, target->root, pair)))
            return false;
        const NLSemanticPlaceView *child = &c->places[target->child - 1];
        target->index = child->parent_field_index;
        if (!nl_fixed_live(c, target->child) ||
            child->parent_aggregate != target->root ||
            target->index >= root->fixed_field_count ||
            root->fixed_fields[target->index] != target->child ||
            !nl_ordinary_copy_member_type(c, child->type))
            return false;
        target->incarnation = root->incarnation;
        target->child_incarnation = child->incarnation;
        target->nominal = root->type;
        for (size_t j = 0; j < c->binding_count; ++j)
            if (!c->bindings[j].hidden &&
                c->bindings[j].view.place == target->root)
                target->base = j + 1;
        if (!target->base)
            return false;
    }
    const NLIfFieldTarget *first = &p->targets[0];
    p->view.root = first->root;
    p->view.child = first->child;
    p->view.index = first->index;
    p->view.incarnation = first->incarnation;
    p->view.child_incarnation = first->child_incarnation;
    p->view.nominal = first->nominal;
    p->view.base = first->base;
    /* Keep the historical observation of the unique untouched sibling
     * where it exists. Full products live in the issued edge worlds. */
    const NLSemanticPlaceView *root = &c->places[first->root - 1];
    if (root->fixed_field_count == 2) {
        const NLPlaceId sibling = root->fixed_fields[1 - first->index];
        if (target_index(p, first->root, sibling) == SIZE_MAX)
            p->view.sibling = sibling;
    }
    return true;
}

static bool registered_formal(const NLIfFieldProof *p, NLSymbolId symbol)
{
    if (!p->body || symbol <= p->binding_floor ||
        symbol > p->entry->binding_count)
        return false;
    const size_t position = symbol - p->binding_floor - 1;
    const NLBindingEntry *binding = &p->entry->bindings[symbol - 1];
    return position < p->body->count && !binding->hidden && binding->name &&
           p->body->parameter_names[position] &&
           !strcmp(binding->name, p->body->parameter_names[position]);
}

static NLCheckStatus collect_targets(NLIfFieldProof *p, size_t tracks,
                                     bool ordinary)
{
    const NLSemanticContext *c = p->entry;
    p->target_count = 0;
    for (size_t a = 0; a < tracks; ++a) {
        for (NLIfFieldTrace *e = p->first[a]; e; e = e->next) {
            if (!e->view.change)
                continue;
            const NLPlaceId root = e->view.field.parent;
            const NLPlaceId child = e->view.field.child;
            size_t index = target_index(p, root, child);
            if (index == SIZE_MAX) {
                if (!ordinary && p->target_count)
                    return INVALID;
                index = p->target_count;
                NLCheckStatus s = append_target(p, root, child);
                if (s != NL_CHECK_OK)
                    return s;
            }
            if (!ordinary || root > p->place_floor)
                continue;
            const NLCheckedNodeView *change =
                nl_checked_node_view(e->origin, e->view.node);
            const NLCheckedNodeView *ref =
                change ? nl_checked_node_view(e->origin, change->first_argument)
                       : NULL;
            NLIfFieldTarget *target = &p->targets[index];
            if (!child || child > c->place_count ||
                nl_ordinary_copy_product_type(c, c->places[child - 1].type) ||
                !change || change->kind != NL_CHECKED_REPLACE || !ref ||
                ref->kind != NL_CHECKED_IDENTIFIER ||
                !registered_formal(p, ref->symbol) ||
                (target->formal && target->formal != ref->symbol))
                return INVALID;
            target->formal = ref->symbol;
        }
    }
    if (!describe_targets(p, !ordinary))
        return INVALID;
    for (size_t i = 0; i < p->target_count; ++i)
        for (size_t j = 0; j < i; ++j)
            if (p->targets[i].formal &&
                p->targets[i].formal == p->targets[j].formal)
                return INVALID;
    return NL_CHECK_OK;
}
/* Each snapshot is captured at the actual source operation. Preserve the
 * original span of the frame across all non-Change work, including a Return
 * edge with no events. A changed root in the exit is insufficient on its own.
 */
static bool trace_frame(const NLIfFieldProof *p, size_t track,
                        const NLSemanticContext *end)
{
    const NLSemanticContext *model = p->entry;
    for (const NLIfFieldTrace *e = p->first[track]; e; e = e->next) {
        if (e->view.change) {
            if (target_index(p, e->view.field.parent, e->view.field.child) ==
                    SIZE_MAX ||
                !same_targets(p, e->before, model, 0) ||
                !same_targets(p, e->after, model, e->view.field.parent))
                return false;
        } else if (!same_targets(p, e->after, model, 0)) {
            return false;
        }
        model = e->after;
    }
    return same_targets(p, end, model, 0);
}

static bool ordinary_target_layouts(const NLIfFieldProof *p)
{
    for (size_t i = 0; i < p->target_count; ++i) {
        NLSemanticTypeView type;
        if (!nl_semantic_type_view(p->entry, p->targets[i].nominal, &type) ||
            !type.layout_known)
            return false;
    }
    return true;
}

static bool caller_formals(const NLIfFieldProof *p)
{
    for (size_t i = 0; i < p->target_count; ++i)
        if (!p->targets[i].formal)
            return false;
    return p->target_count != 0;
}

static bool has_formal_target(const NLIfFieldProof *p)
{
    for (size_t i = 0; i < p->target_count; ++i)
        if (p->targets[i].formal)
            return true;
    return false;
}

static bool all_return_profile(const NLIfFieldProof *p)
{
    if (!caller_formals(p))
        return false;
    if (ordinary_target_layouts(p))
        return true;

    /* The exact H+T unit registers T through the older no-layout route.
     * Its bounded Change profile is separate from §16.4 ordinary products. */
    if (p->target_count > 2 ||
        (p->target_count == 2 && p->targets[0].root == p->targets[1].root))
        return false;
    for (size_t a = 0; a < 2; ++a) {
        const NLIfFieldArm *arm = &p->view.arms[a];
        if (!arm->change_count || arm->event_count != arm->change_count)
            return false;
    }
    return true;
}

static bool mixed_return_profile(const NLIfFieldProof *p)
{
    return ordinary_target_layouts(p) ||
           (p->target_count == 1 && p->replay.change_count);
}

static NLCheckStatus replay_arm(const NLIfFieldProof *, size_t, bool, NLTypeId,
                                bool);
static bool exit_matches(const NLIfFieldProof *, size_t,
                         const NLControlExitView *, NLCheckedResult);

NLCheckStatus nl_if_field_plan(NLCheckedFragment *f, NLCheckedNodeId id,
                               const NLSemanticContext *c, NLPlaceId *out)
{
    *out = 0;
    NLIfFieldProof *p = find(f, id);
    if (!p)
        return NL_CHECK_OK;
    const NLCheckedNodeView *choice = nl_checked_node_view(f, id);
    const bool all_return = choice && choice->normal_arms == 0;
    if (!choice || p->untraced || (choice->normal_arms != 2 && !all_return))
        return NL_CHECK_OK;
    for (size_t a = 0; a < 2; ++a) {
        if (!p->arms[a] || p->pending[a])
            return NL_CHECK_OK;
        if (all_return && (!p->exits[a].live || !p->exits[a].node))
            return NL_CHECK_OK;
    }
    const NLCheckStatus collected = collect_targets(p, 2, all_return);
    if (collected != NL_CHECK_OK)
        return collected == INVALID ? NL_CHECK_OK : collected;
    if (all_return && !all_return_profile(p))
        return NL_CHECK_OK;
    for (size_t a = 0; a < 2; ++a) {
        const NLSemanticContext *after =
            all_return ? p->exits[a].live : p->arms[a]->context;
        if (!frame_state(p, after, all_return) || !trace_frame(p, a, after))
            return NL_CHECK_OK;
        for (size_t i = 0; i < p->target_count; ++i)
            if (!copy_root(after, p->targets[i].root))
                return NL_CHECK_OK;
    }
    /* The common world is still exactly the source-issued entry. */
    if (!nl_copy_state_matches(c, &p->entry_anchor))
        return NL_CHECK_INTERNAL_ERROR;
    if (all_return) {
        size_t next = 0;
        for (size_t a = 0; a < 2; ++a) {
            /* The IfField trace holds one explicit Return per source arm. */
            if (!nl_h_custody_consume_arm_exits(f, id, a, p->arms[a], &next) ||
                next != a + 1)
                return NL_CHECK_OK;
        }
        if (next != nl_control_exits_count(f->exits))
            return NL_CHECK_OK;
        const NLCheckedNodeView *left =
            nl_checked_node_view(p->arms[0], p->arms[0]->root);
        if (!left || !left->returned.type)
            return NL_CHECK_OK;
        /* The caller can use the ordinary function exits when these arms
         * cannot be replayed as an IfField proof. Test the same owned arm
         * semantics as the consumer before committing a structural join. */
        for (size_t a = 0; a < 2; ++a) {
            const NLCheckStatus status =
                replay_arm(p, a, true, left->returned.type, false);
            if (status != NL_CHECK_OK)
                return status == INVALID ? NL_CHECK_OK : status;
        }
        p->return_exit_count = next;
    }
    p->ready = true;
    p->all_return = all_return;
    *out = p->targets[0].root;
    return NL_CHECK_OK;
}
static NLCheckStatus structural_join(NLSemanticContext *c, NLPlaceId child)
{
    if (!child || child > c->place_count)
        return INVALID;
    const NLTypeId type = c->places[child - 1].type;
    if (!nl_ordinary_copy_member_type(c, type) ||
        nl_ordinary_copy_product_type(c, type))
        return INVALID;
    NLCheckStatus s = nl_fixed_change_dependencies(c, child, 0);
    if (s != NL_CHECK_OK)
        return s;
    NLValueId value = 0;
    s = nl_sem_new_value(c, (NLSemanticValueView){.type = type}, &value);
    return s == NL_CHECK_OK ? nl_fixed_change(c, child, value, false) : s;
}
bool nl_if_field_join_place(const NLCheckedFragment *f, NLPlaceId primary,
                            NLPlaceId place)
{
    if (!f || !primary || !place)
        return false;
    for (const NLIfFieldProof *p = f->if_fields; p; p = p->next) {
        if (!p->ready || !p->target_count || p->targets[0].root != primary ||
            place > p->entry->place_count)
            continue;
        if (target_place(p, place))
            return true;
    }
    return false;
}
NLCheckStatus nl_if_field_commit(NLCheckedFragment *f, NLCheckedNodeId id,
                                 NLSemanticContext *c)
{
    NLIfFieldProof *p = find(f, id);
    if (!p || !p->ready)
        return NL_CHECK_INTERNAL_ERROR;
    for (size_t i = 0; i < p->target_count; ++i) {
        NLCheckStatus s = structural_join(c, p->targets[i].child);
        if (s != NL_CHECK_OK)
            return s;
        for (size_t j = 0; j < c->binding_count; ++j)
            if (c->bindings[j].view.place == p->targets[i].root &&
                c->bindings[j].view.availability == NL_AVAILABLE)
                c->bindings[j].view.value =
                    c->places[p->targets[i].root - 1].current_value;
    }
    return NL_CHECK_OK;
}
NLCheckStatus nl_if_field_finish(NLCheckedFragment *f, NLCheckedNodeId id,
                                 const NLSemanticContext *c)
{
    NLIfFieldProof *p = find(f, id);
    if (!p || !p->ready)
        return NL_CHECK_OK;
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    p->view.result = n->terminates     ? n->returned
                     : n->result_count ? n->results[0]
                                       : (NLCheckedResult){.type = n->type};
    NLCheckStatus s = nl_sem_clone(c, &p->post);
    if (s == NL_CHECK_OK)
        s = nl_copy_state_anchor(c, &p->post_anchor);
    for (size_t a = 0; s == NL_CHECK_OK && a < 2; ++a)
        s = nl_copy_state_anchor(p->arms[a]->context, &p->arm_anchor[a]);
    p->view.post = p->post;
    p->issued = p->view;
    p->complete = s == NL_CHECK_OK;
    return s;
}
NLCheckStatus nl_if_field_seal(NLCheckedFragment *f)
{
    for (NLIfFieldProof *p = f->if_fields; p; p = p->next) {
        if (!p->complete)
            continue;
        for (size_t a = 0; a < 2; ++a) {
            const NLCheckedFragment *arm = p->arms[a];
            p->nodes[a] = malloc(arm->count * sizeof(*arm->nodes));
            if (!p->nodes[a])
                return NL_CHECK_OUT_OF_MEMORY;
            memcpy(p->nodes[a], arm->nodes, arm->count * sizeof(*arm->nodes));
            p->node_origin[a] = arm->nodes;
            p->count[a] = arm->count;
            p->arm_root[a] = arm->root;
        }
        p->parent_nodes = malloc(f->count * sizeof(*f->nodes));
        if (!p->parent_nodes)
            return NL_CHECK_OUT_OF_MEMORY;
        memcpy(p->parent_nodes, f->nodes, f->count * sizeof(*f->nodes));
        p->parent_count = f->count;
        p->parent_origin = f->nodes;
        p->parent_root = f->root;
        p->sealed = true;
    }
    return NL_CHECK_OK;
}
bool nl_checked_if_field_view(const NLCheckedFragment *f, NLCheckedNodeId id,
                              NLIfFieldView *out)
{
    const NLIfFieldProof *p = find(f, id);
    if (!p || !p->sealed || p->one_normal || !out)
        return false;
    *out = p->view;
    return true;
}
static NLIfFieldTrace *event_at(const NLIfFieldProof *p, size_t a, size_t index)
{
    if (!p || a >= 3 ||
        index >= (a == 2 ? p->replay.event_count : p->view.arms[a].event_count))
        return NULL;
    NLIfFieldTrace *e = p->first[a];
    while (e && index--)
        e = e->next;
    return e;
}
bool nl_checked_if_field_event(const NLCheckedFragment *f, NLCheckedNodeId id,
                               size_t a, size_t i, NLIfFieldEvent *out)
{
    const NLIfFieldProof *p = find(f, id);
    const NLIfFieldTrace *e = event_at(p, a, i);
    if (!p || !p->sealed || p->one_normal || a >= 2 || !e || !out)
        return false;
    *out = e->view;
    return true;
}
static bool same_view(const NLIfFieldView *a, const NLIfFieldView *b)
{
    return !memcmp(a, b, sizeof(*a));
}
static bool same_event(const NLIfFieldEvent *a, const NLIfFieldEvent *b)
{
    return !memcmp(a, b, sizeof(*a));
}
static bool intrinsic(NLSemanticValueView a, NLSemanticValueView b)
{
    return a.type == b.type && a.scalar_known == b.scalar_known &&
           a.scalar_value == b.scalar_value;
}
static bool field_at(const NLSemanticContext *c, const NLCheckedField *f)
{
    const NLSemanticPlaceView *root = copy_root(c, f->parent);
    if (!f->present || !f->dependency_compatible || !root ||
        f->index >= root->fixed_field_count ||
        f->child != root->fixed_fields[f->index] ||
        !nl_fixed_live(c, f->child) || !f->base || f->base > c->binding_count ||
        c->bindings[f->base - 1].view.place != f->parent)
        return false;
    const NLSemanticPlaceView *child = &c->places[f->child - 1];
    return child->parent_aggregate == f->parent &&
           child->parent_field_index == f->index && f->nominal == root->type &&
           f->type == child->type &&
           f->parent_incarnation == root->incarnation &&
           f->child_incarnation == child->incarnation &&
           f->parent_fact == root->current_fact &&
           f->child_fact == child->current_fact &&
           f->old_value == child->current_value && !f->payload_occurrence &&
           !f->post_payload_occurrence;
}
typedef struct {
    const NLIfFieldProof *p;
    const NLCheckedFragment *f;
    const NLSemanticContext *world;
    bool terminal, returned;
    NLCheckedResult returned_result;
    size_t arm, events, changes, depth;
    bool *seen;
    NLCheckedNodeId *bound;
    NLIfFieldTrace *next;
    const NLSemanticContext *model;
    NLCheckStatus status;
} Replay;
static const NLCheckedNodeView *take(Replay *r, NLCheckedNodeId id)
{
    if (!id || id > r->f->count || r->seen[id])
        return NULL;
    r->seen[id] = true;
    return &r->f->nodes[id - 1];
}
static bool scalar(Replay *r, const NLCheckedNodeView *n)
{
    return n && !n->terminates && n->result_count == 1 &&
           n->results[0].type == n->type && n->type != 1 &&
           nl_ordinary_copy_member_type(r->world, n->type) &&
           nl_copy_plain(r->world, n->results[0].value, n->type);
}
static bool scalar_literal(Replay *r, const NLCheckedNodeView *n,
                           NLSemanticTypeKind kind)
{
    if (!scalar(r, n) || n->type != nl_semantic_core_type(r->world, kind) ||
        !n->has_scalar_result || !n->scalar_result.known ||
        (kind == NL_TYPE_U8 && n->scalar_result.value > UINT8_MAX))
        return false;
    const NLSemanticValueView v = r->world->values[n->results[0].value - 1];
    return v.scalar_known && v.scalar_value == n->scalar_result.value;
}
static const NLIfFieldTrace *event(Replay *r, NLCheckedNodeId id, bool change)
{
    NLIfFieldTrace *e = r->next;
    if (!e || e->origin != r->f || e->stream_index != r->arm ||
        e->view.node != id || e->view.change != change ||
        !same_event(&e->view, &e->issued) || e->view.before != e->before ||
        e->view.after != e->after ||
        !nl_copy_state_matches(e->after, &e->post_anchor) ||
        (change && !nl_copy_state_matches(e->before, &e->pre_anchor)) ||
        !nl_copy_same_types(e->after, r->world) ||
        (change && !nl_copy_same_types(e->before, r->world)) ||
        nl_sem_validate(e->after) != NL_CHECK_OK ||
        (change && nl_sem_validate(e->before) != NL_CHECK_OK) ||
        !same_targets(r->p, change ? e->before : e->after, r->model, 0))
        return NULL;
    r->next = e->next;
    ++r->events;
    if (change)
        ++r->changes;
    return e;
}

static bool walk(Replay *, NLCheckedNodeId, const NLCheckedNodeView *loan);

bool nl_if_field_scalar_operation(NLCheckedKind kind)
{
    return nl_checked_usize_comparison_kind(kind) ||
           kind == NL_CHECKED_USIZE_ADDITION ||
           kind == NL_CHECKED_USIZE_SUBTRACTION ||
           kind == NL_CHECKED_USIZE_MULTIPLICATION ||
           kind == NL_CHECKED_USIZE_DIVISION ||
           kind == NL_CHECKED_USIZE_REMAINDER;
}

static bool replay_usize_operation(Replay *r, NLCheckedNodeId id,
                                   const NLCheckedNodeView *node,
                                   const NLCheckedNodeView *loan)
{
    const NLIfFieldProof *p = r->p;
    /* The enclosing field or Return validator owns the edge custody check.
     * The legacy no-layout profile retains its narrower replay. */
    if (!ordinary_target_layouts(p))
        return false;
    const NLSemanticContext *c = r->world;
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    NLCheckedUsizeOperands operands;
    if (!scalar(r, node) ||
        !nl_checked_usize_operands(r->f, id, node, usize, &operands))
        return false;
    const NLCheckedNodeView *left = operands.left, *right = operands.right;
    if (!scalar(r, left) || !scalar(r, right) ||
        node->results[0].value <= left->results[0].value ||
        node->results[0].value <= right->results[0].value ||
        !walk(r, node->first_argument, loan) ||
        !walk(r, left->next_argument, loan))
        return false;
    if (!nl_checked_usize_comparison_kind(node->kind))
        return nl_usize_replay_arithmetic_valid(r->f, id, c, r->p->owner);

    return nl_checked_usize_comparison_result(
        r->f->source, node, operands, nl_semantic_core_type(c, NL_TYPE_BOOL),
        &c->values[left->results[0].value - 1],
        &c->values[right->results[0].value - 1],
        &c->values[node->results[0].value - 1]);
}

static bool walk(Replay *r, NLCheckedNodeId id, const NLCheckedNodeView *loan)
{
    if (++r->depth > NL_SEMANTIC_MAX_DEPTH) {
        --r->depth;
        return false;
    }
    const NLCheckedNodeView *n = take(r, id);
    bool ok = false;
    if (!n)
        goto done;
    const NLSemanticContext *c = r->world;
    switch (n->kind) {
    case NL_CHECKED_IF_ARM:
        ok = id == r->f->root && n->terminates == r->terminal &&
             walk(r, n->initializer, NULL);
        break;
    case NL_CHECKED_UNIT:
        ok = n->type == 1 && !n->result_count;
        break;
    case NL_CHECKED_U8_LITERAL:
        ok = scalar_literal(r, n, NL_TYPE_U8);
        break;
    case NL_CHECKED_USIZE_LITERAL:
        ok = scalar_literal(r, n, NL_TYPE_USIZE);
        break;
    case NL_CHECKED_IDENTIFIER: {
        if (!scalar(r, n) || n->value_use != NL_VALUE_COPIED || !n->symbol ||
            n->symbol > c->binding_count)
            break;
        NLValueId origin = 0;
        if (n->symbol <= r->p->entry->binding_count)
            origin = r->p->entry->bindings[n->symbol - 1].view.value;
        else if (r->bound[n->symbol]) {
            const NLCheckedNodeView *b = &r->f->nodes[r->bound[n->symbol] - 1];
            const NLCheckedNodeView *v = &r->f->nodes[b->initializer - 1];
            if (v->result_count == 1)
                origin = v->results[0].value;
        }
        ok = origin && origin <= c->value_count &&
             intrinsic(c->values[origin - 1],
                       c->values[n->results[0].value - 1]);
        break;
    }
    case NL_CHECKED_FIELD_READ: {
        const NLIfFieldTrace *e = event(r, id, false);
        ok = scalar(r, n) && e && target_root(r->p, e->view.field.parent) &&
             !memcmp(&n->field, &e->view.field, sizeof(n->field)) &&
             n->field.access == NL_ACCESS_READ &&
             field_at(e->after, &n->field) &&
             e->view.result == n->results[0].value &&
             e->view.result != n->field.old_value &&
             intrinsic(e->after->values[e->view.result - 1],
                       e->after->values[n->field.old_value - 1]);
        break;
    }
    case NL_CHECKED_BINDING: {
        if (n->argument_count != 1 || !n->symbol ||
            n->symbol > c->binding_count || r->bound[n->symbol] ||
            !walk(r, n->initializer, loan) ||
            !scalar(r, &r->f->nodes[n->initializer - 1]))
            break;
        const NLCheckedNodeView *recv = take(r, n->first_argument);
        ok = recv && recv->kind == NL_CHECKED_RECEIVER &&
             recv->symbol == n->symbol &&
             recv->type == r->f->nodes[n->initializer - 1].type &&
             !recv->next_argument;
        if (ok)
            r->bound[n->symbol] = id;
        break;
    }
    case NL_CHECKED_STATEMENT:
        ok = walk(r, n->initializer, loan);
        break;
    case NL_CHECKED_RETURN:
        ok = r->terminal && !r->returned && n->terminates &&
             id == r->p->exits[r->arm].node && walk(r, n->initializer, NULL);
        if (ok) {
            const NLCheckedNodeView *operand =
                nl_checked_node_view(r->f, n->initializer);
            ok = operand && operand->type == n->returned.type &&
                 (n->returned.type == 1
                      ? !operand->result_count && !n->returned.value
                      : scalar(r, operand) &&
                            n->returned.value == operand->results[0].value);
        }
        if (ok) {
            r->returned = true;
            r->returned_result = n->returned;
        }
        break;
    case NL_CHECKED_BLOCK: {
        if (n->terminates && !r->terminal)
            break;
        size_t count = 0;
        ok = true;
        for (NLCheckedNodeId item = n->first_item; item;) {
            if (r->returned || !walk(r, item, loan)) {
                ok = false;
                break;
            }
            ++count;
            item = r->f->nodes[item - 1].next_item;
        }
        ok = ok && count == n->item_count &&
             (!n->tail || (!r->returned && walk(r, n->tail, loan)));
        break;
    }
    case NL_CHECKED_LOAN_HEADER: {
        const NLCheckedNodeView *body =
            nl_checked_node_view(r->f, n->initializer);
        const NLPlaceId child = n->field.child;
        const size_t target =
            target_index(r->p, n->field.parent, n->field.child);
        const NLIfFieldTarget *selected =
            target < r->p->target_count ? &r->p->targets[target] : NULL;
        ok =
            selected && n->field.present && child == selected->child &&
            n->field.parent == selected->root &&
            n->field.index == selected->index &&
            n->field.parent_fact ==
                r->model->places[selected->root - 1].current_fact &&
            n->field.child_fact == r->model->places[child - 1].current_fact &&
            n->loan.implicit_local && n->loan.access == NL_ACCESS_WRITE &&
            !n->loan.is_exclusive && !n->loan.from_ptr &&
            n->loan.source == selected->base && n->loan.ref_symbol &&
            n->loan.place == child &&
            n->loan.incarnation == selected->child_incarnation &&
            n->loan.scope > r->p->entry->scope_count &&
            n->loan.scope <= c->scope_count &&
            !c->scopes[n->loan.scope - 1].active &&
            n->loan.body_nonescape_proved && n->loan.normal_result_forwarded &&
            body && body->kind == NL_CHECKED_BLOCK &&
            body->result_count == n->result_count && n->result_count <= 1 &&
            (!n->result_count ||
             (scalar(r, n) && n->results[0].value == body->results[0].value)) &&
            walk(r, n->initializer, n);
        break;
    }
    case NL_CHECKED_REPLACE: {
        const NLCopyBodyProof *cp = r->p->owner->copy_body;
        if (!scalar(r, n) || n->argument_count != 2)
            break;
        const size_t target =
            target_index(r->p, n->field.parent, n->field.child);
        const NLIfFieldTarget *selected =
            target < r->p->target_count ? &r->p->targets[target] : NULL;
        if (!selected)
            break;
        const bool ordinary_formal = !loan && selected->formal;
        const bool issued_formal =
            !loan && !ordinary_formal && cp && cp->unit_call;
        if (!loan && !ordinary_formal && !issued_formal)
            break;
        const NLCheckedNodeView *ref = take(r, n->first_argument);
        const NLSymbolId symbol = issued_formal ? cp->parameters.parameters[0]
                                  : ordinary_formal ? selected->formal
                                                    : loan->loan.ref_symbol;
        if (!ref || ref->kind != NL_CHECKED_IDENTIFIER ||
            ref->symbol != symbol || ref->value_use != NL_VALUE_COPIED ||
            ref->result_count != 1 || !ref->next_argument ||
            !walk(r, ref->next_argument, loan))
            break;
        const NLCheckedNodeView *incoming =
            &r->f->nodes[ref->next_argument - 1];
        const NLIfFieldTrace *e = event(r, id, true);
        if (!e || !scalar(r, incoming) || !field_at(e->before, &n->field) ||
            memcmp(&n->field, &e->view.field, sizeof(n->field)) ||
            n->field.parent != selected->root ||
            n->field.child != selected->child ||
            n->field.index != selected->index ||
            e->view.result != n->field.old_value ||
            e->view.result != n->results[0].value ||
            e->view.incoming != incoming->results[0].value ||
            n->field.new_value != e->view.incoming ||
            e->view.incoming > e->before->value_count ||
            !intrinsic(e->before->values[e->view.incoming - 1],
                       c->values[incoming->results[0].value - 1]) ||
            !intrinsic(e->before->values[n->field.old_value - 1],
                       c->values[n->results[0].value - 1]) ||
            !ref->results[0].value ||
            ref->results[0].value > e->before->value_count)
            break;
        const NLSemanticValueView v =
            e->before->values[ref->results[0].value - 1];
        if (!v.type || v.type > e->before->type_count)
            break;
        const NLSemanticTypeView t = e->before->types[v.type - 1].view;
        const NLScopeId scope = issued_formal     ? cp->loan_node.loan.scope
                                : ordinary_formal ? v.reference.scope
                                                  : loan->loan.scope;
        if (t.kind != NL_TYPE_REF || t.access != NL_ACCESS_WRITE ||
            t.is_exclusive || t.target != n->type || v.reference_count ||
            v.dependencies != NL_DEPENDENCY_FREE || v.value_dependency_count ||
            v.reference.place != n->field.child ||
            v.reference.incarnation != n->field.child_incarnation ||
            !v.reference.readable || !v.reference.writable ||
            v.reference.provenance != NL_PROVENANCE_VALID ||
            v.reference.occurrence_dependency || v.reference.scope != scope ||
            !scope || scope > e->before->scope_count ||
            !e->before->scopes[scope - 1].active)
            break;
        if (ordinary_formal) {
            const NLSemanticContext *entry = r->p->entry;
            if (symbol != selected->formal ||
                !registered_formal(r->p, symbol) ||
                entry->bindings[symbol - 1].view.availability != NL_AVAILABLE ||
                entry->bindings[symbol - 1].view.type != v.type ||
                !entry->bindings[symbol - 1].view.value ||
                entry->bindings[symbol - 1].view.value > entry->value_count ||
                entry->bindings[symbol - 1].view.value ==
                    ref->results[0].value) {
                break;
            }
            const NLSemanticValueView original =
                entry->values[entry->bindings[symbol - 1].view.value - 1];
            if (original.type != v.type || original.reference_count ||
                original.dependencies != NL_DEPENDENCY_FREE ||
                original.value_dependency_count ||
                memcmp(&original.reference, &v.reference, sizeof(v.reference)))
                break;
        }
        NLSemanticContext *replay = NULL;
        r->status = nl_sem_clone(e->before, &replay);
        if (r->status == NL_CHECK_OK)
            r->status = nl_fixed_change_dependencies(replay, n->field.child, 0);
        if (r->status == NL_CHECK_OK)
            r->status = nl_fixed_change(replay, n->field.child,
                                        e->view.incoming, false);
        ok = r->status == NL_CHECK_OK &&
             same_tree(replay, e->after, selected->root, 0) &&
             same_targets(r->p, e->after, r->model, selected->root) &&
             n->field.parent_post_fact ==
                 e->after->places[selected->root - 1].current_fact &&
             n->field.child_post_fact ==
                 e->after->places[selected->child - 1].current_fact;
        if (ok)
            r->model = e->after;
        nl_semantic_destroy(replay);
        break;
    }
    default:
        ok = nl_if_field_scalar_operation(n->kind) &&
             replay_usize_operation(r, id, n, loan);
        break;
    }
done:
    --r->depth;
    return ok;
}
static bool exit_matches(const NLIfFieldProof *p, size_t arm,
                         const NLControlExitView *edge, NLCheckedResult value)
{
    const NLIfFieldExit *exit = &p->exits[arm];
    return edge && exit->target == p->owner->function_target &&
           edge->kind == NL_EXIT_RETURN && edge->target == exit->target &&
           edge->count == 1 && edge->values[0].type == value.type &&
           edge->values[0].value == value.value &&
           nl_copy_state_matches(
               nl_control_state_context((NLControlState *)edge->state),
               &exit->ended_anchor);
}
static NLCheckStatus close_exit(const NLIfFieldProof *p, size_t arm)
{
    const NLIfFieldExit *exit = &p->exits[arm];
    NLSemanticContext *c = NULL;
    NLCheckStatus s = nl_sem_clone(exit->live, &c);
    if (s == NL_CHECK_OK)
        s = nl_copy_end_locals(c, p->binding_floor, p->place_floor,
                               p->scope_floor);
    if (s == NL_CHECK_OK && !nl_copy_state_matches(c, &exit->ended_anchor))
        s = INVALID;
    nl_semantic_destroy(c);
    return s;
}
static NLCheckStatus replay_arm(const NLIfFieldProof *p, size_t a,
                                bool all_return, NLTypeId result_type,
                                bool result_value)
{
    const NLCheckedFragment *f = p->arms[a];
    if (!f)
        return INVALID;
    const NLIfFieldExit *checkpoint = &p->exits[a];
    const NLSemanticContext *world = all_return ? checkpoint->live : f->context;
    if (f->context != p->view.arms[a].world || f->if_parent != p->owner ||
        f->if_parent_node != p->view.conditional || f->if_arm_index != a ||
        f->source != p->source || !f->nodes ||
        !nl_copy_same_types(f->context, p->entry) ||
        nl_sem_validate(f->context) != NL_CHECK_OK || !world ||
        !frame_state(p, world, all_return))
        return INVALID;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    const NLControlExitView *exit =
        all_return ? nl_control_exit_view(f->exits, 0) : NULL;
    const NLSemanticContext *exit_world =
        exit ? nl_control_state_context((NLControlState *)exit->state) : NULL;
    if (!root || root->kind != NL_CHECKED_IF_ARM ||
        root->terminates != all_return ||
        nl_control_exits_count(f->exits) != (all_return ? 1U : 0U) ||
        (all_return &&
         (!nl_control_exits_only_return(f->exits, p->owner->function_target) ||
          !exit_matches(p, a, exit, root->returned) ||
          exit->state != checkpoint->state || !exit_world ||
          checkpoint->ended != f->context ||
          !nl_copy_state_matches(f->context, &checkpoint->ended_anchor) ||
          !nl_copy_state_matches(world, &checkpoint->live_anchor) ||
          !nl_copy_same_types(world, f->context) ||
          nl_sem_validate(world) != NL_CHECK_OK ||
          nl_sem_validate(exit_world) != NL_CHECK_OK ||
          exit->values[0].type != root->returned.type ||
          exit->values[0].value != root->returned.value)) ||
        nl_control_exits_count(f->loop_returns) || f->arm_count ||
        f->body_count || f->branch_value_prefix != p->entry->value_count ||
        f->branch_fact_prefix != p->entry->last_value_fact)
        return INVALID;
    Replay r = {.p = p,
                .f = f,
                .world = world,
                .model = p->entry,
                .terminal = all_return,
                .arm = a,
                .next = p->first[a]};
    r.seen = calloc(f->count + 1, sizeof(*r.seen));
    r.bound = calloc(world->binding_count + 1, sizeof(*r.bound));
    NLCheckStatus s = NL_CHECK_OUT_OF_MEMORY;
    if (!r.seen || !r.bound)
        goto done;
    s = INVALID;
    if (!walk(&r, f->root, NULL) || r.next ||
        r.events != p->view.arms[a].event_count ||
        r.changes != p->view.arms[a].change_count ||
        !same_targets(p, world, r.model, 0))
        goto done;
    for (size_t i = 1; i <= f->count; ++i)
        if (!r.seen[i])
            goto done;
    if (all_return) {
        if (!r.returned || root->result_count ||
            root->returned.type != r.returned_result.type ||
            root->returned.value != r.returned_result.value ||
            root->returned.type != result_type ||
            (root->returned.type != 1 &&
             !nl_ordinary_copy_package(f->context, root->returned.type,
                                       root->returned.value, 0, 0)))
            goto done;
    } else {
        if (root->type != result_type ||
            root->result_count != (result_value ? 1 : 0))
            goto done;
        if (root->result_count && !scalar(&r, root))
            goto done;
    }
    s = all_return ? close_exit(p, a) : NL_CHECK_OK;
done:
    if (r.status != NL_CHECK_OK)
        s = r.status;
    free(r.seen);
    free(r.bound);
    return s;
}
static NLCheckStatus validate_arm(const NLIfFieldProof *p, size_t a)
{
    const NLCheckedFragment *f = p->arms[a];
    if (!f || f->root != p->arm_root[a] || f->nodes != p->node_origin[a] ||
        f->count != p->count[a] || !p->nodes[a] || !f->nodes ||
        memcmp(f->nodes, p->nodes[a], f->count * sizeof(*f->nodes)) ||
        !nl_copy_state_matches(f->context, &p->arm_anchor[a]))
        return INVALID;
    return replay_arm(p, a, p->all_return, p->view.result.type,
                      p->view.result.value != 0);
}
/* Verify direct, subsequent reads until another source operation may change
 * memory. The immutable caller graph authenticates order and source origin;
 * the immediate join checkpoint supplies the exact current facts/packages. */
static bool readback(const NLIfFieldProof *p)
{
    const NLCheckedFragment *f = p->owner;
    const NLCheckedNodeView *choice =
        nl_checked_node_view(f, p->view.conditional);
    size_t stop = SIZE_MAX;
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        if (n->span.start_byte >= choice->span.end_byte &&
            (n->kind == NL_CHECKED_REPLACE ||
             n->kind == NL_CHECKED_REGISTERED_CALL ||
             n->kind == NL_CHECKED_IF) &&
            n->span.start_byte < stop)
            stop = n->span.start_byte;
    }
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        if (n->kind != NL_CHECKED_FIELD_READ ||
            !target_root(p, n->field.parent) ||
            n->span.start_byte < choice->span.end_byte ||
            n->span.start_byte >= stop)
            continue;
        if (!field_at(p->post, &n->field) ||
            n->field.access != NL_ACCESS_READ || n->result_count != 1 ||
            !nl_copy_plain(f->context, n->results[0].value, n->type) ||
            !intrinsic(f->context->values[n->results[0].value - 1],
                       p->post->values[n->field.old_value - 1]))
            return false;
    }
    if (p->view.result.value &&
        (!nl_copy_plain(f->context, p->view.result.value,
                        p->view.result.type) ||
         !intrinsic(f->context->values[p->view.result.value - 1],
                    p->post->values[p->view.result.value - 1])))
        return false;
    return true;
}
/* Derive the joined bounds again from the sealed result of each arm. */
static NLScalarBounds joined_bounds(const NLIfFieldProof *p)
{
    NLSemanticTypeView type;
    const NLIntegerType *integer =
        nl_semantic_type_view(p->entry, p->view.result.type, &type)
            ? nl_integer_kind(type.kind)
            : NULL;
    NLSemanticValueView values[2];
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedNodeView *arm =
            nl_checked_node_view(p->arms[a], p->arm_root[a]);
        const NLValueId value = p->all_return       ? arm->returned.value
                                : arm->result_count ? arm->results[0].value
                                                    : 0;
        if (!nl_semantic_value_view(p->arms[a]->context, value, &values[a]))
            return (NLScalarBounds){0};
    }
    return integer ? nl_integer_join_bounds(integer, values[0], values[1])
                   : (NLScalarBounds){0};
}
NLCheckStatus nl_checked_if_field_validate(const NLCheckedFragment *f,
                                           NLCheckedNodeId id,
                                           const NLIfFieldView *candidate)
{
    if (!nl_h_unchecked_machine_only(f))
        return INVALID;
    const NLIfFieldProof *p = find(f, id);
    if (!p || p->one_normal || !p->sealed || !p->complete || !p->ready ||
        !same_view(&p->view, &p->issued) ||
        (candidate && !same_view(candidate, &p->issued)) ||
        f->source != p->source || f->body_owner != p->body ||
        f->nodes != p->parent_origin || !f->nodes ||
        f->root != p->parent_root || f->count != p->parent_count ||
        !p->parent_nodes ||
        memcmp(f->nodes, p->parent_nodes, f->count * sizeof(*f->nodes)) ||
        p->entry != p->view.entry || p->post != p->view.post ||
        !nl_copy_state_matches(p->entry, &p->entry_anchor) ||
        !nl_copy_state_matches(p->post, &p->post_anchor) ||
        nl_sem_validate(p->entry) != NL_CHECK_OK ||
        nl_sem_validate(p->post) != NL_CHECK_OK ||
        !nl_copy_same_types(p->entry, p->post) ||
        !nl_copy_same_types(f->context, p->post) ||
        nl_sem_validate(f->context) != NL_CHECK_OK)
        return INVALID;
    const NLCheckedNodeView *choice = nl_checked_node_view(f, id);
    const NLCheckedNodeView *cond =
        choice ? nl_checked_node_view(f, choice->initializer) : NULL;
    const bool all_return = p->all_return;
    if ((all_return && !all_return_profile(p)) || !choice ||
        choice->kind != NL_CHECKED_IF ||
        (all_return
             ? (choice->normal_arms != 0 || !choice->terminates ||
                choice->result_count ||
                choice->returned.type != p->view.result.type ||
                choice->returned.value != p->view.result.value ||
                nl_control_exits_count(f->exits) != p->return_exit_count)
             : (choice->normal_arms != 2 || choice->terminates ||
                choice->type != p->view.result.type ||
                choice->result_count != (p->view.result.value ? 1U : 0U) ||
                (choice->result_count &&
                 choice->results[0].value != p->view.result.value))) ||
        choice->initializer != p->view.condition || !cond ||
        cond->type != nl_semantic_core_type(f->context, NL_TYPE_BOOL) ||
        cond->result_count != 1)
        return INVALID;
    size_t next_exit = 0;
    for (size_t a = 0; a < 2; ++a) {
        if (nl_checked_if_arm(f, id, a) != p->arms[a])
            return INVALID;
        NLCheckStatus s = validate_arm(p, a);
        if (s != NL_CHECK_OK)
            return s;
        if (all_return) {
            const size_t first = next_exit;
            if (!nl_h_custody_consume_arm_exits(f, id, a, p->arms[a],
                                                &next_exit) ||
                !exit_matches(
                    p, a, nl_control_exit_view(f->exits, first),
                    nl_checked_node_view(p->arms[a], p->arm_root[a])->returned))
                return INVALID;
        }
    }
    if ((!p->view.arms[0].change_count && !p->view.arms[1].change_count) ||
        !readback(p))
        return INVALID;
    NLSemanticContext *replay = NULL;
    NLCheckStatus s = nl_sem_clone(p->entry, &replay);
    for (size_t i = 0; s == NL_CHECK_OK && i < p->target_count; ++i)
        s = structural_join(replay, p->targets[i].child);
    if (s == NL_CHECK_OK) {
        for (size_t i = 0; i < replay->binding_count; ++i)
            if (target_root(p, replay->bindings[i].view.place) &&
                replay->bindings[i].view.availability == NL_AVAILABLE)
                replay->bindings[i].view.value =
                    replay->places[replay->bindings[i].view.place - 1]
                        .current_value;
        if (p->view.result.value) {
            NLValueId output = 0;
            s = nl_sem_new_value(
                replay,
                (NLSemanticValueView){.type = p->view.result.type,
                                      .scalar_bounds = joined_bounds(p)},
                &output);
            if (s == NL_CHECK_OK && output != p->view.result.value)
                s = INVALID;
        }
    }
    if (s == NL_CHECK_OK && all_return)
        s = nl_copy_end_locals(replay, p->binding_floor, p->place_floor,
                               p->scope_floor);
    if (s == NL_CHECK_OK && !nl_copy_state_matches(replay, &p->post_anchor))
        s = INVALID;
    nl_semantic_destroy(replay);
    return s;
}
NLCheckStatus nl_checked_if_field_event_validate(const NLCheckedFragment *f,
                                                 NLCheckedNodeId id, size_t a,
                                                 size_t i,
                                                 const NLIfFieldEvent *v)
{
    if (!nl_h_unchecked_machine_only(f))
        return INVALID;
    const NLIfFieldProof *p = find(f, id);
    const NLIfFieldTrace *e = event_at(p, a, i);
    return !e || (v && !same_event(v, &e->issued))
               ? INVALID
               : nl_checked_if_field_validate(f, id, NULL);
}

NLCheckStatus nl_if_return_before(NLCheckedFragment *f,
                                  const NLSemanticContext *c, size_t bindings,
                                  size_t places, size_t scopes)
{
    NLIfFieldProof *p = parent(f);
    if (!p || f == p->owner)
        return NL_CHECK_OK;
    NLIfFieldExit *exit = &p->exits[f->if_arm_index];
    if (exit->live)
        return NL_CHECK_OK;
    if ((p->exits[0].live || p->exits[1].live) &&
        (p->binding_floor != bindings || p->place_floor != places ||
         p->scope_floor != scopes))
        return NL_CHECK_INTERNAL_ERROR;
    p->binding_floor = bindings;
    p->place_floor = places;
    p->scope_floor = scopes;
    NLCheckStatus s = nl_sem_clone(c, &exit->live);
    if (s == NL_CHECK_OK)
        s = nl_copy_state_anchor(c, &exit->live_anchor);
    return s;
}
NLCheckStatus nl_if_return_after(NLCheckedFragment *f, NLCheckedNodeId id,
                                 const NLSemanticContext *c)
{
    NLIfFieldProof *p = parent(f);
    if (!p || f == p->owner)
        return NL_CHECK_OK;
    NLIfFieldExit *exit = &p->exits[f->if_arm_index];
    if (!exit->live || exit->node)
        return NL_CHECK_OK;
    const NLControlExitView *edge = nl_control_exit_view(f->exits, 0);
    if (!edge || !nl_checked_node_view(f, id))
        return NL_CHECK_INTERNAL_ERROR;
    exit->target = edge->target;
    exit->state = edge->state;
    exit->node = id;
    exit->ended = c;
    return nl_copy_state_anchor(c, &exit->ended_anchor);
}
NLCheckStatus nl_if_return_begin(NLCheckedFragment *f, NLCheckedNodeId id,
                                 size_t normal)
{
    NLIfFieldProof *p = find(f, id);
    if (!p)
        return NL_CHECK_OK;
    p->one_normal = true;
    p->replaying = true;
    p->return_view.normal_arm = normal;
    p->replay.artifact = f;
    p->replay.world = f->context;
    return NL_CHECK_OK;
}
NLCheckStatus nl_if_return_finish(NLCheckedFragment *f, NLCheckedNodeId id,
                                  const NLSemanticContext *c)
{
    NLIfFieldProof *p = find(f, id);
    if (!p)
        return NL_CHECK_OK;
    p->replaying = false;
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    size_t normal = p->return_view.normal_arm;
    if (normal > 1 || p->untraced || n->normal_arms != 1 || !n->tail)
        return NL_CHECK_OK;
    p->return_arm = 1 - normal;
    const NLIfFieldExit *exit = &p->exits[p->return_arm];
    const NLCheckedNodeView *returned =
        nl_checked_node_view(p->arms[p->return_arm], exit->node);
    if (!exit->live || !returned)
        return NL_CHECK_OK;
    const bool typed = returned->returned.type != 1;
    const bool legacy_unit = !typed && p->replay.change_count &&
                             (!p->body || !p->body->count ||
                              (f->copy_body && f->copy_body->unit_call));
    NLCheckStatus s = legacy_unit ? collect_targets(p, 3, false) : INVALID;
    if (s == INVALID) {
        s = collect_targets(p, 3, true);
        if (s == NL_CHECK_OK &&
            (typed ? !mixed_return_profile(p)
                   : (!caller_formals(p) || !ordinary_target_layouts(p))))
            s = INVALID;
    }
    if (s != NL_CHECK_OK)
        return s == INVALID ? NL_CHECK_OK : s;
    if (!frame(p, c) || !trace_frame(p, 2, c) ||
        !frame(p, p->arms[normal]->context) ||
        !trace_frame(p, normal, p->arms[normal]->context) ||
        !frame_state(p, exit->live, true) ||
        !trace_frame(p, p->return_arm, exit->live))
        return NL_CHECK_OK;
    p->return_view.return_node = exit->node;
    p->return_view.return_live = exit->live;
    p->return_view.return_ended = exit->ended;
    p->return_view.returned = returned->returned;
    p->ready = true;
    s = nl_if_field_finish(f, id, c);
    p->return_view.field = p->view;
    p->return_view.replay_root = n->tail;
    p->return_view.replay_events = p->replay.event_count;
    p->return_view.replay_changes = p->replay.change_count;
    p->return_issued = p->return_view;
    return s;
}
bool nl_checked_if_return_view(const NLCheckedFragment *f, NLCheckedNodeId id,
                               NLIfReturnView *out)
{
    const NLIfFieldProof *p = find(f, id);
    if (!p || !p->one_normal || !p->sealed || !p->complete || !out)
        return false;
    *out = p->return_view;
    return true;
}
bool nl_checked_if_return_event(const NLCheckedFragment *f, NLCheckedNodeId id,
                                size_t a, size_t index, NLIfFieldEvent *out)
{
    const NLIfFieldProof *p = find(f, id);
    const NLIfFieldTrace *e = event_at(p, a, index);
    if (!p || !p->one_normal || !p->sealed || !e || !out)
        return false;
    *out = e->view;
    return true;
}
/* Strict terminal subset of the existing end_bindings rule. All references
 * are already ended and all scopes closed; no heap/sum/affine teardown is
 * inferred. Use core dependency/detach/value-exit operations, not byte
 * equality. */
static NLCheckStatus replay_return_exit(const NLIfFieldProof *p)
{
    const NLCopyBodyProof *cp = p->owner->copy_body;
    const NLIfFieldExit *exit = &p->exits[p->return_arm];
    if (cp && cp->unit_call) {
        if (p->binding_floor != cp->binding_floor ||
            p->place_floor != cp->place_floor ||
            p->scope_floor != cp->scope_floor)
            return INVALID;
        return close_exit(p, p->return_arm);
    }
    if (p->binding_floor || p->place_floor || p->scope_floor ||
        exit->live->domain_count || exit->live->region_count ||
        exit->live->occurrence_count)
        return INVALID;
    NLSemanticContext *c = NULL;
    NLCheckStatus s = nl_sem_clone(exit->live, &c);
    if (s != NL_CHECK_OK)
        return s;
    for (size_t i = 0; i < c->scope_count; ++i)
        if (c->scopes[i].active) {
            s = INVALID;
            goto done;
        }
    for (size_t i = 0; i < c->value_count; ++i)
        if (c->values[i].carrier != NL_CARRIER_ENDED &&
            (c->types[c->values[i].type - 1].view.kind == NL_TYPE_REF ||
             c->values[i].dependencies != NL_DEPENDENCY_FREE)) {
            s = INVALID;
            goto done;
        }
    for (size_t i = 0; i < c->binding_count; ++i) {
        NLBindingEntry *b = &c->bindings[i];
        if (b->hidden)
            continue;
        if (b->view.availability == NL_AVAILABLE) {
            const NLSemanticTypeView t = c->types[b->view.type - 1].view;
            if (!t.is_copy || !t.is_discardable ||
                (t.kind != NL_TYPE_U8 && t.kind != NL_TYPE_USIZE &&
                 t.kind != NL_TYPE_BOOL && !nl_fixed_type(c, b->view.type))) {
                s = INVALID;
                goto done;
            }
            s = nl_fixed_end_dependencies(c, b->view.place, 0);
            if (s != NL_CHECK_OK)
                goto done;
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
    s = nl_sem_function_exit(c, 0, 0);
    if (s == NL_CHECK_OK && !nl_copy_state_matches(c, &exit->ended_anchor))
        s = INVALID;
done:
    nl_semantic_destroy(c);
    return s;
}
static NLCheckStatus return_track(const NLIfFieldProof *p, size_t a)
{
    const bool common = a == 2, terminal = a == p->return_arm;
    const NLCheckedFragment *f = common ? p->owner : p->arms[a];
    const NLSemanticContext *world = common     ? p->post
                                     : terminal ? p->exits[a].live
                                                : f->context;
    const NLIfFieldArm *counts = common ? &p->replay : &p->view.arms[a];
    const NLCheckedNodeId root_id =
        common ? p->return_view.replay_root : f->root;
    const NLCheckedNodeView *root = nl_checked_node_view(f, root_id);
    if (!root ||
        (!common &&
         (root->kind != NL_CHECKED_IF_ARM || root->terminates != terminal ||
          f->if_parent != p->owner ||
          f->if_parent_node != p->view.conditional || f->if_arm_index != a ||
          f->source != p->source || f->root != p->arm_root[a] ||
          f->nodes != p->node_origin[a] || f->count != p->count[a] ||
          memcmp(f->nodes, p->nodes[a], f->count * sizeof(*f->nodes)) ||
          !nl_copy_state_matches(f->context, &p->arm_anchor[a]) ||
          f->branch_value_prefix != p->entry->value_count ||
          f->branch_fact_prefix != p->entry->last_value_fact ||
          nl_control_exits_count(f->exits) != (terminal ? 1U : 0U) ||
          nl_control_exits_count(f->loop_returns) || f->arm_count ||
          f->body_count)))
        return INVALID;
    if (!nl_copy_same_types(world, p->entry) ||
        nl_sem_validate(world) != NL_CHECK_OK ||
        !frame_state(p, world, terminal))
        return INVALID;
    Replay r = {.p = p,
                .f = f,
                .world = world,
                .model = p->entry,
                .arm = a,
                .terminal = terminal,
                .next = p->first[a]};
    r.seen = calloc(f->count + 1, sizeof(*r.seen));
    r.bound = calloc(world->binding_count + 1, sizeof(*r.bound));
    NLCheckStatus s = NL_CHECK_OUT_OF_MEMORY;
    if (!r.seen || !r.bound)
        goto done;
    s = INVALID;
    if (!walk(&r, root_id, NULL) || r.next || r.events != counts->event_count ||
        r.changes != counts->change_count || r.returned != terminal ||
        !same_targets(p, world, r.model, 0))
        goto done;
    for (size_t i = 1; i <= f->count; ++i) {
        const NLCheckedNodeView *node = &f->nodes[i - 1];
        bool included =
            !common || (node->span.start_byte >= root->span.start_byte &&
                        node->span.end_byte <= root->span.end_byte);
        if (r.seen[i] != included)
            goto done;
    }
    if (terminal) {
        if (root->returned.type != p->return_view.returned.type ||
            root->returned.value != p->return_view.returned.value)
            goto done;
    } else if (root->type != p->view.result.type ||
               root->result_count != (p->view.result.value ? 1U : 0U) ||
               (root->result_count && !scalar(&r, root)))
        goto done;
    s = NL_CHECK_OK;
done:
    if (r.status != NL_CHECK_OK)
        s = r.status;
    free(r.seen);
    free(r.bound);
    return s;
}
/* Correlate the independently issued normal graphs by ordered checked source
 * nodes, not by post-fork numeric ValueID equality. Each graph has already
 * passed its own world-qualified operation replay. */
static bool same_normal_source(const NLIfFieldProof *p)
{
    const NLCheckedFragment *a = p->arms[p->return_view.normal_arm];
    const NLCheckedFragment *b = p->owner;
    const NLCheckedNodeView *body =
        nl_checked_node_view(b, p->return_view.replay_root);
    size_t cursor = 0, matched = 0;
    for (size_t i = 0; i < b->count; ++i) {
        const NLCheckedNodeView *right = &b->nodes[i];
        if (right->span.start_byte < body->span.start_byte ||
            right->span.end_byte > body->span.end_byte)
            continue;
        while (cursor < a->count && cursor + 1 == a->root)
            ++cursor;
        if (cursor == a->count)
            return false;
        const NLCheckedNodeView *left = &a->nodes[cursor++];
        if (left->kind != right->kind || left->type != right->type ||
            memcmp(&left->span, &right->span, sizeof(left->span)) ||
            memcmp(&left->name, &right->name, sizeof(left->name)) ||
            left->terminates != right->terminates ||
            left->result_count != right->result_count ||
            left->field.present != right->field.present ||
            (left->field.present &&
             (left->field.parent != right->field.parent ||
              left->field.child != right->field.child ||
              left->field.index != right->field.index ||
              left->field.parent_incarnation !=
                  right->field.parent_incarnation ||
              left->field.child_incarnation != right->field.child_incarnation)))
            return false;
        if (left->result_count &&
            !intrinsic(a->context->values[left->results[0].value - 1],
                       p->post->values[right->results[0].value - 1]))
            return false;
        ++matched;
    }
    return matched + 1 == a->count;
}

static bool copy_result(const NLSemanticContext *c, NLCheckedResult result)
{
    return result.type == 1
               ? !result.value
               : nl_ordinary_copy_package(c, result.type, result.value, 0, 0);
}

static bool result_matches(const NLCheckedNodeView *n, NLCheckedResult result)
{
    return n && n->type == result.type &&
           (result.type == 1 ? !result.value && !n->result_count
                             : result.value && n->result_count == 1 &&
                                   n->results[0].type == result.type &&
                                   n->results[0].value == result.value);
}

/* The ordinary proof observes the CHECK-issued body, normal continuation
 * and explicit Return independently. The legacy unit/C17 proof is below. */
static NLCheckStatus validate_ordinary_return(const NLIfFieldProof *p)
{
    const NLCheckedFragment *f = p->owner;
    const NLIfReturnView *v = &p->return_view;
    const NLCheckedFragment *normal = p->arms[v->normal_arm];
    const NLCheckedFragment *terminal = p->arms[p->return_arm];
    const NLIfFieldExit *checkpoint = &p->exits[p->return_arm];
    const NLCheckedNodeView *normal_root =
        nl_checked_node_view(normal, normal->root);
    const NLCheckedResult normal_result =
        normal_root && normal_root->result_count ? normal_root->results[0]
                                                 : (NLCheckedResult){.type = 1};
    const NLCheckedNodeView *return_root =
        nl_checked_node_view(terminal, terminal->root);
    const NLCheckedNodeView *returned =
        nl_checked_node_view(terminal, v->return_node);
    const NLCheckedNodeView *operand =
        returned ? nl_checked_node_view(terminal, returned->initializer) : NULL;
    const NLControlExitView *exit = nl_control_exit_view(terminal->exits, 0);
    size_t function = 0;
    if (nl_h_custody_if_body(terminal, f, &function) != f || !function ||
        function > f->context->function_count ||
        f->context->functions[function - 1].body != p->body ||
        f->context->functions[function - 1].result != v->returned.type ||
        !normal_root || !return_root || !return_root->terminates ||
        return_root->result_count || !returned ||
        returned->kind != NL_CHECKED_RETURN || !returned->terminates ||
        !result_matches(operand, v->returned) ||
        returned->returned.value != v->returned.value ||
        returned->returned.type != v->returned.type ||
        return_root->returned.value != v->returned.value ||
        return_root->returned.type != v->returned.type ||
        normal_result.type != v->field.result.type ||
        !nl_h_custody_normal_if_edge(f, v->field.conditional, v->normal_arm,
                                     normal, normal->context, normal_result) ||
        nl_control_exits_count(normal->exits) ||
        nl_control_exits_count(terminal->exits) != 1 ||
        nl_control_exits_count(f->exits) != 1 ||
        !nl_control_exits_only_return(terminal->exits, f->function_target) ||
        !nl_control_exits_only_return(f->exits, f->function_target) ||
        !exit_matches(p, p->return_arm, exit, v->returned) ||
        exit->state != checkpoint->state ||
        !exit_matches(p, p->return_arm, nl_control_exit_view(f->exits, 0),
                      v->returned) ||
        !nl_copy_state_matches(v->return_ended, &checkpoint->ended_anchor) ||
        !copy_result(v->return_live, v->returned) ||
        !copy_result(v->return_ended, v->returned) ||
        !copy_result(normal->context, normal_result) ||
        !copy_result(v->field.post, v->field.result) ||
        !nl_copy_state_matches(v->field.post, &p->arm_anchor[v->normal_arm]) ||
        !same_normal_source(p))
        return INVALID;

    if (has_formal_target(p))
        for (size_t a = 0; a < 3; ++a) {
            NLCheckStatus s = return_track(p, a);
            if (s != NL_CHECK_OK)
                return s;
        }
    return close_exit(p, p->return_arm);
}

NLCheckStatus nl_checked_if_return_validate(const NLCheckedFragment *f,
                                            NLCheckedNodeId id,
                                            const NLIfReturnView *candidate)
{
    if (!nl_h_unchecked_machine_only(f))
        return INVALID;
    const NLIfFieldProof *p = find(f, id);
    const NLIfFieldExit *checkpoint =
        p && p->return_arm < 2 ? &p->exits[p->return_arm] : NULL;
    const bool typed = p && p->return_view.returned.type != 1;
    const bool ordinary = p && (typed || caller_formals(p));
    if (!checkpoint || !p->one_normal || !p->ready || !p->complete ||
        !p->sealed ||
        memcmp(&p->return_view, &p->return_issued, sizeof(p->return_view)) ||
        (candidate &&
         memcmp(candidate, &p->return_issued, sizeof(*candidate))) ||
        !same_view(&p->view, &p->issued) ||
        !same_view(&p->view, &p->return_view.field) || f->source != p->source ||
        f->body_owner != p->body || !p->body ||
        (!ordinary && p->body->count &&
         (!f->copy_body || !f->copy_body->unit_call)) ||
        f->nodes != p->parent_origin || !f->nodes ||
        f->root != p->parent_root || f->count != p->parent_count ||
        !p->parent_nodes ||
        memcmp(f->nodes, p->parent_nodes, f->count * sizeof(*f->nodes)) ||
        !nl_copy_state_matches(p->entry, &p->entry_anchor) ||
        !nl_copy_state_matches(p->post, &p->post_anchor) ||
        !nl_copy_state_matches(checkpoint->live, &checkpoint->live_anchor) ||
        nl_sem_validate(f->context) != NL_CHECK_OK ||
        nl_sem_validate(p->entry) != NL_CHECK_OK ||
        nl_sem_validate(p->post) != NL_CHECK_OK ||
        !nl_copy_same_types(f->context, p->post) ||
        !nl_copy_same_types(checkpoint->live, p->entry))
        return INVALID;
    if (ordinary &&
        (typed ? !mixed_return_profile(p) : !ordinary_target_layouts(p)))
        return INVALID;
    if (f->copy_body && f->copy_body->unit_call) {
        NLCheckStatus s = nl_copy_unit_entry_validate(f);
        if (s != NL_CHECK_OK)
            return s;
    }
    const NLIfReturnView *v = &p->return_view;
    if (v->normal_arm > 1 || p->return_arm != 1 - v->normal_arm ||
        p->entry != v->field.entry || p->post != v->field.post ||
        checkpoint->live != v->return_live ||
        v->return_ended != p->arms[p->return_arm]->context || p->replaying ||
        (!ordinary && !p->replay.change_count) ||
        v->replay_events != p->replay.event_count ||
        v->replay_changes != p->replay.change_count)
        return INVALID;
    const NLCheckedNodeView *choice = nl_checked_node_view(f, id);
    const NLCheckedNodeView *cond =
        choice ? nl_checked_node_view(f, choice->initializer) : NULL;
    if (!choice || choice->kind != NL_CHECKED_IF || choice->normal_arms != 1 ||
        choice->terminates || choice->tail != v->replay_root ||
        choice->initializer != p->view.condition ||
        !result_matches(choice, p->view.result) || !cond ||
        cond->type != nl_semantic_core_type(f->context, NL_TYPE_BOOL) ||
        cond->result_count != 1)
        return INVALID;
    for (size_t a = 0; a < 2; ++a)
        if (nl_checked_if_arm(f, id, a) != p->arms[a])
            return INVALID;
    if (ordinary)
        return validate_ordinary_return(p);
    for (size_t a = 0; a < 3; ++a) {
        NLCheckStatus s = return_track(p, a);
        if (s != NL_CHECK_OK)
            return s;
    }
    const NLControlExitView *edge =
        nl_control_exit_view(p->arms[p->return_arm]->exits, 0);
    const NLControlExitView *outer = nl_control_exit_view(f->exits, 0);
    if (nl_control_exits_count(f->exits) != 1 ||
        !exit_matches(p, p->return_arm, edge, (NLCheckedResult){.type = 1}) ||
        !exit_matches(p, p->return_arm, outer, (NLCheckedResult){.type = 1}) ||
        edge->state != checkpoint->state || v->returned.type != 1 ||
        v->returned.value ||
        !nl_copy_state_matches(v->return_ended, &checkpoint->ended_anchor) ||
        nl_sem_validate(v->return_ended) != NL_CHECK_OK || !readback(p) ||
        !same_normal_source(p))
        return INVALID;
    NLCheckStatus s = replay_return_exit(p);
    if (s != NL_CHECK_OK)
        return s;
    /* Same source is genuinely rechecked in the common world. Exact state
     * agreement is only a consistency check after both world-qualified walks,
     * never permission to import an arm-private package. */
    if (!nl_copy_state_matches(p->post, &p->arm_anchor[v->normal_arm]))
        return INVALID;
    const NLCheckedNodeView *arm = nl_checked_node_view(
        p->arms[v->normal_arm], p->arms[v->normal_arm]->root);
    if (arm->result_count &&
        (arm->results[0].value != p->view.result.value ||
         !intrinsic(
             p->arms[v->normal_arm]->context->values[arm->results[0].value - 1],
             p->post->values[p->view.result.value - 1])))
        return INVALID;
    return NL_CHECK_OK;
}
NLCheckStatus
nl_checked_if_return_event_validate(const NLCheckedFragment *f,
                                    NLCheckedNodeId id, size_t a, size_t index,
                                    const NLIfFieldEvent *candidate)
{
    const NLIfFieldTrace *e = event_at(find(f, id), a, index);
    return !e || (candidate && !same_event(candidate, &e->issued))
               ? INVALID
               : nl_checked_if_return_validate(f, id, NULL);
}

/* The all-Return form already constructed its one structural caller-state
 * join before ending function locals.  Recognize only that complete issued
 * field proof; this does not invent a normal IF edge. */
static bool all_return_call(const NLCheckedFragment *f, const NLIfFieldProof *p)
{
    const NLCheckedNodeView *choice =
        p ? nl_checked_node_view(f, p->view.conditional) : NULL;
    return p && !p->next && p->all_return && !p->one_normal && p->ready &&
           p->complete && p->target_count && choice &&
           choice->kind == NL_CHECKED_IF && choice->normal_arms == 0 &&
           choice->terminates && choice->returned.type == p->view.result.type &&
           choice->returned.value == p->view.result.value;
}

static bool mixed_return_call(const NLCheckedFragment *f,
                              const NLIfFieldProof *p)
{
    const NLCheckedNodeView *choice =
        p ? nl_checked_node_view(f, p->view.conditional) : NULL;
    if (!p || p->next || !p->one_normal || p->all_return || !p->ready ||
        !p->complete || !caller_formals(p) || !choice ||
        choice->kind != NL_CHECKED_IF || choice->normal_arms != 1 ||
        choice->terminates || !result_matches(choice, p->view.result))
        return false;
    if (ordinary_target_layouts(p))
        return nl_ordinary_copy_member_type(p->entry, choice->type) &&
               nl_ordinary_copy_member_type(p->entry,
                                            p->return_view.returned.type);
    /* The separate legacy registration keeps its earlier mixed profile. */
    return p->return_view.returned.type == choice->type &&
           p->return_view.returned.value && p->view.result.value;
}

bool nl_if_return_caller_change(const NLCheckedFragment *f)
{
    return f && mixed_return_call(f, f->if_fields);
}

/* A source-issued normal/RETURN bridge or scalar all-Return proof may identify
 * the one original aggregate whose caller-visible state is joined. The
 * structural join is a fresh Unknown child and parent, never a chosen fork
 * value. */
NLPlaceId nl_if_call_root(const NLCheckedFragment *f)
{
    const NLCopyBodyProof *cp = f ? f->copy_body : NULL;
    const NLIfFieldProof *p = f ? f->if_fields : NULL;
    if (all_return_call(f, p) || mixed_return_call(f, p))
        return p->view.root;
    return cp && cp->unit_call && cp->formal_write && p && !p->next &&
                   p->one_normal && p->ready && p->complete &&
                   p->view.root == cp->parameters.field.parent &&
                   p->view.child == cp->parameters.field.child &&
                   p->view.index == cp->parameters.field.index &&
                   p->binding_floor == cp->binding_floor &&
                   p->place_floor == cp->place_floor &&
                   p->scope_floor == cp->scope_floor
               ? p->view.root
               : 0;
}
NLPlaceId nl_if_call_child(const NLCheckedFragment *f)
{
    const NLIfFieldProof *p = f ? f->if_fields : NULL;
    return nl_if_call_root(f) && p ? p->view.child : 0;
}
size_t nl_if_call_target_count(const NLCheckedFragment *f)
{
    const NLCopyBodyProof *cp = f ? f->copy_body : NULL;
    const NLIfFieldProof *p = f ? f->if_fields : NULL;
    if (all_return_call(f, p) || mixed_return_call(f, p))
        return p->target_count;
    return cp && cp->unit_call && cp->formal_write && p && !p->next &&
                   p->one_normal && p->ready && p->complete &&
                   p->view.root == cp->parameters.field.parent &&
                   p->view.child == cp->parameters.field.child
               ? 1
               : 0;
}
NLPlaceId nl_if_call_root_at(const NLCheckedFragment *f, size_t index)
{
    const NLIfFieldProof *p = f ? f->if_fields : NULL;
    const size_t count = nl_if_call_target_count(f);
    if (!p || index >= count)
        return 0;
    return p->targets[index].root;
}
NLPlaceId nl_if_call_child_at(const NLCheckedFragment *f, size_t index)
{
    const NLIfFieldProof *p = f ? f->if_fields : NULL;
    const size_t count = nl_if_call_target_count(f);
    if (!p || index >= count)
        return 0;
    return p->targets[index].child;
}
bool nl_if_call_effect_place(const NLCheckedFragment *f, NLPlaceId place)
{
    return nl_if_call_target_count(f) && target_place(f->if_fields, place);
}
NLCheckStatus nl_if_call_join(NLCheckedFragment *f, NLSemanticContext *c)
{
    NLPlaceId root = nl_if_call_root(f);
    if (!root)
        return INVALID;
    NLIfFieldProof *p = f->if_fields;
    if (all_return_call(f, p))
        return nl_copy_state_matches(c, &p->post_anchor) ? NL_CHECK_OK
                                                         : INVALID;
    if (mixed_return_call(f, p))
        return nl_if_field_commit(f, p->view.conditional, c);
    NLCopyBodyProof *cp = f->copy_body;
    if (cp->normal_end)
        return NL_CHECK_INTERNAL_ERROR;
    cp->conditional = f->if_fields->view.conditional;
    NLCheckStatus s = nl_sem_clone(c, &cp->normal_end);
    if (s == NL_CHECK_OK)
        s = nl_copy_state_anchor(c, &cp->normal_end_anchor);
    return s == NL_CHECK_OK ? structural_join(c, cp->parameters.field.child)
                            : s;
}

/* The normal/RETURN bridge above keeps its original transfer. A two-normal
 * call already has a source-checked common Unknown from the ordinary IF
 * join. Select only its complete, one-Change-per-arm unit profile; neither
 * branch snapshot is a caller handoff and no second join is invented. */
bool nl_if_call_two_normal_view(const NLCheckedFragment *f, NLIfFieldView *out)
{
    const NLCopyBodyProof *cp = f ? f->copy_body : NULL;
    const NLIfFieldProof *p = f ? f->if_fields : NULL;
    if (!cp || !cp->unit_call || !cp->formal_write || !p || p->next ||
        p->one_normal || !p->sealed || !p->ready || !p->complete || !out ||
        p->owner != f || p->source != cp->source || p->body != cp->body ||
        p->view.root != cp->parameters.field.parent ||
        p->view.child != cp->parameters.field.child ||
        p->view.index != cp->parameters.field.index ||
        p->view.nominal != cp->parameters.field.nominal ||
        p->view.base != cp->parameters.field.base ||
        p->view.incarnation != cp->parameters.field.parent_incarnation ||
        p->view.child_incarnation != cp->parameters.field.child_incarnation)
        return false;
    const NLCheckedNodeView *choice =
        nl_checked_node_view(f, p->view.conditional);
    if (!choice || choice->kind != NL_CHECKED_IF || choice->normal_arms != 2 ||
        choice->terminates || choice->type != 1 || choice->result_count)
        return false;
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedFragment *arm = p->arms[a];
        const NLCheckedNodeView *root =
            arm ? nl_checked_node_view(arm, nl_checked_root(arm)) : NULL;
        const NLCheckedNodeView *block =
            root ? nl_checked_node_view(arm, root->initializer) : NULL;
        const NLCheckedNodeView *item =
            block ? nl_checked_node_view(arm, block->first_item) : NULL;
        const NLCheckedNodeView *tail =
            block && block->tail ? nl_checked_node_view(arm, block->tail)
                                 : NULL;
        const NLIfFieldTrace *event = p->first[a];
        if (p->view.arms[a].change_count != 1 ||
            p->view.arms[a].event_count != 1 || !event || event->next ||
            !event->issued.change || !root || root->kind != NL_CHECKED_IF_ARM ||
            root->terminates || root->type != 1 || root->result_count ||
            !block || block->kind != NL_CHECKED_BLOCK || block->terminates ||
            block->type != 1 || block->result_count || block->item_count != 1 ||
            !item || item->next_item ||
            (item->kind != NL_CHECKED_BINDING &&
             item->kind != NL_CHECKED_STATEMENT) ||
            item->initializer != event->issued.node ||
            (block->tail && (!tail || tail->kind != NL_CHECKED_UNIT ||
                             tail->type != 1 || tail->result_count)))
            return false;
    }
    *out = p->view;
    return true;
}

/* Capture the actual cleanup-normalized common end only. The public current
 * validator must independently replay both original IF arms, authenticate
 * actual/formal substitution and reproduce that cleanup before trusting it.
 * Incomplete/out-of-profile history remains observable but unsupported. */
NLCheckStatus nl_if_call_seal_two_normal(NLCheckedFragment *f,
                                         const NLSemanticContext *c)
{
    NLCopyBodyProof *cp = f ? f->copy_body : NULL;
    NLIfFieldView view;
    if (!cp || cp->normal_end || !cp->exit ||
        !nl_if_call_two_normal_view(f, &view))
        return NL_CHECK_OK;
    const NLIfFieldProof *p = f->if_fields;
    NLSemanticPlaceView child;
    NLSemanticValueView value;
    if (!nl_copy_state_matches(cp->exit, &p->post_anchor) ||
        !nl_semantic_place_view(view.post, view.child, &child) ||
        !nl_semantic_value_view(view.post, child.current_value, &value) ||
        value.type != nl_semantic_core_type(view.post, NL_TYPE_U8) ||
        value.scalar_known)
        return NL_CHECK_OK;
    cp->conditional = view.conditional;
    NLCheckStatus s = nl_sem_clone(c, &cp->normal_end);
    if (s == NL_CHECK_OK)
        s = nl_copy_state_anchor(c, &cp->normal_end_anchor);
    return s;
}
