#include "h_origin_internal.h"
#include "allocated_node_internal.h"
#include "unchecked_ref_internal.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "h_result_state_internal.h"

typedef struct {
    NLCheckedFragment *child;
    const NLSemanticContext *world;
    const NLSource *source;
    NLCheckedNodeId root, grant;
    NLCheckedNodeView arm_view, grant_view;
    size_t slot;
    bool checked, owned;
} HEdge;
typedef struct {
    NLCheckedFragment *parent;
    const NLSemanticContext *world_owner;
    const NLSemanticContext *closed_prefix;
    const NLSource *source;
    NLCheckedNodeId match, trial;
    NLCheckedNodeView match_view, trial_view;
    /* The actual pre-grant clone event's finite source cut. These counters
     * describe that event; they are never an independently mintable world. */
    size_t bindings, values, places, regions, domains, scopes;
    NLIncarnationId incarnation;
    NLValueFactId fact;
    HEdge edges[2];
    bool complete, released;
} HSite;
typedef enum {
    PENDING,
    COMMITTED,
    DETACHED
} CustodyState;
typedef struct CustodyEdge {
    struct CustodyEdge *next;
    NLCheckedFragment *child;
    const NLSemanticContext *world;
    NLCustodyRole role;
    NLCheckedNodeId site;
    size_t slot;
    CustodyState state;
    NLCheckedNodeView call_view;
    bool result_sealed;
    const NLCheckedNodeView *call_nodes;
    size_t call_count, call_capacity;
    size_t first_exit, exit_count;
    /* One receipt per completed choice, stored on its first custody edge. */
    struct {
        bool issued;
        NLPlaceId target; /* first joined Copy place, if any */
        NLIncarnationId incarnation;
        NLValueId current;
        NLValueFactId fact;
        NLCheckedResult result;
    } copy_join;
} CustodyEdge;
/* The bodies of one entry end in one world and share one copy of it. */
typedef struct {
    size_t owners;
    NLFrozenCopy copy;
} IssuedState;
typedef struct CustodyParent {
    struct CustodyParent *next;
    NLCheckedFragment *fragment;
    const NLSemanticContext *world;
    const NLSource *source;
    CustodyEdge *edges;
    NLCheckedArm *arms;
    NLCheckedFragment **bodies;
    NLCheckedNodeId *calls;
    size_t arm_count, body_count, arm_capacity, body_capacity, call_capacity;
    NLCheckedNodeView *issued_nodes;
    const NLCheckedNodeView *issued_node_base;
    const NLFunctionBody *issued_body_owner;
    size_t issued_node_count, issued_node_capacity;
    NLCheckedNodeId issued_root;
    NLCheckedNodeId owner_if;
    NLOwnerReplay owner_replay;
    NLSymbolId exact_formal_base; /* checked at BODY entry before any Change */
    bool nodes_sealed;
    /* same result receipt, CHECK-issued bytes */
    IssuedState *issued_world, *issued_state;
    NLUncheckedProof *unchecked;
    const NLUncheckedProof *issued_unchecked_base;
    NLUncheckedProof issued_unchecked;
    bool issued_unchecked_present;
} CustodyParent;
struct NLHOriginOwner {
    NLCheckedFragment *root, *invocation;
    CustodyParent *parents;
    const NLSemanticContext *registration;
    NLFunctionBody *plan; /* retained once, without a graph ownership cycle */
    const NLSource *source;
    NLCheckedNodeId call;
    size_t body_slot;
    NLCheckedNodeView call_view;
    HSite sites[2];
    HSite *additional_sites;
    size_t count, additional_capacity;
    HResultPlans plans; /* of every world that a receipt was issued for */
    bool body_owned, closed, aborted, published;
    bool held; /* validated by the one reader that now walks the entry */
};
static CustodyParent *custody_parent(const struct NLHOriginOwner *o,
                                     const NLCheckedFragment *f)
{
    if (o)
        for (CustodyParent *p = o->parents; p; p = p->next)
            if (p->fragment == f)
                return p;
    return NULL;
}
static bool same_node(const NLCheckedFragment *f, NLCheckedNodeId id,
                      const NLCheckedNodeView *saved);
const NLCheckedFragment *
nl_h_custody_observe_body(const NLCheckedFragment *parent, NLCheckedNodeId call)
{
    const struct NLHOriginOwner *o = parent ? parent->h_origin : NULL;
    const CustodyParent *p = custody_parent(o, parent);
    if (!p || !custody_parent(o, o->root))
        return NULL;
    /* Do not inspect mutable parent nodes/world/source or body tables. This
     * borrows already owned history and does not authenticate present access.
     * Pending children remain local; detached children may already be dead. */
    for (const CustodyEdge *e = p->edges; e; e = e->next)
        if (e->state == COMMITTED && e->role == NL_CUSTODY_BODY &&
            e->site == call && custody_parent(o, e->child))
            return e->child;
    return NULL;
}
void nl_h_custody_record_exact_formals(NLCheckedFragment *body,
                                       NLSymbolId first)
{
    CustodyParent *p = body ? custody_parent(body->h_origin, body) : NULL;
    if (p && body->body_owner && !p->nodes_sealed && !p->exact_formal_base)
        p->exact_formal_base = first;
}
NLSymbolId nl_h_custody_exact_formals(const NLCheckedFragment *parent,
                                      NLCheckedNodeId call)
{
    const NLCheckedFragment *body = nl_h_custody_observe_body(parent, call);
    const CustodyParent *p =
        body ? custody_parent(parent->h_origin, body) : NULL;
    return p ? p->exact_formal_base : 0;
}
NLCheckStatus nl_h_custody_attach(NLCheckedFragment *parent,
                                  NLCheckedFragment *child)
{
    if (!child || child->h_origin)
        return NL_CHECK_INTERNAL_ERROR;
    struct NLHOriginOwner *o = parent ? parent->h_origin : NULL;
    if (parent && !custody_parent(o, parent))
        return NL_CHECK_INTERNAL_ERROR;
    if (!parent) {
        o = calloc(1, sizeof(*o));
        if (!o)
            return NL_CHECK_OUT_OF_MEMORY;
        o->root = child;
        o->registration = child->context;
    }
    CustodyParent *p = calloc(1, sizeof(*p));
    if (!p) {
        if (!parent)
            free(o);
        return NL_CHECK_OUT_OF_MEMORY;
    }
    *p = (CustodyParent){.next = o->parents,
                         .fragment = child,
                         .world = child->context,
                         .source = child->source};
    o->parents = p;
    child->h_origin = o;
    return NL_CHECK_OK;
}
NLCheckStatus nl_h_custody_reserve(NLCheckedFragment *parent,
                                   NLCheckedFragment *child, NLCustodyRole role,
                                   NLCheckedNodeId site, size_t slot)
{
    CustodyParent *p = custody_parent(parent->h_origin, parent);
    if (!p || !child || child->h_origin != parent->h_origin ||
        !custody_parent(parent->h_origin, child) ||
        (role == NL_CUSTODY_ARM && slot != p->arm_count) ||
        (role == NL_CUSTODY_BODY && slot != p->body_count) ||
        (role == NL_CUSTODY_OWNER_ALTERNATE && (site || slot)))
        return NL_CHECK_INTERNAL_ERROR;
    for (CustodyEdge *e = p->edges; e; e = e->next)
        if (e->child == child || (e->role == role && e->slot == slot))
            return NL_CHECK_INTERNAL_ERROR;
    CustodyEdge *e = calloc(1, sizeof(*e));
    if (!e)
        return NL_CHECK_OUT_OF_MEMORY;
    *e = (CustodyEdge){.next = p->edges,
                       .child = child,
                       .world = child->context,
                       .role = role,
                       .site = site,
                       .slot = slot,
                       .state = PENDING};
    p->edges = e;
    /* The child remains local throughout reservation. Each successful realloc
     * immediately updates the canonical buffer owner, even if phase 2 or a
     * later seal fails. Counts advance only in the infallible commit below. */
    if (role == NL_CUSTODY_ARM) {
        NLCheckedArm *arms = realloc(p->arms, (slot + 1) * sizeof(*arms));
        if (!arms)
            return NL_CHECK_OUT_OF_MEMORY;
        p->arms = parent->arms = arms;
        p->arm_capacity = slot + 1;
    } else if (role == NL_CUSTODY_BODY) {
        NLCheckedFragment **bodies =
            realloc(p->bodies, (slot + 1) * sizeof(*bodies));
        if (!bodies)
            return NL_CHECK_OUT_OF_MEMORY;
        p->bodies = parent->bodies = bodies;
        p->body_capacity = slot + 1;
        NLCheckedNodeId *calls = realloc(p->calls, (slot + 1) * sizeof(*calls));
        if (!calls)
            return NL_CHECK_OUT_OF_MEMORY;
        p->calls = parent->body_calls = calls;
        p->call_capacity = slot + 1;
    }
    return NL_CHECK_OK;
}
void nl_h_custody_commit(NLCheckedFragment *parent, NLCheckedFragment *child,
                         NLCustodyRole role, size_t slot)
{
    CustodyParent *p = custody_parent(parent->h_origin, parent);
    for (CustodyEdge *e = p->edges; e; e = e->next)
        if (e->state == PENDING && e->child == child && e->role == role &&
            e->slot == slot) {
            if (role == NL_CUSTODY_ARM) {
                p->arms[slot] = (NLCheckedArm){e->site, child, e->world};
                parent->arm_count = ++p->arm_count;
            } else if (role == NL_CUSTODY_BODY) {
                p->bodies[slot] = child;
                p->calls[slot] = e->site;
                parent->body_count = ++p->body_count;
            }
            e->state = COMMITTED;
            return;
        }
}

NLCheckStatus nl_h_owner_select(NLCheckedFragment *f, NLCheckedNodeId id,
                                NLOwnerReplay replay)
{
    CustodyParent *p = f ? custody_parent(f->h_origin, f) : NULL;
    if (!p || p->nodes_sealed || p->owner_if || !id || replay.arm >= 2)
        return NL_CHECK_INTERNAL_ERROR;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *body = nl_checked_node_view(f, replay.body);
    if (!node || node->kind != NL_CHECKED_IF || node->tail || !body ||
        body->kind != NL_CHECKED_BLOCK || !nl_checked_if_arm(f, id, 0) ||
        !nl_checked_if_arm(f, id, 1))
        return NL_CHECK_INTERNAL_ERROR;
    p->owner_if = id;
    p->owner_replay = replay;
    return NL_CHECK_OK;
}

bool nl_h_owner_replay(const NLCheckedFragment *f, NLCheckedNodeId id,
                       NLOwnerReplay *out)
{
    const CustodyParent *p = f ? custody_parent(f->h_origin, f) : NULL;
    if (!p || !id || p->owner_if != id)
        return false;
    if (out)
        *out = p->owner_replay;
    return true;
}

const NLCheckedFragment *nl_h_owner_alternate(const NLCheckedFragment *f)
{
    const CustodyParent *p = f ? custody_parent(f->h_origin, f) : NULL;
    for (const CustodyEdge *e = p ? p->edges : NULL; e; e = e->next)
        if (e->role == NL_CUSTODY_OWNER_ALTERNATE && e->state == COMMITTED)
            return e->child;
    return NULL;
}
static bool issued_nodes_valid(const CustodyParent *p)
{
    const NLCheckedFragment *f = p ? p->fragment : NULL;
    return p && p->nodes_sealed && f &&
           p->unchecked == p->issued_unchecked_base &&
           ((p->unchecked != NULL) == p->issued_unchecked_present) &&
           (!p->unchecked || !memcmp(p->unchecked, &p->issued_unchecked,
                                     sizeof(*p->unchecked))) &&
           f->context == p->world && f->source == p->source &&
           f->nodes == p->issued_node_base &&
           f->count == p->issued_node_count &&
           f->capacity == p->issued_node_capacity &&
           f->root == p->issued_root && f->body_owner == p->issued_body_owner &&
           (!p->issued_node_count ||
            (f->nodes && p->issued_nodes &&
             !memcmp(f->nodes, p->issued_nodes,
                     p->issued_node_count * sizeof(*p->issued_nodes))));
}
/* The world that one walk over the receipts compared last. Nothing changes a
 * world during the walk. */
typedef struct {
    const IssuedState *receipt;
    const NLSemanticContext *world;
} WorldWalk;
static bool issued_state_valid(const CustodyParent *p,
                               const NLSemanticContext *world, WorldWalk *walk)
{
    if (!p->issued_state)
        return true;
    if (walk->receipt != p->issued_world || walk->world != world) {
        HResultBytes state = {.in = {.copy = &p->issued_world->copy}};
        if (!result_world(&state, world) || !result_end(&state))
            return false;
        *walk = (WorldWalk){p->issued_world, world};
    }
    HResultBytes state = {.in = {.copy = &p->issued_state->copy}};
    return result_fragment(&state, p->fragment, world) && result_end(&state);
}
static bool call_nodes_valid(const NLCheckedFragment *f, const CustodyEdge *e)
{
    return !e->call_nodes ||
           (f->nodes == e->call_nodes && f->count == e->call_count &&
            f->capacity == e->call_capacity);
}
static void issued_state_release(IssuedState *state)
{
    if (!state || --state->owners)
        return;
    nl_frozen_release(&state->copy);
    free(state);
}
/* Reads the world, or what the fragment adds to it, if one is given. */
static NLCheckStatus issue_state(HResultPlans *plans,
                                 const NLCheckedFragment *f,
                                 const NLSemanticContext *world,
                                 IssuedState **out)
{
    IssuedState *const issued = calloc(1, sizeof(*issued));
    if (!issued)
        return NL_CHECK_OUT_OF_MEMORY;
    issued->owners = 1;
    NLCheckStatus status = nl_frozen_begin(&issued->copy, world->frozen);
    if (status == NL_CHECK_OK) {
        HResultBytes state = {.out = &issued->copy,
                              .plans = plans,
                              .status = NL_CHECK_INTERNAL_ERROR};
        if (!(f ? result_fragment(&state, f, world)
                : result_world(&state, world)) ||
            !result_end(&state))
            status = state.status;
    }
    if (status != NL_CHECK_OK) {
        issued_state_release(issued);
        return status;
    }
    *out = issued;
    return NL_CHECK_OK;
}
static NLCheckStatus seal_nodes(struct NLHOriginOwner *o, NLCheckedFragment *f,
                                const NLSemanticContext *published,
                                const NLSemanticContext *actual,
                                IssuedState **shared)
{
    CustodyParent *p = custody_parent(o, f);
    if (!p)
        return NL_CHECK_INTERNAL_ERROR;
    if (p->nodes_sealed) {
        if (!issued_nodes_valid(p))
            return NL_CHECK_INTERNAL_ERROR;
    } else {
        if ((f->count && !f->nodes) ||
            f->count > SIZE_MAX / sizeof(*p->issued_nodes))
            return NL_CHECK_INTERNAL_ERROR;
        NLCheckedNodeView *nodes = NULL;
        if (f->count) {
            nodes = malloc(f->count * sizeof(*nodes));
            if (!nodes)
                return NL_CHECK_OUT_OF_MEMORY;
            memcpy(nodes, f->nodes, f->count * sizeof(*nodes));
        }
        p->issued_nodes = nodes;
        p->issued_node_base = f->nodes;
        p->issued_body_owner = f->body_owner;
        p->issued_node_count = f->count;
        p->issued_node_capacity = f->capacity;
        p->issued_root = f->root;
        if (p->unchecked && p->unchecked->has_read &&
            !p->unchecked->read.loan_closed)
            return NL_CHECK_INTERNAL_ERROR;
        p->issued_unchecked_base = p->unchecked;
        p->issued_unchecked_present = p->unchecked != NULL;
        if (p->unchecked)
            memcpy(&p->issued_unchecked, p->unchecked,
                   sizeof(p->issued_unchecked));
        p->nodes_sealed = true;
    }
    if (actual && !p->issued_state) {
        /* The root body borrows the destination context. Its genuine CHECK
         * candidate is committed only after this call; owned arm worlds are
         * already independent. Capture the data that will be published. */
        const bool body = f->context == published;
        const NLSemanticContext *world = body ? actual : f->context;
        NLCheckStatus status = NL_CHECK_OK;
        if (!p->issued_world && body && *shared) {
            ++(*shared)->owners;
            p->issued_world = *shared;
        } else if (!p->issued_world) {
            status = issue_state(&o->plans, NULL, world, &p->issued_world);
            if (status != NL_CHECK_OK)
                return status;
            if (body)
                *shared = p->issued_world;
        }
        status = issue_state(&o->plans, f, world, &p->issued_state);
        if (status != NL_CHECK_OK)
            return status;
    }
    for (CustodyEdge *e = p->edges; e; e = e->next) {
        /* Only projections into the completed fragment can be sealed. */
        if (e->state != COMMITTED ||
            (e->exit_count &&
             !nl_control_exit_projection_valid(f->exits, e->first_exit,
                                               e->child->exits, e->exit_count)))
            return NL_CHECK_INTERNAL_ERROR;
        const NLCheckStatus status =
            seal_nodes(o, e->child, published, actual, shared);
        if (status != NL_CHECK_OK)
            return status;
    }
    return NL_CHECK_OK;
}
NLCheckStatus nl_h_custody_seal_result(NLCheckedFragment *parent,
                                       NLCheckedFragment *child,
                                       NLCheckedNodeId call,
                                       const NLSemanticContext *result_world)
{
    if (!parent || !child || !call || !parent->h_origin ||
        child->h_origin != parent->h_origin)
        return NL_CHECK_INTERNAL_ERROR;
    CustodyParent *p = custody_parent(parent->h_origin, parent);
    const NLCheckedNodeView *call_view = nl_checked_node_view(parent, call);
    if (!p || !call_view)
        return NL_CHECK_INTERNAL_ERROR;
    for (CustodyEdge *e = p->edges; e; e = e->next) {
        if (e->state != PENDING || e->role != NL_CUSTODY_BODY ||
            e->child != child || e->site != call || e->result_sealed)
            continue;
        IssuedState *shared = NULL;
        const NLCheckStatus status = seal_nodes(
            parent->h_origin, child, child->context, result_world, &shared);
        if (status != NL_CHECK_OK)
            return status;
        e->call_view = *call_view;
        e->result_sealed = true;
        if (result_world) {
            e->call_nodes = parent->nodes;
            e->call_count = parent->count;
            e->call_capacity = parent->capacity;
        }
        return NL_CHECK_OK;
    }
    return NL_CHECK_INTERNAL_ERROR;
}
static bool sealed_nodes_valid(const struct NLHOriginOwner *o,
                               const NLCheckedFragment *f, WorldWalk *walk)
{
    const CustodyParent *p = custody_parent(o, f);
    if (!issued_nodes_valid(p) || !issued_state_valid(p, p->world, walk))
        return false;
    for (const CustodyEdge *e = p->edges; e; e = e->next)
        if (e->state != COMMITTED || !sealed_nodes_valid(o, e->child, walk))
            return false;
    return true;
}
static bool sealed_tree_valid(const struct NLHOriginOwner *o,
                              const NLCheckedFragment *f)
{
    WorldWalk walk = {0};
    return result_plans_valid(&o->plans) && sealed_nodes_valid(o, f, &walk);
}
bool nl_h_custody_result_valid(const NLCheckedFragment *parent,
                               NLCheckedNodeId call)
{
    if (!parent || !call || !parent->h_origin ||
        !nl_h_custody_borrow_valid(parent))
        return false;
    const struct NLHOriginOwner *o = parent->h_origin;
    const CustodyParent *p = custody_parent(o, parent);
    if (!p)
        return false;
    for (const CustodyEdge *e = p->edges; e; e = e->next)
        if (e->state == COMMITTED && e->role == NL_CUSTODY_BODY &&
            e->site == call && e->result_sealed &&
            call_nodes_valid(parent, e) &&
            same_node(parent, call, &e->call_view))
            return sealed_tree_valid(o, e->child);
    return false;
}
static bool world_bytes_present(const struct NLHOriginOwner *o,
                                const NLCheckedFragment *f)
{
    const CustodyParent *p = custody_parent(o, f);
    if (!p || !p->issued_state)
        return false;
    for (const CustodyEdge *e = p->edges; e; e = e->next)
        if (e->state != COMMITTED || !world_bytes_present(o, e->child))
            return false;
    return true;
}
bool nl_h_custody_result_world_present(const NLCheckedFragment *parent,
                                       NLCheckedNodeId call)
{
    const struct NLHOriginOwner *o = parent ? parent->h_origin : NULL;
    const CustodyParent *p = custody_parent(o, parent);
    if (!p)
        return false;
    /* Inspect only canonical coverage, not mutable worlds or display tables.
     * Authentication still belongs to nl_h_custody_result_valid. */
    for (const CustodyEdge *e = p->edges; e; e = e->next)
        if (e->state == COMMITTED && e->role == NL_CUSTODY_BODY &&
            e->site == call && e->result_sealed && e->call_nodes)
            return world_bytes_present(o, e->child);
    return false;
}
NLEntryEvidence nl_h_custody_entry_evidence(const NLCheckedFragment *root)
{
    if (!nl_h_custody_validate(root) || !root->h_origin->published ||
        root->h_origin->aborted)
        return NL_ENTRY_EVIDENCE_INVALID;
    const struct NLHOriginOwner *o = root->h_origin;
    const CustodyParent *p = custody_parent(o, root);
    for (const CustodyEdge *e = p->edges; e; e = e->next) {
        if (e->role != NL_CUSTODY_BODY || !e->result_sealed)
            continue;
        if (e->site != root->root || !same_node(root, e->site, &e->call_view) ||
            !sealed_tree_valid(o, e->child))
            return NL_ENTRY_EVIDENCE_INVALID;
        if (!e->call_nodes)
            return NL_ENTRY_EVIDENCE_NODES;
        return world_bytes_present(o, e->child) ? NL_ENTRY_EVIDENCE_WORLD
                                                : NL_ENTRY_EVIDENCE_INVALID;
    }
    return NL_ENTRY_EVIDENCE_UNSEALED;
}
static bool observed_arm(const struct NLHOriginOwner *o, const CustodyEdge *e,
                         const NLCheckedFragment *view)
{
    const NLCheckedFragment *original = e->child;
    /* A borrowed structural observation is not a second CHECK child. A real
     * member of either owner, a different world, or a different child table
     * cannot substitute for this original. Node contents remain inputs to the
     * existing semantic consumer; this grants no ownership or H authority. */
    if (!view || custody_parent(o, view) || view->h_origin != o ||
        view->context != e->world || view->source != original->source ||
        view->root != original->root || view->count != original->count ||
        view->capacity != original->capacity || (view->count && !view->nodes) ||
        view->body_owner != original->body_owner ||
        view->if_parent != original->if_parent ||
        view->if_parent_node != original->if_parent_node ||
        view->if_arm_index != original->if_arm_index ||
        view->branch_value_prefix != original->branch_value_prefix ||
        view->branch_fact_prefix != original->branch_fact_prefix ||
        view->arms != original->arms ||
        view->arm_count != original->arm_count ||
        view->bodies != original->bodies ||
        view->body_calls != original->body_calls ||
        view->body_count != original->body_count)
        return false;
    return true;
}
static bool custody_storage_matches(const struct NLHOriginOwner *o,
                                    const CustodyParent *p)
{
    const NLCheckedFragment *f = p->fragment;
    /* Entry wrappers can release their synthetic call spelling after taking
     * the context. Retained function and arm sources are still live. */
    const bool source_matches = (f == o->root && !f->source &&
                                 f->destroy_context == nl_semantic_destroy) ||
                                f->source == p->source;
    return f->h_origin == o && f->context == p->world && source_matches &&
           f->arm_count == p->arm_count && f->body_count == p->body_count &&
           f->arms == p->arms && f->bodies == p->bodies &&
           f->body_calls == p->calls && p->arm_count <= p->arm_capacity &&
           p->body_count <= p->body_capacity &&
           p->body_count <= p->call_capacity;
}
NLCheckStatus nl_h_custody_link_usize_actual(NLCheckedFragment *f,
                                             NLCheckedNodeId enclosing_call,
                                             NLCheckedNodeId first,
                                             NLCheckedNodeId second)
{
    const struct NLHOriginOwner *o = f ? f->h_origin : NULL;
    const CustodyParent *p = custody_parent(o, f);
    if (!p || o->published || o->aborted || p->nodes_sealed ||
        !custody_storage_matches(o, p) || !enclosing_call ||
        enclosing_call >= first || first >= second)
        return NL_CHECK_INTERNAL_ERROR;
    const NLCheckedNodeView *outer = nl_checked_node_view(f, enclosing_call);
    const NLCheckedNodeView *early = nl_checked_node_view(f, first);
    const NLCheckedNodeView *later = nl_checked_node_view(f, second);
    const NLTypeId type = nl_semantic_core_type(f->context, NL_TYPE_USIZE);
    const NLTypeId boolean = nl_semantic_core_type(f->context, NL_TYPE_BOOL);
    if (!type || !boolean || !outer ||
        outer->kind != NL_CHECKED_REGISTERED_CALL || !outer->body_backed ||
        outer->terminates || outer->result_count ||
        outer->argument_count != 1 || outer->first_argument != first ||
        !early || early->kind != NL_CHECKED_REGISTERED_CALL ||
        !early->body_backed || early->next_argument || early->terminates ||
        early->type != type || early->parameter_type != type ||
        early->result_count != 1 || early->results[0].type != type || !later ||
        later->next_argument || later->terminates ||
        (later->type != type && later->type != boolean) ||
        later->parameter_type != later->type || later->result_count != 1 ||
        later->results[0].type != later->type)
        return NL_CHECK_INTERNAL_ERROR;

    for (CustodyEdge *e = p->edges; e; e = e->next) {
        if (e->role != NL_CUSTODY_BODY || e->site != first)
            continue;
        if (e->state != COMMITTED || e->slot >= p->body_count ||
            p->calls[e->slot] != first || p->bodies[e->slot] != e->child ||
            e->world != p->world)
            return NL_CHECK_INTERNAL_ERROR;
        if (e->result_sealed && !e->call_nodes) {
            /* The callee result was sealed at return, before the caller
             * evaluated the next argument. Authenticate every original byte
             * before completing the same one-time link in both views. */
            if (!same_node(f, first, &e->call_view))
                return NL_CHECK_INTERNAL_ERROR;
            e->call_view.next_argument = second;
        }
        f->nodes[first - 1].next_argument = second;
        return NL_CHECK_OK;
    }
    return NL_CHECK_INTERNAL_ERROR;
}

static bool validate_custody(const NLCheckedFragment *root, bool observation,
                             const NLSemanticContext *candidate)
{
    const struct NLHOriginOwner *o = root ? root->h_origin : NULL;
    if (!o || o->root != root || !custody_parent(o, root) ||
        (candidate && o->published) ||
        (!observation && !result_plans_valid(&o->plans)))
        return false;
    WorldWalk walk = {0};
    for (const CustodyParent *p = o->parents; p; p = p->next) {
        const NLCheckedFragment *f = p->fragment;
        /* Counts and allocation bases precede every view access. Canonical
         * endpoints alone select the next parent, never a challenged getter. */
        if (!custody_storage_matches(o, p))
            return false;
        /* A published result seal cannot fall back to an unsealed emitter
         * profile when its displayed nodes are changed. Historical getters
         * still observe through the separate observation path. Count/base
         * authentication in issued_nodes_valid precedes any node read. */
        const NLSemanticContext *world =
            candidate && p->world == root->context ? candidate : p->world;
        if (!observation && p->nodes_sealed &&
            (!issued_nodes_valid(p) || !issued_state_valid(p, world, &walk)))
            return false;
        size_t arms = 0, bodies = 0;
        for (const CustodyEdge *e = p->edges; e; e = e->next) {
            if (e->state != COMMITTED || !custody_parent(o, e->child))
                return false;
            if (e->role == NL_CUSTODY_ARM) {
                if (e->slot >= p->arm_count)
                    return false;
                const NLCheckedArm *v = &p->arms[e->slot];
                if ((v->artifact != e->child &&
                     (!observation || o->count ||
                      !observed_arm(o, e, v->artifact))) ||
                    v->match != e->site || v->context_origin != e->world)
                    return false;
                ++arms;
            } else if (e->role == NL_CUSTODY_BODY) {
                if (e->slot >= p->body_count ||
                    p->bodies[e->slot] != e->child ||
                    p->calls[e->slot] != e->site ||
                    (!observation && !call_nodes_valid(f, e)))
                    return false;
                ++bodies;
            } else if (e->role != NL_CUSTODY_OWNER_ALTERNATE || e->slot ||
                       e->site || e->world == p->world ||
                       e->child->source != f->source) {
                return false;
            }
            if (e->child->context != e->world)
                return false;
        }
        if (arms != p->arm_count || bodies != p->body_count)
            return false;
    }
    return true;
}
bool nl_h_custody_validate(const NLCheckedFragment *root)
{
    /* Emission/source authority always requires actual canonical membership,
     * including zero-H-site entries. Observations never satisfy this check. */
    return (root && root->h_origin && root->h_origin->root == root &&
            root->h_origin->held) ||
           validate_custody(root, false, NULL);
}
void nl_h_custody_hold(const NLCheckedFragment *root)
{
    if (root && root->h_origin && root->h_origin->root == root)
        root->h_origin->held = nl_h_custody_validate(root);
}
void nl_h_custody_release(const NLCheckedFragment *root)
{
    if (root && root->h_origin)
        root->h_origin->held = false;
}
bool nl_h_custody_validate_candidate(const NLCheckedFragment *root,
                                     const NLSemanticContext *candidate)
{
    /* CHECK's final precommit validation uses the real unpublished candidate.
     * Published consumers cannot substitute a world through this entry point.
     */
    return candidate && validate_custody(root, false, candidate);
}
/* CHECK attaches parents before their BODY and ARM children. Looking only at
 * older members follows the canonical ownership order and cannot cycle. */
static const CustodyEdge *incoming_edge(const CustodyParent *child,
                                        const CustodyParent **parent)
{
    for (const CustodyParent *p = child->next; p; p = p->next)
        for (const CustodyEdge *e = p->edges; e; e = e->next)
            if (e->state != DETACHED && e->child == child->fragment) {
                *parent = p;
                return e;
            }
    return NULL;
}

static const CustodyEdge *body_invocation(const struct NLHOriginOwner *o,
                                          const CustodyParent *body,
                                          const CustodyParent **caller)
{
    const CustodyEdge *e = incoming_edge(body, caller);
    if (!e || e->role != NL_CUSTODY_BODY ||
        !custody_storage_matches(o, *caller) || e->world != body->world ||
        (*caller)->world != body->world)
        return NULL;
    const CustodyParent *p = *caller;
    if (e->state == COMMITTED)
        return e->slot < p->body_count &&
                       p->bodies[e->slot] == body->fragment &&
                       p->calls[e->slot] == e->site
                   ? e
                   : NULL;
    return !o->published && e->state == PENDING && e->slot == p->body_count &&
                   e->slot < p->body_capacity && e->slot < p->call_capacity
               ? e
               : NULL;
}

static bool custody_reaches_root(const struct NLHOriginOwner *o,
                                 const CustodyParent *p)
{
    while (p->fragment != o->root) {
        const CustodyEdge *link = incoming_edge(p, &p);
        if (!link || link->state != COMMITTED)
            return false;
    }
    return true;
}

const NLCheckedFragment *
nl_h_custody_body_caller(const NLCheckedFragment *f,
                         const NLSemanticContext *working,
                         NLCheckedNodeId *call)
{
    const struct NLHOriginOwner *o = f ? f->h_origin : NULL;
    const CustodyParent *body = custody_parent(o, f);
    if (!body || !working || !call || o->aborted ||
        !custody_storage_matches(o, body) || !custody_parent(o, o->root))
        return NULL;
    if (o->published &&
        (body->world != working || !custody_reaches_root(o, body) ||
         !nl_h_custody_validate(o->root) ||
         !nl_h_custody_result_world_present(o->root, o->root->root)))
        return NULL;
    const CustodyParent *caller = NULL;
    const CustodyEdge *e = body_invocation(o, body, &caller);
    if (!e || (e->state == COMMITTED &&
               !nl_h_custody_result_valid(caller->fragment, e->site)))
        return NULL;
    *call = e->site;
    return caller->fragment;
}

bool nl_h_custody_is_body(const NLCheckedFragment *f)
{
    const struct NLHOriginOwner *o = f ? f->h_origin : NULL;
    const CustodyParent *body = custody_parent(o, f);
    if (!body || !custody_storage_matches(o, body))
        return false;
    const CustodyParent *caller = NULL;
    const CustodyEdge *edge = incoming_edge(body, &caller);
    if (edge)
        return edge->role == NL_CUSTODY_BODY;
    /* A registered body can recheck its retained event during definition
     * checking, before run_body reserves the call edge. Its still-attached
     * fragment borrows an existing world. An IF arm owns a distinct fork. */
    if (o->published || o->root == f || f->destroy_context || !body->world)
        return false;
    for (const CustodyParent *p = body->next; p; p = p->next)
        if (p->world == body->world && custody_storage_matches(o, p))
            return true;
    return false;
}

static bool custody_if_arm_edge(const CustodyParent *body, const CustodyEdge *e)
{
    if (e->state != COMMITTED || e->slot >= body->arm_count)
        return false;
    const NLCheckedArm *arm = &body->arms[e->slot];
    return arm->artifact == e->child && arm->match == e->site &&
           arm->context_origin == e->world;
}

const NLCheckedFragment *
nl_h_custody_if_body(const NLCheckedFragment *arm,
                     const NLCheckedFragment *if_parent, size_t *function)
{
    const struct NLHOriginOwner *o = arm ? arm->h_origin : NULL;
    const CustodyParent *child = custody_parent(o, arm);
    if (!child || !custody_parent(o, o->root) ||
        !custody_storage_matches(o, child) || !child->world ||
        (o->published && !nl_h_custody_validate(o->root)))
        return NULL;
    const CustodyParent *body = NULL;
    const CustodyEdge *edge = incoming_edge(child, &body);
    if (!edge || edge->role != NL_CUSTODY_ARM ||
        !custody_storage_matches(o, body) || !custody_if_arm_edge(body, edge) ||
        edge->world != child->world || body->world == child->world ||
        body->source != child->source || arm->if_parent != body->fragment ||
        arm->if_parent_node != edge->site || arm->if_arm_index >= 2 ||
        (if_parent && if_parent != body->fragment) ||
        (!o->published && (!if_parent || o->aborted)))
        return NULL;

    /* source_if commits then and else in consecutive slots of this site.
     * The displayed arm index cannot choose another canonical child. */
    const CustodyEdge *sibling = NULL;
    for (const CustodyEdge *e = body->edges; e; e = e->next) {
        if (e == edge || e->role != NL_CUSTODY_ARM || e->site != edge->site)
            continue;
        if (sibling || !custody_if_arm_edge(body, e))
            return NULL;
        sibling = e;
    }
    if (!sibling || !sibling->world || sibling->world == child->world ||
        sibling->world == body->world ||
        (arm->if_arm_index == 0 ? edge->slot + 1 != sibling->slot
                                : sibling->slot + 1 != edge->slot))
        return NULL;
    const CustodyParent *other = custody_parent(o, sibling->child);
    if (!other || !custody_storage_matches(o, other) ||
        other->world != sibling->world || other->source != body->source)
        return NULL;

    const CustodyParent *caller = NULL;
    const CustodyEdge *invocation = body_invocation(o, body, &caller);
    if (!invocation)
        return NULL;
    /* An outer invocation can still be under construction during CHECK. Once
     * published, the authenticated call must be reachable from the real root.
     */
    if (o->published && !custody_reaches_root(o, caller))
        return NULL;
    const NLCheckedNodeView *call =
        nl_checked_node_view(caller->fragment, invocation->site);
    if (!call || call->kind != NL_CHECKED_REGISTERED_CALL ||
        !call->body_backed || call->terminates || !call->function)
        return NULL;
    *function = call->function;
    return body->fragment;
}

bool nl_h_custody_normal_if_edge(const NLCheckedFragment *owner,
                                 NLCheckedNodeId id, size_t index,
                                 const NLCheckedFragment *arm,
                                 const NLSemanticContext *post,
                                 NLCheckedResult result)
{
    const struct NLHOriginOwner *o = owner ? owner->h_origin : NULL;
    const CustodyParent *edge = o && arm ? custody_parent(o, arm) : NULL;
    if (!edge || !o->published || index >= 2 || !edge->issued_state ||
        !nl_h_custody_validate(o->root) ||
        nl_checked_if_arm(owner, id, index) != arm || arm->if_parent != owner ||
        arm->if_parent_node != id || arm->if_arm_index != index ||
        edge->world != post || !sealed_tree_valid(o, arm))
        return false;
    const NLCheckedNodeView *root = nl_checked_node_view(arm, arm->root);
    if (!root || root->kind != NL_CHECKED_IF_ARM || root->terminates ||
        root->type != result.type)
        return false;
    if (!root->result_count)
        return result.type == 1 && !result.value;
    NLSemanticValueView package;
    return root->result_count == 1 && root->results[0].type == result.type &&
           root->results[0].value == result.value &&
           nl_semantic_value_view(post, result.value, &package) &&
           package.type == result.type;
}

static CustodyEdge *custody_arm(const CustodyParent *p, NLCheckedNodeId id,
                                const NLCheckedFragment *arm)
{
    for (CustodyEdge *e = p ? p->edges : NULL; e; e = e->next)
        if (e->child == arm && e->role == NL_CUSTODY_ARM && e->site == id &&
            e->state == COMMITTED && e->slot < p->arm_count &&
            p->arms[e->slot].artifact == arm && p->arms[e->slot].match == id &&
            p->arms[e->slot].context_origin == e->world)
            return e;
    return NULL;
}

NLCheckStatus nl_h_custody_merge_arm_exits(NLCheckedFragment *owner,
                                           NLCheckedNodeId id,
                                           const NLCheckedFragment *arm)
{
    CustodyParent *p = owner ? custody_parent(owner->h_origin, owner) : NULL;
    CustodyEdge *e = custody_arm(p, id, arm);
    if (!e || owner->h_origin->published || p->nodes_sealed || e->exit_count ||
        arm->source != p->source || arm->context != e->world)
        return NL_CHECK_INTERNAL_ERROR;
    const size_t count = nl_control_exits_count(arm->exits);
    if (!count)
        return NL_CHECK_OK;
    const size_t first = nl_control_exits_count(owner->exits);
    const NLCheckStatus status =
        nl_control_exits_union(&owner->exits, arm->exits);
    if (status == NL_CHECK_OK) {
        e->first_exit = first;
        e->exit_count = count;
    }
    return status;
}

static const CustodyEdge *arm_exit_projection(const NLCheckedFragment *owner,
                                              NLCheckedNodeId id, size_t index,
                                              const NLCheckedFragment *arm)
{
    const CustodyParent *p =
        owner ? custody_parent(owner->h_origin, owner) : NULL;
    const CustodyEdge *e = custody_arm(p, id, arm);
    if (!e || !e->exit_count || owner->source != p->source ||
        arm->source != p->source || arm->context != e->world ||
        nl_checked_match_arm(owner, id, index) != arm ||
        !nl_control_exit_projection_valid(owner->exits, e->first_exit,
                                          arm->exits, e->exit_count))
        return NULL;
    return e;
}

bool nl_h_custody_arm_exit_projection(const NLCheckedFragment *owner,
                                      NLCheckedNodeId id, size_t index,
                                      const NLCheckedFragment *arm,
                                      size_t *first)
{
    const CustodyEdge *e = arm_exit_projection(owner, id, index, arm);
    if (!e || !first)
        return false;
    *first = e->first_exit;
    return true;
}

bool nl_h_custody_consume_arm_exits(const NLCheckedFragment *owner,
                                    NLCheckedNodeId id, size_t index,
                                    const NLCheckedFragment *arm, size_t *next)
{
    const CustodyEdge *e = arm_exit_projection(owner, id, index, arm);
    if (!e || !next || *next != e->first_exit)
        return false;
    *next = e->first_exit + e->exit_count;
    return true;
}

NLCheckStatus nl_h_custody_record_copy_match_join(
    NLCheckedFragment *owner, NLCheckedNodeId id,
    const NLSemanticContext *world, NLPlaceId target)
{
    CustodyParent *p = owner ? custody_parent(owner->h_origin, owner) : NULL;
    const NLCheckedNodeView *choice = nl_checked_node_view(owner, id);
    CustodyEdge *first = custody_arm(p, id, nl_checked_match_arm(owner, id, 0));
    if (!first || owner->h_origin->published || p->nodes_sealed ||
        first->copy_join.issued || !world || target > world->place_count ||
        !choice || choice->kind != NL_CHECKED_MATCH || choice->terminates ||
        choice->normal_frame_unchanged || choice->tail ||
        choice->result_count != (choice->type != nl_semantic_unit_type(world)))
        return NL_CHECK_INTERNAL_ERROR;
    if (target) {
        const NLSemanticPlaceView *place = &world->places[target - 1];
        if (!place->live || !place->current_value || !place->current_fact)
            return NL_CHECK_INTERNAL_ERROR;
        first->copy_join.target = target;
        first->copy_join.incarnation = place->incarnation;
        first->copy_join.current = place->current_value;
        first->copy_join.fact = place->current_fact;
    }
    first->copy_join.issued = true;
    first->copy_join.result =
        (NLCheckedResult){choice->type, choice->results[0].value};
    return NL_CHECK_OK;
}

bool nl_h_custody_copy_match_join(const NLCheckedFragment *owner,
                                  NLCheckedNodeId id)
{
    const struct NLHOriginOwner *o = owner ? owner->h_origin : NULL;
    const CustodyParent *p = custody_parent(o, owner);
    if (!p || !o->published || !p->issued_state ||
        !nl_h_custody_validate(o->root))
        return false;
    /* The sealed graph authenticates the real arms and their worlds. This
     * receipt belongs to the choice, even when its first arm is a Return. */
    const CustodyEdge *e =
        custody_arm(p, id, nl_checked_match_arm(owner, id, 0));
    const NLCheckedNodeView *choice = nl_checked_node_view(owner, id);
    const NLSemanticContext *world = owner->context;
    if (!e || !e->copy_join.issued || !choice ||
        choice->type != e->copy_join.result.type ||
        choice->result_count != (e->copy_join.result.value != 0) ||
        choice->results[0].value != e->copy_join.result.value)
        return false;
    if (!e->copy_join.target)
        return true;
    if (e->copy_join.target > world->place_count || !e->copy_join.current ||
        e->copy_join.current > world->value_count ||
        e->copy_join.fact > world->last_value_fact)
        return false;
    const NLSemanticPlaceView *place = &world->places[e->copy_join.target - 1];
    /* The place can hold a later root since. */
    if (place->incarnation < e->copy_join.incarnation ||
        world->values[e->copy_join.current - 1].type != place->type)
        return false;
    return true;
}

bool nl_h_origin_has_sites(const NLCheckedFragment *root)
{
    return root && root->h_origin && root->h_origin->count != 0;
}
bool nl_h_custody_borrow_valid(const NLCheckedFragment *f)
{
    /* Getters lend a view to the existing structural verifier, not an owned
     * child receipt. Count/base guards and all BODY identities
     * remain strict. H-site entries retain strict ARM identity too; the H/C17
     * entry and branch consumers separately use nl_h_custody_validate and the
     * original H witness. CHECK's unpublished local prefixes stay trusted. */
    if (!f || !f->h_origin || !f->h_origin->published)
        return true;
    const struct NLHOriginOwner *o = f->h_origin;
    if (!o->held && !validate_custody(o->root, true, NULL))
        return false;
    if (custody_parent(o, f))
        return true;
    /* A nonmember may only be the already checked current ARM observation.
     * An unrelated shallow parent cannot borrow the root's valid counts. */
    for (const CustodyParent *p = o->parents; p; p = p->next)
        for (const CustodyEdge *e = p->edges; e; e = e->next)
            if (e->role == NL_CUSTODY_ARM && p->arms[e->slot].artifact == f)
                return true;
    return false;
}
bool nl_h_custody_destroy_children(NLCheckedFragment *f)
{
    if (!f->h_origin)
        return false;
    CustodyParent *p = custody_parent(f->h_origin, f);
    if (!p)
        return true;
    for (CustodyEdge *e = p->edges; e; e = e->next)
        if (e->state == COMMITTED) {
            e->state = DETACHED;
            nl_checked_destroy(e->child);
        }
    free(p->arms);
    free(p->bodies);
    free(p->calls);
    p->arms = NULL;
    p->bodies = NULL;
    p->calls = NULL;
    return true;
}
static HSite *site_at(struct NLHOriginOwner *o, size_t index)
{
    const size_t inline_count = sizeof(o->sites) / sizeof(*o->sites);
    return index < inline_count ? &o->sites[index]
                                : &o->additional_sites[index - inline_count];
}

static HSite *site(struct NLHOriginOwner *o, const NLCheckedFragment *parent,
                   NLCheckedNodeId match)
{
    if (o)
        for (size_t i = 0; i < o->count; ++i) {
            HSite *p = site_at(o, i);
            if (p->parent == parent && p->match == match)
                return p;
        }
    return NULL;
}
NLCheckStatus nl_h_origin_site(NLCheckedFragment *root,
                               NLCheckedFragment *invocation,
                               NLCheckedNodeId call, NLCheckedFragment *parent,
                               NLCheckedNodeId match, NLCheckedNodeId trial,
                               const NLSemanticContext *cut)
{
    if (!root || !invocation || !invocation->body_owner || !parent || !cut)
        return NL_CHECK_INTERNAL_ERROR;
    struct NLHOriginOwner *o = root->h_origin;
    if (!o || parent->h_origin != o || invocation->h_origin != o)
        return NL_CHECK_INTERNAL_ERROR;
    if (!o->invocation) {
        NLCheckStatus s = nl_body_retain(invocation->body_owner);
        if (s != NL_CHECK_OK)
            return s;
        o->invocation = invocation;
        o->plan = invocation->body_owner;
        o->source = invocation->source;
        o->call = call;
    }
    if (o->invocation != invocation) {
        o->aborted = true;
        return NL_CHECK_OK;
    }
    const size_t inline_count = sizeof(o->sites) / sizeof(*o->sites);
    if (o->count == inline_count + o->additional_capacity) {
        if (o->additional_capacity > SIZE_MAX / sizeof(HSite) / 2)
            return NL_CHECK_RESOURCE_LIMIT;
        const size_t capacity =
            o->additional_capacity ? 2 * o->additional_capacity : inline_count;
        HSite *sites = realloc(o->additional_sites, capacity * sizeof(*sites));
        if (!sites)
            return NL_CHECK_OUT_OF_MEMORY;
        o->additional_sites = sites;
        o->additional_capacity = capacity;
    }
    HSite *p = site_at(o, o->count++);
    *p = (HSite){.parent = parent,
                 .world_owner = parent->context,
                 .source = parent->source,
                 .match = match,
                 .trial = trial,
                 .trial_view = *nl_checked_node_view(parent, trial),
                 .bindings = cut->binding_count,
                 .values = cut->value_count,
                 .places = cut->place_count,
                 .regions = cut->region_count,
                 .domains = cut->domain_count,
                 .scopes = cut->scope_count,
                 .incarnation = cut->last_incarnation,
                 .fact = cut->last_value_fact};
    parent->h_origin = o;
    return NL_CHECK_OK;
}
void nl_h_origin_fork(NLCheckedFragment *parent, NLCheckedNodeId match,
                      size_t ordinal, NLCheckedFragment *child)
{
    HSite *p = site(parent->h_origin, parent, match);
    if (!p || ordinal > 1)
        return;
    p->edges[ordinal] = (HEdge){
        .child = child, .world = child->context, .source = child->source};
    child->h_origin = parent->h_origin;
}
void nl_h_origin_arm(NLCheckedFragment *parent, NLCheckedNodeId match,
                     size_t ordinal, NLCheckedFragment *child)
{
    HSite *p = site(parent->h_origin, parent, match);
    if (!p || ordinal > 1)
        return;
    HEdge *a = &p->edges[ordinal];
    if (a->child != child || a->world != child->context)
        return;
    a->root = child->root;
    a->arm_view = *nl_checked_node_view(child, a->root);
    a->grant = a->arm_view.initializer;
    a->grant_view = *nl_checked_node_view(child, a->grant);
    a->checked = true;
}
void nl_h_origin_take_arm(NLCheckedFragment *parent, NLCheckedNodeId match,
                          size_t ordinal, size_t slot)
{
    HSite *p = site(parent->h_origin, parent, match);
    if (p && ordinal < 2 && p->edges[ordinal].checked) {
        p->edges[ordinal].slot = slot;
        p->edges[ordinal].owned = true;
    }
}
void nl_h_origin_finish_site(NLCheckedFragment *parent, NLCheckedNodeId match)
{
    HSite *p = site(parent->h_origin, parent, match);
    if (p) {
        p->match_view = *nl_checked_node_view(parent, match);
        if (p->match_view.captured_frame_closed &&
            parent->captured_match == match)
            p->closed_prefix = parent->captured_post;
        p->complete = p->edges[0].owned && p->edges[1].owned;
    }
}
void nl_h_origin_take_body(NLCheckedFragment *parent, NLCheckedFragment *body,
                           NLCheckedNodeId call, size_t slot)
{
    struct NLHOriginOwner *o = parent->h_origin;
    if (o && o->root == parent && o->invocation == body && o->call == call) {
        o->body_slot = slot;
        o->call_view = *nl_checked_node_view(parent, call);
        o->body_owned = true;
    }
}
void nl_h_origin_close(NLCheckedFragment *root)
{
    struct NLHOriginOwner *o = root->h_origin;
    if (o && o->root == root)
        o->published = true;
    if (o && o->root == root && o->body_owned && !o->aborted &&
        root->root == o->call) {
        bool complete = o->count > 0;
        for (size_t i = 0; i < o->count; ++i) {
            const HSite *p = site_at(o, i);
            complete &= p->complete && !p->released;
        }
        o->closed = complete;
    }
}
static bool same_node(const NLCheckedFragment *f, NLCheckedNodeId id,
                      const NLCheckedNodeView *saved)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, id);
    return v && !memcmp(v, saved, sizeof(*v));
}
static bool origin_validate(const NLCheckedFragment *root,
                            const NLCheckedFragment *first_site_owner)
{
    const struct NLHOriginOwner *o = root ? root->h_origin : NULL;
    if (!first_site_owner || !nl_h_custody_validate(root) || !o->closed ||
        o->count > sizeof(o->sites) / sizeof(*o->sites) || o->aborted ||
        root->context != o->registration || root->root != o->call ||
        !o->body_owned || o->body_slot >= root->body_count ||
        root->bodies[o->body_slot] != o->invocation ||
        root->body_calls[o->body_slot] != o->call ||
        !same_node(root, o->call, &o->call_view))
        return false;
    /* Authenticate the whole expected ancestry first, before dereferencing
     * any child endpoint selected by the mutable view. */
    for (size_t i = 0; i < o->count; ++i) {
        const HSite *p = &o->sites[i];
        const NLCheckedFragment *expected =
            i == 0 ? first_site_owner : o->sites[0].edges[1].child;
        if (!p->complete || p->released || p->parent != expected)
            return false;
        for (size_t j = 0; j < 2; ++j) {
            const HEdge *a = &p->edges[j];
            if (!a->owned || !a->checked || a->slot >= expected->arm_count)
                return false;
            const NLCheckedArm *view = &expected->arms[a->slot];
            if (view->match != p->match || view->artifact != a->child ||
                view->context_origin != a->world ||
                nl_checked_match_arm(expected, p->match, j) != a->child)
                return false;
        }
    }
    if (o->invocation->body_owner != o->plan ||
        o->invocation->source != o->source || o->plan->source != o->source ||
        !first_site_owner->body_owner ||
        first_site_owner->source != first_site_owner->body_owner->source)
        return false;
    for (size_t i = 0; i < o->count; ++i) {
        const HSite *p = &o->sites[i];
        if (p->parent->context != p->world_owner ||
            p->parent->source != p->source ||
            p->source != first_site_owner->source ||
            !same_node(p->parent, p->trial, &p->trial_view) ||
            !same_node(p->parent, p->match, &p->match_view) ||
            p->match_view.kind != NL_CHECKED_MATCH ||
            p->match_view.initializer != p->trial ||
            p->trial_view.kind != NL_CHECKED_TRY_ALLOCATE_ONE)
            return false;
        for (size_t j = 0; j < 2; ++j) {
            const HEdge *a = &p->edges[j];
            if (a->child->context != a->world ||
                a->child->source != a->source || a->source != p->source ||
                a->child->root != a->root ||
                !same_node(a->child, a->root, &a->arm_view) ||
                !same_node(a->child, a->grant, &a->grant_view) ||
                a->arm_view.kind != NL_CHECKED_MATCH_ARM ||
                a->arm_view.variant != j + 1 ||
                a->grant_view.allocation_success != (j == 1))
                return false;
        }
    }
    return true;
}

static bool copy_closed_prefix(const HSite *p)
{
    const NLSemanticContext *closed = p->closed_prefix;
    const NLBackingRegionId backing = p->match_view.captured_backing;
    if (!closed || p->parent->captured_post != closed ||
        p->parent->captured_match != p->match || !p->match_view.normal_arms ||
        !backing || backing > p->regions ||
        closed->region_count != p->regions ||
        closed->regions[backing - 1].view.live)
        return false;
    const NLCheckedNodeView unit = {.type = 1};
    for (size_t i = 0; i < 2; ++i) {
        const HEdge *edge = &p->edges[i];
        if (edge->arm_view.terminates)
            continue;
        if (edge->arm_view.normal_frame_unchanged ||
            !nl_allocated_post_matches(closed, edge->world, &unit))
            return false;
        for (size_t j = closed->scope_count; j < edge->world->scope_count; ++j)
            if (edge->world->scopes[j].active)
                return false;
    }
    return true;
}

bool nl_h_origin_copy_arms(const NLCheckedFragment *entry,
                           const NLCheckedFragment *parent, NLCheckedNodeId id,
                           const NLCheckedFragment *arms[2])
{
    struct NLHOriginOwner *o = entry ? entry->h_origin : NULL;
    if (!o || o->root != entry || !o->closed || o->aborted || !parent ||
        parent->h_origin != o || !nl_h_custody_validate(entry) ||
        !nl_h_custody_result_world_present(entry, entry->root))
        return false;
    const HSite *p = site(o, parent, id);
    const CustodyParent *owner = custody_parent(o, parent);
    if (!p || !p->complete || p->released || !owner ||
        !custody_reaches_root(o, owner) || parent->context != p->world_owner ||
        parent->source != p->source ||
        !same_node(parent, p->trial, &p->trial_view) ||
        !same_node(parent, id, &p->match_view) ||
        p->match_view.kind != NL_CHECKED_MATCH ||
        p->match_view.initializer != p->trial ||
        p->match_view.normal_arms > 2 ||
        p->match_view.terminates != (p->match_view.normal_arms == 0) ||
        (p->match_view.normal_arms &&
         p->match_view.normal_frame_unchanged ==
             p->match_view.captured_frame_closed &&
         !nl_h_custody_copy_match_join(parent, id)) ||
        p->trial_view.kind != NL_CHECKED_TRY_ALLOCATE_ONE ||
        !nl_allocated_copy_type(p->world_owner,
                                p->trial_view.allocation_target))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const HEdge *a = &p->edges[i];
        if (!a->owned || !a->checked || a->slot >= owner->arm_count ||
            owner->arms[a->slot].artifact != a->child ||
            owner->arms[a->slot].match != id ||
            nl_checked_match_arm(parent, id, i) != a->child ||
            a->child->context != a->world || a->child->source != p->source ||
            a->child->root != a->root ||
            !same_node(a->child, a->root, &a->arm_view) ||
            !same_node(a->child, a->grant, &a->grant_view) ||
            a->arm_view.kind != NL_CHECKED_MATCH_ARM ||
            a->arm_view.initializer != a->grant ||
            a->arm_view.variant != i + 1 ||
            a->grant_view.kind != NL_CHECKED_TRY_ALLOCATE_ONE ||
            a->grant_view.allocation_success != (i == 1) ||
            a->grant_view.allocation_target !=
                p->trial_view.allocation_target ||
            a->grant_view.allocation_size != p->trial_view.allocation_size ||
            a->grant_view.allocation_alignment !=
                p->trial_view.allocation_alignment ||
            a->grant_view.backing != (i ? p->regions + 1 : 0))
            return false;
        arms[i] = a->child;
    }
    return !p->match_view.captured_frame_closed || copy_closed_prefix(p);
}

bool nl_h_origin_copy_sites(const NLCheckedFragment *entry)
{
    struct NLHOriginOwner *o = entry ? entry->h_origin : NULL;
    if (!o || o->root != entry || !o->closed || !o->count)
        return false;
    for (size_t i = 0; i < o->count; ++i) {
        const HSite *p = site_at(o, i);
        if (!nl_allocated_copy_type(p->world_owner,
                                    p->trial_view.allocation_target))
            return false;
    }
    return true;
}

const NLCheckedFragment *nl_h_origin_copy_parent(const NLCheckedFragment *arm,
                                                 NLCheckedNodeId *id,
                                                 size_t *index)
{
    const struct NLHOriginOwner *o = arm ? arm->h_origin : NULL;
    const CustodyParent *child = custody_parent(o, arm), *parent = NULL;
    const CustodyEdge *edge = child ? incoming_edge(child, &parent) : NULL;
    if (!edge || edge->role != NL_CUSTODY_ARM || edge->state != COMMITTED)
        return NULL;
    const NLCheckedFragment *arms[2];
    if (!nl_h_origin_copy_arms(o->root, parent->fragment, edge->site, arms))
        return NULL;
    for (size_t i = 0; i < 2; ++i)
        if (arms[i] == arm) {
            *id = edge->site;
            *index = i;
            return parent->fragment;
        }
    return NULL;
}
bool nl_h_origin_validate(const NLCheckedFragment *root)
{
    return root && root->h_origin &&
           origin_validate(root, root->h_origin->invocation);
}

bool nl_h_origin_edge(const NLCheckedFragment *root,
                      const NLCheckedFragment *parent, NLCheckedNodeId match,
                      size_t ordinal, const NLCheckedFragment *child)
{
    if (ordinal > 1 || !nl_h_origin_validate(root))
        return false;
    HSite *p = site(root->h_origin, parent, match);
    return p && p->edges[ordinal].child == child;
}
void nl_h_origin_release_fragment(NLCheckedFragment *f)
{
    struct NLHOriginOwner *o = f->h_origin;
    if (!o)
        return;
    CustodyParent **link = &o->parents;
    while (*link && (*link)->fragment != f)
        link = &(*link)->next;
    if (*link) {
        CustodyParent *p = *link;
        *link = p->next;
        while (p->edges) {
            CustodyEdge *e = p->edges;
            p->edges = e->next;
            free(e);
        }
        free(p->issued_nodes);
        issued_state_release(p->issued_world);
        issued_state_release(p->issued_state);
        free(p->unchecked);
        free(p);
    }
    /* No dereferences of child/world/parent endpoints during bookkeeping:
     * earlier local failure cleanup may already have released those objects. */
    if (f == o->root) {
        nl_body_release(o->plan);
        result_plans_release(&o->plans);
        free(o->additional_sites);
        free(o);
    } else {
        for (size_t i = 0; i < o->count; ++i) {
            HSite *p = site_at(o, i);
            if (p->parent == f)
                p->released = true;
        }
        o->closed = false;
        o->aborted = true;
    }
    f->h_origin = NULL;
}

NLHCustodyMark nl_h_custody_mark(const NLCheckedFragment *parent)
{
    const struct NLHOriginOwner *o = parent->h_origin;
    return o ? (NLHCustodyMark){o->count, o->invocation != NULL, o->closed,
                                o->aborted}
             : (NLHCustodyMark){0};
}

void nl_h_custody_discard(NLCheckedFragment *parent, NLCheckedFragment *child,
                          const NLHCustodyMark *mark)
{
    if (!child)
        return;
    nl_checked_destroy(child);
    struct NLHOriginOwner *o = parent->h_origin;
    if (!o)
        return;
    if (o->invocation && !mark->invocation) {
        nl_body_release(o->plan);
        o->invocation = NULL;
        o->plan = NULL;
        o->source = NULL;
        o->call = 0;
    }
    o->count = mark->sites;
    o->closed = mark->closed;
    o->aborted = mark->aborted;
}

/* A body is checked in a copy of the world of its caller, which the caller
 * gets back afterwards. */
NLHLentWorld nl_h_custody_lend_world(NLCheckedFragment *f,
                                     const NLHLentWorld *given)
{
    CustodyParent *const p = custody_parent(f->h_origin, f);
    const CustodyParent *parent = NULL;
    CustodyEdge *const e =
        p ? (CustodyEdge *)(uintptr_t)incoming_edge(p, &parent) : NULL;
    const NLHLentWorld before = {f->context, p ? p->world : NULL,
                                 e ? e->world : NULL};
    f->context = given->fragment;
    if (p)
        p->world = given->member;
    if (e)
        e->world = given->edge;
    return before;
}

/* Takes the last body back out of its caller and releases it. */
void nl_h_custody_drop_body(NLCheckedFragment *parent,
                            const NLHCustodyMark *mark)
{
    CustodyParent *p = custody_parent(parent->h_origin, parent);
    NLCheckedFragment *const child = p->bodies[p->body_count - 1];
    CustodyEdge **link = &p->edges;
    while (*link && (*link)->child != child)
        link = &(*link)->next;
    if (*link) {
        CustodyEdge *const e = *link;
        *link = e->next;
        free(e);
    }
    parent->body_count = --p->body_count;
    nl_h_custody_discard(parent, child, mark);
}

NLCheckStatus nl_h_unchecked_prepare(NLCheckedFragment *f)
{
    CustodyParent *p = f ? custody_parent(f->h_origin, f) : NULL;
    if (!p || p->nodes_sealed || f->h_origin->published)
        return NL_CHECK_INTERNAL_ERROR;
    if (!p->unchecked) {
        p->unchecked = malloc(sizeof(*p->unchecked));
        if (!p->unchecked)
            return NL_CHECK_OUT_OF_MEMORY;
        memset(p->unchecked, 0, sizeof(*p->unchecked));
    }
    return NL_CHECK_OK;
}
NLUncheckedProof *nl_h_unchecked_build(NLCheckedFragment *f)
{
    CustodyParent *p = f ? custody_parent(f->h_origin, f) : NULL;
    return p && !p->nodes_sealed ? p->unchecked : NULL;
}
const NLUncheckedProof *nl_h_unchecked_data(const NLCheckedFragment *f)
{
    const CustodyParent *p = f ? custody_parent(f->h_origin, f) : NULL;
    return p ? p->unchecked : NULL;
}
static bool unchecked_any(const NLCheckedFragment *f, bool assumed_only)
{
    const struct NLHOriginOwner *o = f ? f->h_origin : NULL;
    if (!custody_parent(o, f))
        return false;
    for (const CustodyParent *p = o->parents; p; p = p->next) {
        const NLUncheckedProof *records[] = {
            p->unchecked,
            p->issued_unchecked_present ? &p->issued_unchecked : NULL};
        for (size_t i = 0; i < 2; ++i)
            if (records[i] && records[i]->has_read &&
                (!assumed_only || records[i]->read.assumed_conditions))
                return true;
    }
    return false;
}
bool nl_h_unchecked_machine_only(const NLCheckedFragment *f)
{
    return !unchecked_any(f, true);
}
bool nl_h_unchecked_present(const NLCheckedFragment *f)
{
    return unchecked_any(f, false);
}
bool nl_checked_local_assumption_view(const NLCheckedFragment *f,
                                      NLCheckedNodeId operation,
                                      NLCheckedLocalAssumptionView *out)
{
    /* Historical observation reads the canonical sealed copy, not challenged
     * nodes/world/record storage. It never grants current validity or truth. */
    const CustodyParent *p = f ? custody_parent(f->h_origin, f) : NULL;
    if (!out || !p || !p->nodes_sealed || !p->issued_unchecked_present ||
        !p->issued_unchecked.has_read ||
        p->issued_unchecked.read.operation != operation)
        return false;
    memcpy(out, &p->issued_unchecked.read, sizeof(*out));
    return true;
}
NLCheckedProofClass nl_checked_proof_class(const NLCheckedFragment *f)
{
    const struct NLHOriginOwner *o = f ? f->h_origin : NULL;
    if (!custody_parent(o, f) || !nl_h_custody_validate(o->root) ||
        !nl_h_custody_result_valid(o->root, nl_checked_root(o->root)))
        return NL_CHECKED_PROOF_INVALID;
    return nl_h_unchecked_machine_only(f) ? NL_CHECKED_MACHINE_PROVED
                                          : NL_CHECKED_AUTHOR_PREMISE;
}
NLCheckStatus nl_checked_local_assumption_origin(const NLCheckedFragment *f,
                                                 NLCheckedNodeId operation)
{
    NLCheckedLocalAssumptionView record;
    return nl_checked_local_assumption_view(f, operation, &record) &&
                   nl_checked_proof_class(f) != NL_CHECKED_PROOF_INVALID
               ? NL_CHECK_OK
               : NL_CHECK_SEMANTIC_ERROR;
}
