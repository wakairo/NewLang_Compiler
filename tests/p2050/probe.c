/* Inspect the actual retained Array, read and selected arm. */
#include "newlang/array4.h"
#include "node_checked.h"
#include "semantic_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool observed_arm(const NLCheckedFragment *body,
                         const NLSemanticValueView copy, size_t expected)
{
    NLCheckedNodeId match = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
        const NLCheckedNodeView *n = nl_checked_node_view(body, id);
        if (n->kind == NL_CHECKED_MATCH) {
            CHECK(!match && n->initializer == body->array4_read &&
                  n->normal_arms == 2 && n->result_count == 1);
            match = id;
        }
    }
    CHECK(match && body->arm_count == 2);
    bool found = false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(body, match, i);
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        CHECK(root && root->kind == NL_CHECKED_MATCH_ARM);
        if (root->variant != copy.variant)
            continue;
        CHECK(!found);
        found = true;
        const NLCheckedNodeView *block =
            nl_checked_node_view(arm, root->initializer);
        CHECK(block && block->kind == NL_CHECKED_BLOCK);
        const NLCheckedNodeView *tail = nl_checked_node_view(arm, block->tail);
        const NLSemanticContext *world = nl_checked_context(arm);
        NLSemanticValueView result;
        CHECK(tail && tail->result_count == 1 &&
              nl_semantic_value_view(world, tail->results[0].value, &result));
        CHECK(result.scalar_known && result.scalar_value == expected);
        if (copy.variant == 2) {
            NLSemanticBindingView binder;
            CHECK(tail->kind == NL_CHECKED_IDENTIFIER &&
                  tail->value_use == NL_VALUE_COPIED &&
                  tail->symbol == root->symbol &&
                  nl_semantic_binding_view(world, root->symbol, &binder));
            CHECK(binder.value == copy.sum_payload &&
                  tail->results[0].value != binder.value);
        } else {
            CHECK(tail->kind == NL_CHECKED_U8_LITERAL && !root->symbol);
        }
    }
    return found;
}

static bool observe(const char *path, size_t original, size_t index,
                    size_t variant, size_t expected, bool matching)
{
    TestNode node = {0};
    CHECK(node_checked_load(path, &node));
    const NLCheckedFragment *body =
        nl_checked_call_body(node.entry, nl_checked_root(node.entry));
    const size_t count = nl_checked_array4_count(body);
    CHECK(count && count <= 2 && original < count && index < 4);
    NLArray4Construction array[2];
    for (size_t i = 0; i < count; ++i)
        CHECK(nl_checked_array4_view_at(body, i, &array[i]) &&
              nl_checked_array4_valid_at(body, i, &array[i]));
    const NLArray4Construction root = array[original];
    const NLArray4Element child = root.elements[index];
    const NLCheckedNodeView *read =
        nl_checked_node_view(body, body->array4_read);
    CHECK(read && read->kind == NL_CHECKED_LINK_READ &&
          read->value_use == NL_VALUE_COPIED && read->result_count == 1 &&
          read->field.parent == root.root && read->field.child == child.place &&
          read->field.parent_incarnation == root.incarnation &&
          read->field.child_incarnation == child.incarnation &&
          read->field.child_fact == child.fact && read->field.index == index &&
          read->field.old_value == child.value);

    const NLSemanticContext *world = body->array4_read_world;
    NLSemanticValueView before, copy;
    NLSemanticPlaceView current;
    CHECK(world && nl_semantic_place_view(world, child.place, &current) &&
          nl_semantic_value_view(world, child.value, &before) &&
          nl_semantic_value_view(world, read->results[0].value, &copy));
    CHECK(current.live && current.current_fact == child.fact &&
          current.current_value == child.value && copy.variant == variant &&
          copy.variant == before.variant &&
          read->results[0].value != child.value);
    if (variant == 2) {
        NLSemanticOccurrenceView occurrence;
        NLSemanticPlaceView place;
        NLSemanticValueView original_payload, copied_payload;
        CHECK(current.payload_occurrence &&
              nl_semantic_occurrence_view(world, current.payload_occurrence,
                                          &occurrence) &&
              nl_semantic_place_view(world, occurrence.payload_place, &place));
        CHECK(occurrence.live && occurrence.root == child.place && place.live &&
              place.parent_sum == child.place &&
              place.current_value == before.sum_payload &&
              copy.sum_payload != before.sum_payload &&
              nl_semantic_value_view(world, before.sum_payload,
                                     &original_payload) &&
              nl_semantic_value_view(world, copy.sum_payload, &copied_payload));
        CHECK(original_payload.scalar_known && copied_payload.scalar_known &&
              original_payload.scalar_value == expected &&
              copied_payload.scalar_value == expected &&
              original_payload.sum_owner == child.value &&
              copied_payload.sum_owner == read->results[0].value &&
              !copied_payload.owner_place);
    } else {
        CHECK(!current.payload_occurrence && !before.sum_payload &&
              !copy.sum_payload);
    }
    const NLCheckedNodeView *projection =
        nl_checked_node_view(body, read->first_argument);
    NLSemanticScopeView scope;
    CHECK(projection && projection->kind == NL_CHECKED_FIELD_REF &&
          projection->reference_result.place == child.place);
    const NLScopeId loan = projection->reference_result.scope;
    CHECK(nl_semantic_scope_view(world, loan, &scope) && scope.active &&
          nl_semantic_scope_view(nl_checked_context(body), loan, &scope) &&
          !scope.active);
    CHECK(matching ? observed_arm(body, copy, expected) : !body->arm_count);
    node_checked_destroy(&node);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 7)
        return 2;
    return observe(argv[1], strtoul(argv[2], NULL, 10),
                   strtoul(argv[3], NULL, 10), strtoul(argv[4], NULL, 10),
                   strtoul(argv[5], NULL, 10), strcmp(argv[6], "match") == 0)
               ? 0
               : 1;
}
