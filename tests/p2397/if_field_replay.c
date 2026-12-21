#include "../support/node_checked.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "newlang/if_field.h"

#include <stdlib.h>

static bool scalar_is(const NLSemanticContext *world, NLValueId id,
                      size_t expected)
{
    NLSemanticValueView value;
    return nl_semantic_value_view(world, id, &value) && value.scalar_known &&
           value.scalar_value == expected &&
           value.dependencies == NL_DEPENDENCY_FREE;
}

static bool projected_returns(const NLCheckedFragment *body,
                              NLCheckedNodeId choice, size_t first)
{
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_if_arm(body, choice, i);
        size_t index;
        CHECK(nl_h_custody_arm_exit_projection(body, choice, i, arm, &index) &&
              index == first + i);
        CHECK(!nl_h_custody_arm_exit_projection(body, choice, 1 - i, arm,
                                                &index));
    }
    return true;
}

static bool read_exit(const NLCheckedFragment *body, NLCheckedNodeId choice)
{
    const NLCheckedFragment *arm = nl_checked_if_arm(body, choice, 1);
    const NLControlExits *exits = nl_checked_control_exits(arm);
    const NLControlExitView *exit = nl_control_exit_view(exits, 0);
    CHECK(arm && nl_control_exits_count(exits) == 1 &&
          nl_control_exits_only_return(exits, body->function_target) && exit &&
          exit->count == 1);
    const NLSemanticContext *post =
        nl_control_state_context((NLControlState *)exit->state);
    CHECK(post && nl_fixed_validate(post) == NL_CHECK_OK);
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(arm); ++i) {
        const NLCheckedNodeView *read = nl_checked_node_view(arm, i);
        if (read->kind != NL_CHECKED_LINK_READ)
            continue;
        const NLCheckedNodeView *operand =
            nl_checked_node_view(arm, read->first_argument);
        NLSemanticValueView capability;
        NLSemanticTypeView type;
        CHECK(operand && operand->result_count == 1 &&
              nl_semantic_value_view(post, operand->results[0].value,
                                     &capability) &&
              nl_semantic_type_view(post, capability.type, &type) &&
              type.kind == NL_TYPE_REF && type.access == NL_ACCESS_WRITE &&
              type.target == read->type && !type.is_exclusive);
        const NLReferenceFacts ref = capability.reference;
        NLSemanticPlaceView child, root;
        NLSemanticScopeView scope;
        CHECK(!capability.reference_count &&
              ref.provenance == NL_PROVENANCE_VALID && ref.readable &&
              ref.writable && nl_semantic_scope_view(post, ref.scope, &scope) &&
              scope.active && nl_semantic_place_view(post, ref.place, &child) &&
              child.live && child.incarnation == ref.incarnation &&
              nl_semantic_place_view(post, child.parent_aggregate, &root) &&
              root.fixed_field_count == 3 && root.fixed_fields[0] == ref.place);
        CHECK(read->result_count == 1 && read->results[0].type == child.type &&
              exit->values[0].type == child.type &&
              exit->values[0].value == read->results[0].value &&
              read->results[0].value != child.current_value &&
              scalar_is(post, exit->values[0].value, 12) &&
              scalar_is(post, child.current_value, 12) &&
              scalar_is(post,
                        post->places[root.fixed_fields[1] - 1].current_value,
                        95) &&
              scalar_is(post,
                        post->places[root.fixed_fields[2] - 1].current_value,
                        7));
        const NLCheckedFragment *written = nl_checked_if_arm(body, choice, 0);
        const NLControlExitView *other =
            nl_control_exit_view(nl_checked_control_exits(written), 0);
        CHECK(other && other->kind == NL_EXIT_RETURN && other->count == 1);
        const NLSemanticContext *changed =
            nl_control_state_context((NLControlState *)other->state);
        NLSemanticPlaceView updated;
        CHECK(changed && nl_semantic_place_view(changed, ref.place, &updated) &&
              updated.incarnation == child.incarnation &&
              scalar_is(changed, updated.current_value, 79) &&
              scalar_is(changed, other->values[0].value, 12));
        return true;
    }
    return false;
}

static bool check_calls(const TestNode *program, bool has_read)
{
    CHECK(nl_h_custody_validate(program->entry));
    const NLCheckedFragment *main_body =
        nl_checked_call_body(program->entry, nl_checked_root(program->entry));
    CHECK(main_body);
    size_t calls = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(main_body); ++i) {
        const NLCheckedFragment *body = nl_checked_call_body(main_body, i);
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
            const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
            if (choice->kind != NL_CHECKED_IF)
                continue;
            const NLControlExits *exits = nl_checked_control_exits(body);
            const NLCheckedNodeView *call = nl_checked_node_view(main_body, i);
            CHECK(choice->terminates && !choice->normal_arms &&
                  !choice->result_count && call->result_count == 1 &&
                  nl_control_exits_count(exits) == 2 &&
                  nl_control_exits_only_return(exits, body->function_target) &&
                  projected_returns(body, id, 0));
            NLIfFieldView proof;
            const bool issued = nl_checked_if_field_view(body, id, &proof);
            CHECK(has_read || issued);
            if (issued)
                CHECK(nl_checked_if_field_validate(body, id, &proof) ==
                      NL_CHECK_OK);
            if (has_read && !calls)
                CHECK(read_exit(body, id));
            ++calls;
        }
    }
    return calls == 2;
}

static bool check_early_exit(const TestNode *program)
{
    CHECK(nl_h_custody_validate(program->entry));
    const NLCheckedFragment *main_body =
        nl_checked_call_body(program->entry, nl_checked_root(program->entry));
    CHECK(main_body);
    size_t calls = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(main_body); ++i) {
        const NLCheckedFragment *body = nl_checked_call_body(main_body, i);
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
            const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
            if (choice->kind != NL_CHECKED_IF || !choice->terminates ||
                choice->normal_arms)
                continue;
            const NLControlExits *exits = nl_checked_control_exits(body);
            const NLCheckedFragment *left = nl_checked_if_arm(body, id, 0);
            const NLCheckedFragment *right = nl_checked_if_arm(body, id, 1);
            NLIfFieldView proof;
            CHECK(left && right && nl_control_exits_count(exits) == 3 &&
                  nl_control_exits_count(nl_checked_control_exits(left)) == 1 &&
                  nl_control_exits_count(nl_checked_control_exits(right)) ==
                      1 &&
                  nl_control_exits_only_return(exits, body->function_target) &&
                  !nl_checked_if_field_view(body, id, &proof) &&
                  projected_returns(body, id, 1));
            const size_t expected[] = {63, 12, 61};
            for (size_t edge = 0; edge < 3; ++edge) {
                const NLControlExitView *actual =
                    nl_control_exit_view(exits, edge);
                const NLSemanticContext *world =
                    nl_control_state_context((NLControlState *)actual->state);
                CHECK(actual->kind == NL_EXIT_RETURN && actual->count == 1 &&
                      actual->target == body->function_target && world &&
                      nl_fixed_validate(world) == NL_CHECK_OK);
                if (calls && edge == 1) {
                    NLSemanticValueView unknown;
                    CHECK(nl_semantic_value_view(world, actual->values[0].value,
                                                 &unknown) &&
                          !unknown.scalar_known);
                } else {
                    CHECK(scalar_is(world, actual->values[0].value,
                                    expected[edge]));
                }
            }
            ++calls;
        }
    }
    return calls == 2;
}

static bool check_normal_match(const TestNode *program)
{
    CHECK(nl_h_custody_validate(program->entry));
    const NLCheckedFragment *main_body =
        nl_checked_call_body(program->entry, nl_checked_root(program->entry));
    CHECK(main_body);
    size_t calls = 0;
    for (NLCheckedNodeId call = 1; call <= nl_checked_node_count(main_body);
         ++call) {
        const NLCheckedFragment *body = nl_checked_call_body(main_body, call);
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
            const NLCheckedNodeView *match = nl_checked_node_view(body, id);
            if (match->kind != NL_CHECKED_MATCH)
                continue;
            CHECK(calls < 2 && nl_h_custody_copy_match_join(body, id) &&
                  nl_control_exits_count(nl_checked_control_exits(body)) == 0 &&
                  match->result_count == 1 &&
                  scalar_is(body->context, match->results[0].value,
                            calls ? 33 : 23));
            NLPlaceId target = 0;
            for (size_t i = 0; i < 2; ++i) {
                const NLCheckedFragment *arm =
                    nl_checked_match_arm(body, id, i);
                const NLCheckedNodeView *root =
                    nl_checked_node_view(arm, nl_checked_root(arm));
                CHECK(root && !root->terminates && root->result_count == 1);
                const NLCheckedField *field = NULL;
                for (NLCheckedNodeId n = 1; n <= nl_checked_node_count(arm);
                     ++n) {
                    const NLCheckedNodeView *item =
                        nl_checked_node_view(arm, n);
                    if (item->kind != NL_CHECKED_REPLACE)
                        continue;
                    CHECK(!field && item->field.present);
                    field = &item->field;
                }
                CHECK(field && (!target || target == field->child));
                target = field->child;
                const NLSemanticContext *world = arm->context;
                NLSemanticPlaceView changed, parent, sibling;
                CHECK(
                    nl_semantic_place_view(world, target, &changed) &&
                    changed.incarnation == field->child_incarnation &&
                    changed.current_fact == field->child_post_fact &&
                    scalar_is(world, changed.current_value, i ? 37 : 33) &&
                    nl_semantic_place_view(world, field->parent, &parent) &&
                    parent.fixed_field_count == 2 &&
                    nl_semantic_place_view(world, parent.fixed_fields[1],
                                           &sibling) &&
                    scalar_is(world, sibling.current_value, 27) &&
                    scalar_is(world, root->results[0].value, calls ? 33 : 23));
            }
            ++calls;
        }
    }
    return calls == 2;
}

static bool check_nested_exits(const TestNode *program)
{
    CHECK(nl_h_custody_validate(program->entry));
    const NLCheckedFragment *main_body =
        nl_checked_call_body(program->entry, nl_checked_root(program->entry));
    CHECK(main_body);
    size_t calls = 0;
    for (NLCheckedNodeId call = 1; call <= nl_checked_node_count(main_body);
         ++call) {
        const NLCheckedFragment *body = nl_checked_call_body(main_body, call);
        if (!body)
            continue;
        const NLControlExits *exits = nl_checked_control_exits(body);
        CHECK(nl_control_exits_count(exits) == 2 &&
              nl_control_exits_only_return(exits, body->function_target));
        const size_t expected[] = {61, 73};
        for (size_t i = 0; i < 2; ++i) {
            const NLControlExitView *exit = nl_control_exit_view(exits, i);
            CHECK(exit && exit->count == 1 &&
                  scalar_is(
                      nl_control_state_context((NLControlState *)exit->state),
                      exit->values[0].value, expected[i]));
        }
        bool seen[2] = {false, false};
        size_t local = 0;
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
            for (size_t i = 0; i < 2; ++i) {
                const NLCheckedFragment *arm =
                    nl_checked_match_arm(body, id, i);
                if (!arm || !nl_control_exits_count(arm->exits))
                    continue;
                CHECK(nl_control_exits_count(arm->exits) == 1);
                size_t first;
                if (nl_h_custody_arm_exit_projection(body, id, i, arm,
                                                     &first)) {
                    CHECK(first < 2 && !seen[first]);
                    seen[first] = true;
                } else {
                    ++local;
                }
            }
        }
        CHECK(seen[0] && seen[1] && local == 1);
        ++calls;
    }
    return calls == 3;
}

int main(int argc, char **argv)
{
    if (argc < 5)
        return EXIT_FAILURE;
    TestNode original = {0}, sibling = {0}, early = {0}, joined = {0};
    bool ok = node_checked_load(argv[1], &original) &&
              node_checked_load(argv[2], &sibling) &&
              node_checked_load(argv[3], &early) &&
              node_checked_load(argv[4], &joined) &&
              check_calls(&original, false) && check_calls(&sibling, true) &&
              check_early_exit(&early) && check_normal_match(&joined);
    for (int i = 5; ok && i < argc; ++i) {
        TestNode nested = {0};
        ok = node_checked_load(argv[i], &nested) && check_nested_exits(&nested);
        node_checked_destroy(&nested);
    }
    node_checked_destroy(&joined);
    node_checked_destroy(&early);
    node_checked_destroy(&sibling);
    node_checked_destroy(&original);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
