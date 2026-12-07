#include "../support/node_checked.h"
#include "newlang/copy_body.h"

void *__real_calloc(size_t count, size_t size);

static bool fail_next;

void *__wrap_calloc(size_t count, size_t size)
{
    if (fail_next) {
        fail_next = false;
        return NULL;
    }
    return __real_calloc(count, size);
}

static bool observe(TestNode *n)
{
    const NLCheckedFragment *caller =
        nl_checked_call_body(n->entry, nl_checked_root(n->entry));
    CHECK(caller);
    NLCheckedNodeId call = 0;
    NLCopyBodyParameters parameters;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(caller); ++id) {
        if (!nl_checked_copy_body_parameters(caller, id, &parameters))
            continue;
        CHECK(!call);
        call = id;
    }
    NLCopyBodyView proof;
    CHECK(call && nl_checked_copy_body_view(caller, call, &proof) &&
          proof.event_count == 1 &&
          nl_checked_copy_body_parameters_validate(caller, call, &parameters) ==
              NL_CHECK_OK);
    fail_next = true;
    const NLCheckStatus failure =
        nl_checked_copy_body_validate(caller, call, &proof);
    CHECK(!fail_next && failure == NL_CHECK_OUT_OF_MEMORY &&
          nl_checked_copy_body_validate(caller, call, &proof) == NL_CHECK_OK);

    NLCopyBodyEventView change;
    CHECK(nl_checked_copy_body_event(caller, call, 0, &change) &&
          change.kind == NL_COPY_BODY_CHANGE &&
          nl_checked_copy_body_event_validate(caller, call, 0, &change) ==
              NL_CHECK_OK);
    const NLCheckedNodeView *loan =
        nl_checked_node_view(caller, parameters.loan);
    const NLCheckedNodeView *actual =
        nl_checked_node_view(caller, parameters.arguments[0]);
    const NLCheckedNodeView *replace =
        nl_checked_node_view(proof.body, change.node);
    const NLCheckedNodeView *target =
        replace ? nl_checked_node_view(proof.body, replace->first_argument)
                : NULL;
    CHECK(loan && actual && target && change.field.index < 2 &&
          loan->loan.body_nonescape_proved &&
          loan->loan.normal_result_forwarded &&
          loan->loan.place == change.field.child &&
          loan->loan.incarnation == change.field.child_incarnation);

    NLSemanticBindingView formal;
    NLSemanticValueView alias, old, current, sibling, returned;
    NLSemanticPlaceView original, parent_after, field_after, neighbor,
        neighbor_after;
    NLSemanticScopeView scope;
    CHECK(nl_semantic_binding_view(parameters.entry, parameters.parameters[0],
                                   &formal) &&
          formal.value == actual->results[0].value &&
          nl_semantic_value_view(change.before, target->results[0].value,
                                 &alias) &&
          alias.reference.place == change.field.child &&
          alias.reference.incarnation == change.field.child_incarnation &&
          alias.reference.scope == loan->loan.scope &&
          alias.reference.writable);
    CHECK(
        nl_semantic_scope_view(change.before, loan->loan.scope, &scope) &&
        scope.active &&
        nl_semantic_scope_view(parameters.handoff, loan->loan.scope, &scope) &&
        scope.active &&
        nl_semantic_scope_view(n->context, loan->loan.scope, &scope) &&
        !scope.active);
    NLSemanticBindingView ended;
    CHECK(
        nl_semantic_binding_view(n->context, actual->symbol, &ended) &&
        ended.availability == NL_CONSUMED &&
        nl_semantic_binding_view(parameters.handoff, target->symbol, &ended) &&
        ended.availability == NL_CONSUMED);
    CHECK(
        nl_semantic_place_view(change.before, change.field.parent, &original) &&
        nl_semantic_place_view(parameters.handoff, change.field.parent,
                               &parent_after) &&
        original.live && parent_after.live &&
        original.incarnation == parent_after.incarnation &&
        original.fixed_fields[change.field.index] == change.field.child &&
        parent_after.fixed_fields[change.field.index] == change.field.child &&
        nl_semantic_place_view(parameters.handoff, change.field.child,
                               &field_after) &&
        field_after.live &&
        field_after.incarnation == change.field.child_incarnation &&
        field_after.current_value == change.incoming);
    const NLPlaceId other = original.fixed_fields[1 - change.field.index];
    CHECK(nl_semantic_place_view(change.before, other, &neighbor) &&
          nl_semantic_place_view(parameters.handoff, other, &neighbor_after) &&
          neighbor.live && neighbor_after.live &&
          neighbor.incarnation == neighbor_after.incarnation &&
          neighbor.current_fact == neighbor_after.current_fact &&
          neighbor.current_value == neighbor_after.current_value);
    CHECK(
        nl_semantic_value_view(change.before, change.result, &old) &&
        old.scalar_known &&
        nl_semantic_value_view(parameters.handoff, change.incoming, &current) &&
        current.scalar_known &&
        nl_semantic_value_view(parameters.handoff, neighbor.current_value,
                               &sibling) &&
        sibling.scalar_known &&
        nl_semantic_value_view(parameters.handoff, proof.result.value,
                               &returned) &&
        returned.scalar_known && returned.scalar_value == old.scalar_value);
    printf("%zu,%zu,%zu,%zu,%d,%d,1\n", change.field.index, old.scalar_value,
           current.scalar_value, sibling.scalar_value,
           actual->symbol != loan->loan.ref_symbol,
           target->symbol != parameters.parameters[0]);
    return true;
}

int main(int argc, char **argv)
{
    TestNode n = {0};
    const bool ok = argc == 2 && node_checked_load(argv[1], &n) && observe(&n);
    node_checked_destroy(&n);
    return ok ? 0 : 1;
}
