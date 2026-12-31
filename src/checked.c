#include "h_origin_internal.h"
#include "semantic_internal.h"

#include <assert.h>
#include <stdlib.h>

/* The nodes with one first result, in their order. The nodes after `count`
 * are not in it yet. It has one slot of each kind for every node. */
struct NLIssuedIndex {
    size_t count, capacity;
    NLCheckedNodeId package; /* the last one */
    struct {
        NLCheckedNodeId first, last; /* of the values that share this slot */
        NLCheckedNodeId next;        /* after the node with this index */
        NLCheckedNodeId package;     /* before it */
        NLValueId value;             /* that the node was entered with */
    } slots[];
};

NLCheckStatus nl_checked_add(NLCheckedFragment *fragment,
                             NLCheckedNodeView view, NLCheckedNodeId *out)
{
    if (fragment->count >= NL_SEMANTIC_MAX_ENTRIES) {
        return NL_CHECK_RESOURCE_LIMIT;
    }
    if (fragment->count == fragment->capacity) {
        const size_t capacity =
            fragment->capacity == 0 ? 16 : fragment->capacity * 2;
        struct NLIssuedIndex *const issued =
            realloc(fragment->issued,
                    sizeof(*issued) + capacity * sizeof(issued->slots[0]));
        if (issued == NULL)
            return NL_CHECK_OUT_OF_MEMORY;
        issued->count = 0;
        fragment->issued = issued;
        NLCheckedNodeView *const nodes =
            realloc(fragment->nodes, capacity * sizeof(*nodes));
        if (nodes == NULL) {
            return NL_CHECK_OUT_OF_MEMORY;
        }
        fragment->nodes = nodes;
        fragment->capacity = issued->capacity = capacity;
    }
    fragment->nodes[fragment->count++] = view;
    *out = fragment->count;
    return NL_CHECK_OK;
}

void nl_checked_drop(NLCheckedFragment *fragment, size_t count)
{
    fragment->count = count;
    if (fragment->issued != NULL && fragment->issued->count > count)
        fragment->issued->count = 0;
}

void nl_checked_reissue(NLCheckedFragment *fragment)
{
    fragment->issued->count = 0;
}

/* It copies something that can have parts, or something whose type this world
 * does not know yet. */
static bool package_copy(const NLCheckedFragment *f, const NLCheckedNodeView *n)
{
    NLSemanticTypeView type;
    return n->value_use == NL_VALUE_COPIED &&
           (!nl_semantic_type_view(f->context, n->type, &type) ||
            type.kind == NL_TYPE_NOMINAL || type.kind == NL_TYPE_SUM);
}

static void enter_issued(struct NLIssuedIndex *index,
                         const NLCheckedFragment *f)
{
    if (!index->count) {
        index->package = 0;
        for (size_t i = 0; i < index->capacity; ++i)
            index->slots[i].first = 0;
    }
    for (size_t i = 0; i < index->count; ++i)
        assert(index->slots[i].value == f->nodes[i].results[0].value);
    while (index->count < f->count) {
        const size_t i = index->count++;
        const NLValueId value = f->nodes[i].results[0].value;
        const size_t slot = value & (index->capacity - 1);
        if (index->slots[slot].first)
            index->slots[index->slots[slot].last - 1].next = i + 1;
        else
            index->slots[slot].first = i + 1;
        index->slots[slot].last = i + 1;
        index->slots[i].next = 0;
        index->slots[i].value = value;
        index->slots[i].package = index->package;
        if (package_copy(f, &f->nodes[i]))
            index->package = i + 1;
    }
}

static struct NLIssuedIndex *issued_index(const NLCheckedFragment *f)
{
    /* Nodes went away without nl_checked_drop. */
    assert(!f->issued || f->issued->count <= f->count);
    if (f->count && f->issued->count < f->count)
        enter_issued(f->issued, f);
    return f->issued;
}

NLCheckedNodeId nl_checked_package_copy(const NLCheckedFragment *f,
                                        NLCheckedNodeId before)
{
    const struct NLIssuedIndex *const index = issued_index(f);
    return !index   ? 0
           : before ? index->slots[before - 1].package
                    : index->package;
}

NLCheckedNodeId nl_checked_issued(const NLCheckedFragment *f, NLValueId value,
                                  NLCheckedNodeId after)
{
    const struct NLIssuedIndex *const index = issued_index(f);
    if (!index)
        return 0;
    NLCheckedNodeId id =
        after ? index->slots[after - 1].next
              : index->slots[value & (index->capacity - 1)].first;
    while (id && index->slots[id - 1].value != value)
        id = index->slots[id - 1].next;
    return id;
}

void nl_checked_leave_joins(NLCheckedFragment *fragment, NLJoinRoom *room)
{
    while (fragment->join_rooms != room) {
        NLJoinRoom *const outer = fragment->join_rooms->outer;
        free(fragment->join_rooms);
        fragment->join_rooms = outer;
    }
}

void nl_checked_destroy(NLCheckedFragment *fragment)
{
    if (fragment != NULL) {
        for (size_t i = 0; i < fragment->custody_path_count; ++i)
            nl_checked_destroy(fragment->custody_paths[i]);
        free(fragment->custody_paths);
        if (fragment->destroy_if_fields != NULL)
            fragment->destroy_if_fields(fragment);
        if (fragment->destroy_linear_breaks != NULL)
            fragment->destroy_linear_breaks(fragment);
        if (fragment->destroy_copy_body != NULL)
            fragment->destroy_copy_body(fragment);
        if (fragment->destroy_usize_additions != NULL)
            fragment->destroy_usize_additions(fragment);
        if (fragment->destroy_node_joins != NULL)
            fragment->destroy_node_joins(fragment);
        if (fragment->answer != NULL)
            *fragment->answer = NULL;
        if (fragment->destroy_field_changes != NULL)
            fragment->destroy_field_changes(fragment);
        if (fragment->destroy_captured_closure != NULL)
            fragment->destroy_captured_closure(fragment->captured_closure);
        if (fragment->destroy_owner_entry != NULL)
            fragment->destroy_owner_entry(fragment->owner_entry);
        if (fragment->destroy_captured_post != NULL)
            fragment->destroy_captured_post(fragment->captured_post);
        nl_control_quantity_return_receipt_destroy(fragment);
        nl_control_exits_destroy(fragment->loop_returns);
        nl_control_exits_destroy(fragment->exits);
        nl_control_target_destroy(fragment->function_target);
        nl_loop_header_destroy(fragment->scalar_loop_header);
        free(fragment->loop_relations);
        free(fragment->result_relations);
        if (!nl_h_custody_destroy_children(fragment)) {
            for (size_t i = 0; i < fragment->arm_count; ++i)
                nl_checked_destroy(fragment->arms[i].artifact);
            free(fragment->arms);
            for (size_t i = 0; i < fragment->body_count; ++i)
                nl_checked_destroy(fragment->bodies[i]);
            free(fragment->bodies);
            free(fragment->body_calls);
        }
        free(fragment->array4_issued);
        nl_semantic_destroy(fragment->array4_world);
        nl_semantic_destroy(fragment->array4_read_world);
        while (fragment->array4_more != NULL) {
            NLArray4Capture *capture = fragment->array4_more;
            fragment->array4_more = capture->next;
            free(capture->issued);
            nl_semantic_destroy(capture->world);
            free(capture);
        }
        if (fragment->release_body != NULL)
            fragment->release_body(fragment->body_owner);
        if (fragment->destroy_context != NULL)
            fragment->destroy_context((NLSemanticContext *)fragment->context);
        nl_h_origin_release_fragment(fragment);
        nl_checked_leave_joins(fragment, NULL);
        free(fragment->nodes);
        free(fragment->issued);
        free(fragment);
    }
}

const NLSemanticContext *nl_checked_owner_entry(const NLCheckedFragment *f,
                                                NLCheckedNodeId call)
{
    return f != NULL && call != 0 && f->owner_entry_call == call
               ? f->owner_entry
               : NULL;
}

NLCheckedNodeId nl_checked_root(const NLCheckedFragment *fragment)
{
    return fragment == NULL ? 0 : fragment->root;
}

size_t nl_checked_node_count(const NLCheckedFragment *fragment)
{
    return fragment == NULL ? 0 : fragment->count;
}

const NLCheckedNodeView *nl_checked_node_view(const NLCheckedFragment *fragment,
                                              NLCheckedNodeId id)
{
    return fragment == NULL || id == 0 || id > fragment->count
               ? NULL
               : &fragment->nodes[id - 1];
}

const NLSource *nl_checked_source(const NLCheckedFragment *fragment)
{
    return fragment == NULL ? NULL : fragment->source;
}

const NLSemanticContext *nl_checked_context(const NLCheckedFragment *fragment)
{
    return fragment == NULL ? NULL : fragment->context;
}

const NLSemanticContext *nl_checked_captured_post(const NLCheckedFragment *f,
                                                  NLCheckedNodeId match)
{
    return f != NULL && f->captured_match == match ? f->captured_post : NULL;
}

const NLCheckedFragment *nl_checked_match_arm(const NLCheckedFragment *f,
                                              NLCheckedNodeId match,
                                              size_t index)
{
    if (f != NULL && nl_h_custody_borrow_valid(f))
        for (size_t i = 0; i < f->arm_count; ++i)
            if (f->arms[i].match == match) {
                if (index == 0)
                    return f->arms[i].artifact;
                --index;
            }
    return NULL;
}

const NLCheckedFragment *nl_checked_if_arm(const NLCheckedFragment *f,
                                           NLCheckedNodeId conditional,
                                           size_t index)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, conditional);
    return v != NULL && v->kind == NL_CHECKED_IF
               ? nl_checked_match_arm(f, conditional, index)
               : NULL;
}

const NLCheckedFragment *nl_checked_loop_body(const NLCheckedFragment *f,
                                              NLCheckedNodeId loop)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, loop);
    return v != NULL && v->kind == NL_CHECKED_LOOP
               ? nl_checked_match_arm(f, loop, 0)
               : NULL;
}

const NLCheckedFragment *nl_checked_call_body(const NLCheckedFragment *f,
                                              NLCheckedNodeId call)
{
    if (f != NULL && nl_h_custody_borrow_valid(f))
        for (size_t i = 0; i < f->body_count; ++i)
            if (f->body_calls[i] == call)
                return f->bodies[i];
    return NULL;
}

const NLControlExits *nl_checked_control_exits(const NLCheckedFragment *f)
{
    return f == NULL ? NULL : f->exits;
}
