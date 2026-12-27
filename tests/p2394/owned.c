#include "../support/node_checked.h"
#include "h_origin_internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t exits, helpers;
} Seen;

static bool payload_scope_ended(const NLSemanticContext *world, NLScopeId scope)
{
    NLSemanticScopeView view;
    return !scope ||
           (nl_semantic_scope_view(world, scope, &view) && !view.active);
}

/* Every control edge leaves the payload scope and issues its own post-state. */
static bool check_exits(const NLCheckedFragment *body, NLCheckedNodeId choice,
                        Seen *seen)
{
    const NLCheckedNodeView *match = nl_checked_node_view(body, choice);
    size_t next = 0, normal = 0;
    for (size_t i = 0; i < match->item_count; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(body, choice, i);
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        CHECK(root);
        NLSemanticBindingView binding;
        NLSemanticValueView payload = {0};
        if (root->symbol)
            CHECK(nl_semantic_binding_view(nl_checked_context(arm),
                                           root->symbol, &binding) &&
                  nl_semantic_value_view(nl_checked_context(arm), binding.value,
                                         &payload) &&
                  payload.reference.scope &&
                  payload.reference.occurrence_dependency);
        CHECK(payload_scope_ended(nl_checked_context(arm),
                                  payload.reference.scope));
        normal += !root->terminates;
        const NLControlExits *exits = nl_checked_control_exits(arm);
        for (size_t k = 0; k < nl_control_exits_count(exits); ++k) {
            const NLControlExitView *edge = nl_control_exit_view(exits, k);
            CHECK(edge && edge->state);
            const NLSemanticContext *post =
                nl_control_state_context((NLControlState *)edge->state);
            if (payload.reference.scope &&
                payload.reference.scope <= post->scope_count)
                CHECK(payload_scope_ended(post, payload.reference.scope));
            ++seen->exits;
        }
        if (nl_control_exits_count(exits))
            CHECK(nl_h_custody_consume_arm_exits(body, choice, i, arm, &next));
    }
    return normal == match->normal_arms;
}

/* The helper uses exactly the payload capability that its caller holds. */
static bool check_call(const NLCheckedFragment *arm, NLCheckedNodeId id,
                       Seen *seen)
{
    const NLCheckedNodeView *actual = nl_checked_node_view(
        arm, nl_checked_node_view(arm, id)->first_argument);
    NLSemanticValueView payload;
    if (!actual || !actual->result_count ||
        !nl_semantic_value_view(nl_checked_context(arm),
                                actual->results[0].value, &payload) ||
        !payload.reference.occurrence_dependency)
        return true;
    const NLCheckedFragment *body = nl_checked_call_body(arm, id);
    const NLSemanticContext *world = nl_checked_context(body);
    size_t uses = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(body); ++i) {
        const NLCheckedNodeView *node = nl_checked_node_view(body, i);
        NLSemanticValueView formal;
        if (node->kind != NL_CHECKED_IDENTIFIER || !node->result_count ||
            node->type != actual->type)
            continue;
        CHECK(nl_semantic_value_view(world, node->results[0].value, &formal) &&
              !memcmp(&formal.reference, &payload.reference,
                      sizeof(formal.reference)));
        ++uses;
    }
    CHECK(uses);
    ++seen->helpers;
    return true;
}

/* Follow the retained tree. A replayed arm has nodes outside this tree. */
static bool visit(const NLCheckedFragment *body, NLCheckedNodeId id, Seen *seen)
{
    if (!id)
        return true;
    const NLCheckedNodeView *node = nl_checked_node_view(body, id);
    CHECK(node && visit(body, node->first_argument, seen) &&
          visit(body, node->next_argument, seen) &&
          visit(body, node->initializer, seen) &&
          visit(body, node->first_item, seen) &&
          visit(body, node->next_item, seen) && visit(body, node->tail, seen));
    if (node->kind == NL_CHECKED_MATCH) {
        if (node->borrowed_match)
            CHECK(check_exits(body, id, seen));
        for (size_t i = 0; i < node->item_count; ++i) {
            const NLCheckedFragment *arm = nl_checked_match_arm(body, id, i);
            CHECK(arm && visit(arm, nl_checked_root(arm), seen));
        }
    } else if (node->kind == NL_CHECKED_IF) {
        for (size_t i = 0; i < 2; ++i) {
            const NLCheckedFragment *arm = nl_checked_if_arm(body, id, i);
            CHECK(!arm || visit(arm, nl_checked_root(arm), seen));
        }
    } else if (node->kind == NL_CHECKED_LOOP) {
        const NLCheckedFragment *loop = nl_checked_loop_body(body, id);
        CHECK(loop && visit(loop, nl_checked_root(loop), seen));
    } else if (node->kind == NL_CHECKED_REGISTERED_CALL) {
        const NLCheckedFragment *callee = nl_checked_call_body(body, id);
        CHECK(!callee || (check_call(body, id, seen) &&
                          visit(callee, nl_checked_root(callee), seen)));
    }
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 4)
        return EXIT_FAILURE;
    TestNode unit = {0};
    Seen seen = {0};
    const bool ok = node_checked_load(argv[1], &unit) &&
                    nl_h_custody_validate(unit.entry) &&
                    visit(unit.entry, nl_checked_root(unit.entry), &seen) &&
                    (seen.exits != 0) == !strcmp(argv[2], "exits") &&
                    (seen.helpers != 0) == !strcmp(argv[3], "helpers");
    if (!ok)
        fprintf(stderr, "exits=%zu helpers=%zu\n", seen.exits, seen.helpers);
    node_checked_destroy(&unit);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
