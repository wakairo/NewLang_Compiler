#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"

#include <stdio.h>

static bool count_is(const NLSemanticContext *c, NLValueId id, size_t expected)
{
    NLSemanticValueView product, field;
    return nl_semantic_value_view(c, id, &product) &&
           product.field_count == 1 &&
           nl_semantic_value_view(c, product.fields[0], &field) &&
           field.scalar_known && field.scalar_value == expected;
}

static bool ready_is(const NLSemanticContext *c, NLValueId id, size_t expected)
{
    NLSemanticValueView sum;
    return nl_semantic_value_view(c, id, &sum) && sum.variant == 2 &&
           count_is(c, sum.sum_payload, expected);
}

static const NLCheckedNodeView *find_node(const NLCheckedFragment *f,
                                          NLCheckedKind kind)
{
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *node = nl_checked_node_view(f, id);
        if (node->kind == kind)
            return node;
    }
    return NULL;
}

static bool observe(const TestNode *loaded)
{
    CHECK(nl_h_custody_entry_evidence(loaded->entry) ==
          NL_ENTRY_EVIDENCE_WORLD);
    const NLCheckedFragment *entry =
        nl_checked_call_body(loaded->entry, nl_checked_root(loaded->entry));
    const NLCheckedFragment *process = NULL;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(entry); ++id) {
        const NLCheckedNodeView *node = nl_checked_node_view(entry, id);
        NLSourceView name;
        if (node->kind == NL_CHECKED_REGISTERED_CALL &&
            nl_source_view(nl_checked_source(entry), node->name, &name) &&
            name.length == 7 && memcmp(name.bytes, "process", 7) == 0) {
            process = nl_checked_call_body(entry, id);
            break;
        }
    }
    CHECK(process);
    const NLSemanticContext *c = nl_checked_context(process);
    const NLCheckedNodeView *before =
        find_node(process, NL_CHECKED_LOAN_HEADER);
    CHECK(before && before->loan.body_nonescape_proved &&
          before->loan.normal_result_forwarded);
    const NLCheckedNodeView *block =
        nl_checked_node_view(process, before->initializer);
    const NLCheckedNodeView *match = nl_checked_node_view(process, block->tail);
    CHECK(match && match->borrowed_match && match->normal_arms == 3);
    const NLCheckedFragment *ready =
        nl_checked_match_arm(process, block->tail, 1);
    const NLCheckedNodeView *arm =
        nl_checked_node_view(ready, nl_checked_root(ready));
    const NLSemanticContext *post = nl_checked_context(ready);
    NLSemanticBindingView binding;
    NLSemanticValueView ref;
    NLSemanticScopeView scope;
    NLSemanticOccurrenceView occurrence;
    CHECK(arm && arm->variant == 2 &&
          nl_semantic_binding_view(post, arm->symbol, &binding) &&
          nl_semantic_value_view(post, binding.value, &ref) &&
          nl_semantic_scope_view(post, ref.reference.scope, &scope) &&
          !scope.active && scope.parent == before->loan.scope &&
          ref.reference.readable && ref.reference.writable &&
          nl_semantic_occurrence_view(post, ref.reference.occurrence_dependency,
                                      &occurrence) &&
          occurrence.live && occurrence.root == before->loan.place &&
          occurrence.payload_place == ref.reference.place &&
          occurrence.variant == 2);

    const NLCheckedNodeView *payload = find_node(ready, NL_CHECKED_REPLACE);
    NLSemanticPlaceView parent, child;
    CHECK(payload && count_is(post, payload->results[0].value, 2) &&
          nl_semantic_place_view(post, occurrence.payload_place, &child) &&
          child.incarnation == ref.reference.incarnation &&
          count_is(post, child.current_value, 3) &&
          nl_semantic_place_view(post, occurrence.root, &parent) &&
          parent.payload_occurrence == ref.reference.occurrence_dependency &&
          ready_is(post, parent.current_value, 3));

    const NLCheckedNodeView *body =
        nl_checked_node_view(process, nl_checked_root(process));
    const NLCheckedNodeView *first =
        nl_checked_node_view(process, body->first_item);
    const NLCheckedNodeView *second =
        nl_checked_node_view(process, first->next_item);
    const NLCheckedNodeView *after =
        nl_checked_node_view(process, second->initializer);
    CHECK(after && after->kind == NL_CHECKED_LOAN_HEADER &&
          before->loan.place == after->loan.place &&
          before->loan.incarnation == after->loan.incarnation);
    const NLCheckedNodeView *write =
        nl_checked_node_view(process, after->initializer);
    const NLCheckedNodeView *whole = nl_checked_node_view(process, write->tail);
    CHECK(whole && whole->kind == NL_CHECKED_REPLACE &&
          ready_is(c, whole->results[0].value, 3));
    const NLCheckedNodeView *ref_arg =
        nl_checked_node_view(process, whole->first_argument);
    const NLCheckedNodeView *incoming =
        nl_checked_node_view(process, ref_arg->next_argument);
    CHECK(incoming && ready_is(c, incoming->results[0].value, 4));
    NLSemanticSnapshot snapshot;
    size_t count = 0;
    CHECK(nl_semantic_snapshot(c, &snapshot));
    for (NLOccurrenceId id = 1; id <= snapshot.occurrences; ++id) {
        NLSemanticOccurrenceView current;
        CHECK(nl_semantic_occurrence_view(c, id, &current));
        if (current.root != occurrence.root)
            continue;
        CHECK(!current.live && current.variant == 2);
        if (count++ == 0)
            CHECK(id == ref.reference.occurrence_dependency &&
                  current.payload_place == occurrence.payload_place);
        else
            CHECK(id != ref.reference.occurrence_dependency &&
                  current.payload_place != occurrence.payload_place);
    }
    CHECK(count == 2);
    puts("exact Ready payload loan, child scope, preserved occurrence and "
         "fresh whole occurrence");
    return true;
}

int main(int argc, char **argv)
{
    TestNode checked = {0};
    const bool ok =
        argc == 2 && node_checked_load(argv[1], &checked) && observe(&checked);
    node_checked_destroy(&checked);
    return ok ? 0 : 1;
}
