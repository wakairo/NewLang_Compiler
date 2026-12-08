#include "../support/node_checked.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"

static bool joined_members(const NLSemanticContext *context, NLValueId joined,
                           const NLSemanticContext *const arms[2],
                           const NLValueId ids[2], size_t prefix)
{
    NLSemanticValueView result, edges[2];
    CHECK(joined > prefix && nl_semantic_value_view(context, joined, &result));
    for (size_t i = 0; i < 2; ++i)
        CHECK(ids[i] > prefix &&
              nl_semantic_value_view(arms[i], ids[i], &edges[i]) &&
              edges[i].type == result.type &&
              edges[i].field_count == result.field_count);
    const bool known = edges[0].scalar_known && edges[1].scalar_known &&
                       edges[0].scalar_value == edges[1].scalar_value;
    CHECK(result.scalar_known == known &&
          result.scalar_value == (known ? edges[0].scalar_value : 0));
    for (size_t i = 0; i < result.field_count; ++i) {
        const NLValueId members[2] = {edges[0].fields[i], edges[1].fields[i]};
        CHECK(joined_members(context, result.fields[i], arms, members, prefix));
    }
    return true;
}

static bool unchanged_tree(const NLSemanticContext *const worlds[2],
                           NLPlaceId place)
{
    NLSemanticPlaceView a, b;
    CHECK(nl_semantic_place_view(worlds[0], place, &a) &&
          nl_semantic_place_view(worlds[1], place, &b) && a.live &&
          a.current_fact && a.current_value && test_place_equal(a, b));
    for (size_t i = 0; i < a.fixed_field_count; ++i)
        CHECK(unchanged_tree(worlds, a.fixed_fields[i]));
    return true;
}

static bool retained_actuals(const NLCheckedFragment *main,
                             NLCheckedNodeId call,
                             const NLSemanticContext *const worlds[2])
{
    const NLCheckedNodeView *call_view = nl_checked_node_view(main, call);
    const NLSymbolId formal = nl_h_custody_exact_formals(main, call);
    NLCheckedNodeId argument = call_view->first_argument;
    CHECK(formal);
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *arg = nl_checked_node_view(main, argument);
        CHECK(arg && arg->value_use == NL_VALUE_COPIED);
        for (size_t a = 0; a < 2; ++a) {
            NLSemanticBindingView original, copy;
            CHECK(nl_semantic_binding_view(worlds[a], arg->symbol, &original) &&
                  nl_semantic_binding_view(worlds[a], formal + i, &copy) &&
                  original.availability == NL_AVAILABLE &&
                  copy.availability == NL_AVAILABLE &&
                  original.place != copy.place &&
                  original.value != copy.value && original.type == copy.type &&
                  copy.value == arg->results[0].value &&
                  unchanged_tree(worlds, original.place) &&
                  unchanged_tree(worlds, copy.place));
        }
        argument = arg->next_argument;
    }
    return true;
}

static bool observe(const NLCheckedFragment *main, NLCheckedNodeId call,
                    const NLCheckedFragment *body,
                    const NLCheckedFragment *other_body, size_t chosen)
{
    CHECK(nl_h_custody_observe_body(main, call) == body);
    NLCheckedNodeId id = 1;
    const NLCheckedNodeView *choice = NULL;
    for (; id <= nl_checked_node_count(body); ++id) {
        choice = nl_checked_node_view(body, id);
        if (choice->kind == NL_CHECKED_IF)
            break;
    }
    CHECK(id <= nl_checked_node_count(body) && choice->normal_arms == 2 &&
          choice->result_count == 1 && !choice->terminates);
    const NLSemanticContext *context = nl_checked_context(body);
    const NLCheckedNodeView *condition =
        nl_checked_node_view(body, choice->initializer);
    NLSemanticValueView test;
    CHECK(condition &&
          nl_semantic_value_view(context, condition->results[0].value, &test) &&
          test.scalar_known && test.scalar_value == (chosen == 0));
    const NLSemanticContext *worlds[2];
    NLValueId ids[2];
    size_t prefix = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_if_arm(body, id, i);
        size_t function = 0;
        CHECK(arm && nl_h_custody_if_body(arm, body, &function) == body &&
              function && !nl_h_custody_if_body(arm, other_body, &function));
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        CHECK(root && root->result_count == 1 && root->type == choice->type &&
              !root->terminates && nl_control_exits_count(arm->exits) == 0);
        worlds[i] = nl_checked_context(arm);
        ids[i] = root->results[0].value;
        CHECK(worlds[i] != context &&
              nl_fixed_validate(worlds[i]) == NL_CHECK_OK &&
              nl_ordinary_copy_loose_product(worlds[i], choice->type, ids[i]));
        if (i == 0)
            prefix = arm->branch_value_prefix;
        CHECK(prefix && arm->branch_value_prefix == prefix);
    }
    return worlds[0] != worlds[1] &&
           joined_members(context, choice->results[0].value, worlds, ids,
                          prefix) &&
           retained_actuals(main, call, worlds);
}

static bool check_join(const NLCheckedFragment *entry)
{
    CHECK(nl_h_custody_validate(entry) &&
          nl_h_custody_result_valid(entry, nl_checked_root(entry)) &&
          nl_h_custody_result_world_present(entry, nl_checked_root(entry)));
    const NLCheckedFragment *main =
        nl_checked_call_body(entry, nl_checked_root(entry));
    CHECK(main);
    NLCheckedNodeId calls[2];
    const NLCheckedFragment *bodies[2];
    size_t count = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(main); ++id) {
        const NLCheckedFragment *body = nl_checked_call_body(main, id);
        if (body) {
            CHECK(count < 2);
            calls[count] = id;
            bodies[count++] = body;
        }
    }
    CHECK(count == 2 && bodies[0] != bodies[1]);
    for (size_t i = 0; i < 2; ++i)
        CHECK(observe(main, calls[i], bodies[i], bodies[1 - i], i));
    return true;
}

int main(int argc, char **argv)
{
    TestNode checked = {0};
    const bool ok = argc == 2 && node_checked_load(argv[1], &checked) &&
                    check_join(checked.entry);
    node_checked_destroy(&checked);
    return ok ? 0 : 1;
}
