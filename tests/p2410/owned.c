#include "../support/node_checked.h"
#include "h_origin_internal.h"

#include <stdlib.h>

static bool same_copy_facts(const NLSemanticContext *world, NLValueId value,
                            const NLSemanticContext *arm, NLValueId incoming)
{
    NLSemanticValueView a, b;
    CHECK(nl_semantic_value_view(world, value, &a) &&
          nl_semantic_value_view(arm, incoming, &b) && a.type == b.type &&
          a.scalar_known == b.scalar_known &&
          (!a.scalar_known || a.scalar_value == b.scalar_value) &&
          a.field_count == b.field_count);
    for (size_t i = 0; i < a.field_count; ++i)
        CHECK(same_copy_facts(world, a.fields[i], arm, b.fields[i]));
    return true;
}

static bool check_match(const NLCheckedFragment *body, NLCheckedNodeId choice,
                        NLPlaceId target, const NLCheckedNodeView *current)
{
    const NLSemanticContext *world = nl_checked_context(body);
    const NLCheckedNodeView *match = nl_checked_node_view(body, choice);
    const NLCheckedNodeView *input =
        nl_checked_node_view(body, match->initializer);
    NLSemanticValueView tag;
    CHECK(input &&
          nl_semantic_value_view(world, input->results[0].value, &tag) &&
          tag.variant && nl_h_custody_copy_match_join(body, choice));
    const NLControlExits *exits = nl_checked_control_exits(body);
    size_t next = 0, normal = 0;
    for (size_t i = 0; i < match->item_count; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(body, choice, i);
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        CHECK(root);
        const size_t count =
            nl_control_exits_count(nl_checked_control_exits(arm));
        if (count) {
            size_t wrong = next + 1;
            CHECK(
                !nl_h_custody_consume_arm_exits(body, choice, i, arm, &wrong));
            CHECK(!nl_h_custody_consume_arm_exits(
                body, choice, (i + 1) % match->item_count, arm, &next));
            const size_t first = next;
            CHECK(nl_h_custody_consume_arm_exits(body, choice, i, arm, &next) &&
                  next == first + count);
        }
        if (root->terminates)
            continue;
        ++normal;
        if (root->variant != tag.variant)
            continue;
        const NLSemanticContext *post = nl_checked_context(arm);
        NLSemanticPlaceView written;
        CHECK(current && nl_semantic_place_view(post, target, &written) &&
              same_copy_facts(world, match->results[0].value, post,
                              root->results[0].value) &&
              same_copy_facts(world, current->results[0].value, post,
                              written.current_value));
    }
    CHECK(normal == match->normal_arms &&
          next == nl_control_exits_count(exits));
    return !next || nl_control_exits_only_return(exits, body->function_target);
}

static bool check_unit(const TestNode *unit)
{
    CHECK(nl_h_custody_validate(unit->entry));
    const NLCheckedFragment *main_body =
        nl_checked_call_body(unit->entry, nl_checked_root(unit->entry));
    CHECK(main_body);
    size_t calls = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(main_body); ++i) {
        const NLCheckedFragment *body = nl_checked_call_body(main_body, i);
        if (!body)
            continue;
        const NLSemanticContext *world = nl_checked_context(body);
        const NLSymbolId writer = nl_h_custody_exact_formals(main_body, i);
        NLSemanticBindingView formal;
        NLSemanticValueView ref;
        CHECK(nl_semantic_binding_view(world, writer, &formal) &&
              nl_semantic_value_view(world, formal.value, &ref) &&
              ref.reference.place);
        NLCheckedNodeId join = 0;
        const NLCheckedNodeView *current = NULL;
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
            const NLCheckedNodeView *item = nl_checked_node_view(body, id);
            if (item->kind == NL_CHECKED_MATCH)
                join = id;
            if (item->kind == NL_CHECKED_LINK_READ)
                current = item;
        }
        CHECK(join && check_match(body, join, ref.reference.place, current));
        ++calls;
    }
    return calls >= 3;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return EXIT_FAILURE;
    TestNode unit = {0};
    const bool ok = node_checked_load(argv[1], &unit) && check_unit(&unit);
    node_checked_destroy(&unit);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
