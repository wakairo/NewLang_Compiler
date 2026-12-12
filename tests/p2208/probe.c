#include "../../src/copy_old_result_internal.h"
#include "../support/node_checked.h"

#include <stdio.h>
#include <string.h>

static NLCheckedNodeId unique_node(const NLCheckedFragment *f,
                                   NLCheckedKind kind)
{
    NLCheckedNodeId found = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id)
        if (nl_checked_node_view(f, id)->kind == kind) {
            if (found)
                return 0;
            found = id;
        }
    return found;
}

static bool known_u8(const NLSemanticContext *world, NLValueId id,
                     size_t *value)
{
    NLSemanticValueView v;
    if (!nl_semantic_value_view(world, id, &v) ||
        v.type != nl_semantic_core_type(world, NL_TYPE_U8) || !v.scalar_known ||
        v.scalar_value > 255 || v.dependencies != NL_DEPENDENCY_FREE ||
        v.value_dependency_count)
        return false;
    *value = v.scalar_value;
    return true;
}

static bool fields(const NLSemanticContext *world, const NLCheckedField *field,
                   NLSemanticPlaceView *root, NLSemanticPlaceView *child,
                   NLSemanticPlaceView *sibling)
{
    return field->index < 2 &&
           nl_semantic_place_view(world, field->parent, root) && root->live &&
           root->incarnation == field->parent_incarnation &&
           root->fixed_field_count == 2 &&
           root->fixed_fields[field->index] == field->child &&
           nl_semantic_place_view(world, field->child, child) && child->live &&
           child->incarnation == field->child_incarnation &&
           child->parent_aggregate == field->parent &&
           child->parent_incarnation == field->parent_incarnation &&
           child->parent_field_index == field->index &&
           nl_semantic_place_view(world, root->fixed_fields[1 - field->index],
                                  sibling) &&
           sibling->live && sibling->parent_aggregate == field->parent &&
           sibling->parent_field_index == 1 - field->index;
}

static bool observe(const TestNode *n, bool first)
{
    const NLCheckedNodeId entry = nl_checked_root(n->entry);
    const NLCheckedNodeView *invocation = nl_checked_node_view(n->entry, entry);
    const NLCheckedFragment *caller = nl_checked_call_body(n->entry, entry);
    CHECK(invocation && caller);
    const NLSemanticContext *world = nl_checked_context(caller);
    const NLTypeId u8 = nl_semantic_core_type(world, NL_TYPE_U8);
    const NLCheckedNodeId loan_id = unique_node(caller, NL_CHECKED_LOAN_HEADER);
    const NLCheckedNodeId call_id =
        unique_node(caller, NL_CHECKED_REGISTERED_CALL);
    const NLCheckedNodeView *loan = nl_checked_node_view(caller, loan_id);
    const NLCheckedNodeView *call = nl_checked_node_view(caller, call_id);
    NLCopyBodyParameters parameters;
    NLCopyBodyView body;
    NLCopyBodyEventView change;
    CHECK(loan && call && loan->field.present && loan->type == u8 &&
          loan->loan.body_nonescape_proved &&
          loan->loan.normal_result_forwarded &&
          nl_checked_copy_body_parameters(caller, call_id, &parameters) &&
          parameters.loan == loan_id &&
          nl_checked_copy_body_view(caller, call_id, &body) &&
          body.result.value == call->results[0].value &&
          body.event_count == 1 &&
          nl_checked_copy_body_event(caller, call_id, 0, &change) &&
          change.kind == NL_COPY_BODY_CHANGE &&
          copy_old_result(&body, &change, u8));
    const NLCheckStatus validated =
        nl_checked_copy_body_parameters_validate(caller, call_id, &parameters);
    if (first)
        printf("published copy-body validator status=%d\n", (int)validated);
    else
        CHECK(validated == NL_CHECK_OK);

    const NLCheckedNodeView *actual =
        nl_checked_node_view(caller, parameters.arguments[0]);
    const NLCheckedNodeView *incoming =
        nl_checked_node_view(caller, parameters.arguments[1]);
    NLSemanticBindingView ref, value;
    NLSemanticValueView ref_value;
    NLSemanticScopeView entry_scope, handoff_scope, caller_scope;
    CHECK(actual && incoming && actual->symbol == loan->loan.ref_symbol &&
          actual->next_argument == parameters.arguments[1] &&
          !incoming->next_argument &&
          nl_semantic_binding_view(parameters.entry, parameters.parameters[0],
                                   &ref) &&
          nl_semantic_binding_view(parameters.entry, parameters.parameters[1],
                                   &value) &&
          ref.value == actual->results[0].value &&
          value.value == incoming->results[0].value &&
          nl_semantic_value_view(parameters.entry, ref.value, &ref_value) &&
          ref_value.reference.place == loan->field.child &&
          ref_value.reference.incarnation == loan->field.child_incarnation &&
          ref_value.reference.scope == loan->loan.scope &&
          ref_value.reference.writable &&
          nl_semantic_scope_view(parameters.entry, loan->loan.scope,
                                 &entry_scope) &&
          nl_semantic_scope_view(parameters.handoff, loan->loan.scope,
                                 &handoff_scope) &&
          nl_semantic_scope_view(world, loan->loan.scope, &caller_scope) &&
          entry_scope.active && handoff_scope.active && !caller_scope.active);

    const NLCheckedField *field = &change.field;
    NLSemanticPlaceView before[3], after[3], handed[3];
    CHECK(
        field->parent == loan->field.parent &&
        field->child == loan->field.child &&
        field->index == loan->field.index &&
        field->parent_incarnation == loan->field.parent_incarnation &&
        field->child_incarnation == loan->field.child_incarnation &&
        fields(change.before, field, &before[0], &before[1], &before[2]) &&
        fields(change.after, field, &after[0], &after[1], &after[2]) &&
        fields(parameters.handoff, field, &handed[0], &handed[1], &handed[2]) &&
        before[1].current_value == field->old_value &&
        change.result == field->old_value &&
        after[1].current_value == field->new_value &&
        handed[1].current_value == field->new_value &&
        before[1].current_fact != after[1].current_fact &&
        handed[1].current_fact == after[1].current_fact &&
        before[0].current_fact != after[0].current_fact &&
        handed[0].current_fact == after[0].current_fact &&
        before[2].current_fact == after[2].current_fact &&
        before[2].current_value == after[2].current_value &&
        before[2].incarnation == after[2].incarnation &&
        before[2].current_fact == handed[2].current_fact &&
        before[2].current_value == handed[2].current_value);
    const NLCheckedNodeView *root =
        nl_checked_node_view(caller, nl_checked_root(caller));
    const NLCheckedNodeView *outer = NULL;
    CHECK(root);
    for (NLCheckedNodeId i = root->first_item; i;) {
        const NLCheckedNodeView *item = nl_checked_node_view(caller, i);
        CHECK(item);
        if (item->kind == NL_CHECKED_BINDING && item->initializer == loan_id) {
            CHECK(!outer);
            outer = item;
        }
        i = item->next_item;
    }
    CHECK(outer);
    const NLCheckedNodeView *current =
        nl_checked_node_view(caller, outer->next_item);
    const NLCheckedNodeView *sibling =
        current ? nl_checked_node_view(caller, current->next_item) : NULL;
    const NLCheckedNodeView *old_copy =
        sibling ? nl_checked_node_view(caller, sibling->next_item) : NULL;
    CHECK(current && current->kind == NL_CHECKED_BINDING && sibling &&
          sibling->kind == NL_CHECKED_BINDING && old_copy &&
          old_copy->kind == NL_CHECKED_BINDING);
    const NLCheckedNodeView *new_read =
        nl_checked_node_view(caller, current->initializer);
    const NLCheckedNodeView *sibling_read =
        nl_checked_node_view(caller, sibling->initializer);
    const NLCheckedNodeView *use =
        nl_checked_node_view(caller, old_copy->initializer);
    CHECK(new_read && new_read->kind == NL_CHECKED_FIELD_READ &&
          new_read->field.child == field->child &&
          new_read->field.child_incarnation == field->child_incarnation &&
          new_read->field.child_fact == after[1].current_fact && sibling_read &&
          sibling_read->kind == NL_CHECKED_FIELD_READ &&
          sibling_read->field.child ==
              before[0].fixed_fields[1 - field->index] &&
          sibling_read->field.child_incarnation == before[2].incarnation &&
          sibling_read->field.child_fact == before[2].current_fact && use &&
          use->kind == NL_CHECKED_IDENTIFIER && use->symbol == outer->symbol &&
          use->value_use == NL_VALUE_COPIED);
    size_t old, new, other, bound, copied, requested;
    CHECK(known_u8(change.before, change.result, &old) &&
          known_u8(world, loan->results[0].value, &bound) && bound == old &&
          known_u8(world, use->results[0].value, &copied) && copied == old &&
          known_u8(world, new_read->results[0].value, &new) &&
          known_u8(parameters.entry, value.value, &requested) &&
          new == requested &&known_u8(world, sibling_read->results[0].value,
                                      &other));
    printf("%zu %zu %zu %zu %zu %zu %zu %zu %zu %zu %zu %zu\n",
           invocation->function, call->function, parameters.parameters[0],
           loan->field.base, field->index, outer->symbol, current->symbol,
           sibling->symbol, old_copy->symbol, old, new, other);
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2], "--first")))
        return 2;
    TestNode n = {0};
    const bool ok = node_checked_load(argv[1], &n) && observe(&n, argc == 3);
    node_checked_destroy(&n);
    return ok ? 0 : 1;
}
