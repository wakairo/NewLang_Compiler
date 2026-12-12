#include "../../src/copy_old_result_internal.h"
#include "../support/node_checked.h"

#include <stdio.h>

static NLCheckedNodeId unique_node(const NLCheckedFragment *fragment,
                                   NLCheckedKind kind)
{
    NLCheckedNodeId result = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(fragment); ++i) {
        if (nl_checked_node_view(fragment, i)->kind == kind) {
            if (result)
                return 0;
            result = i;
        }
    }
    return result;
}

static const NLCheckedNodeView *binding_for(const NLCheckedFragment *fragment,
                                            NLCheckedNodeId initializer)
{
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(fragment); ++i) {
        const NLCheckedNodeView *node = nl_checked_node_view(fragment, i);
        if (node->kind == NL_CHECKED_BINDING &&
            node->initializer == initializer)
            return node;
    }
    return NULL;
}

static const NLCheckedNodeView *
field_observation(const NLCheckedFragment *fragment, NLCheckedNodeId item,
                  NLPlaceId child, NLSymbolId *binding)
{
    for (; item;) {
        const NLCheckedNodeView *statement =
            nl_checked_node_view(fragment, item);
        if (!statement)
            return NULL;
        const NLCheckedNodeView *value =
            nl_checked_node_view(fragment, statement->initializer);
        if ((statement->kind == NL_CHECKED_BINDING ||
             statement->kind == NL_CHECKED_STATEMENT) &&
            value && value->kind == NL_CHECKED_FIELD_READ &&
            value->field.child == child) {
            *binding =
                statement->kind == NL_CHECKED_BINDING ? statement->symbol : 0;
            return value;
        }
        item = statement->next_item;
    }
    return NULL;
}

static NLCheckedNodeId origin(const NLCheckedFragment *fragment,
                              NLCheckedNodeId id)
{
    while (id) {
        const NLCheckedNodeView *node = nl_checked_node_view(fragment, id);
        if (!node || node->kind != NL_CHECKED_IDENTIFIER)
            return node ? id : 0;
        if (node->value_use != NL_VALUE_COPIED || !node->symbol)
            return 0;
        NLCheckedNodeId initializer = 0;
        for (NLCheckedNodeId i = 1; i < id; ++i) {
            const NLCheckedNodeView *binding =
                nl_checked_node_view(fragment, i);
            if (binding->kind == NL_CHECKED_BINDING &&
                binding->symbol == node->symbol) {
                initializer = binding->initializer;
                break;
            }
        }
        id = initializer;
    }
    return 0;
}

static bool u8_value(const NLSemanticContext *world, NLValueId id, size_t *out)
{
    NLSemanticValueView value;
    if (!nl_semantic_value_view(world, id, &value) ||
        value.type != nl_semantic_core_type(world, NL_TYPE_U8) ||
        value.dependencies != NL_DEPENDENCY_FREE ||
        value.value_dependency_count || !value.scalar_known ||
        value.scalar_value > 255)
        return false;
    *out = value.scalar_value;
    return true;
}

static bool observe_change(const NLCopyBodyParameters *parameters,
                           const NLCheckedNodeView *loan,
                           const NLCopyBodyEventView *change, size_t *old,
                           size_t *current, size_t *sibling)
{
    const NLCheckedField *field = &change->field;
    CHECK(change->kind == NL_COPY_BODY_CHANGE && field->index < 2 &&
          loan->field.present && field->index == loan->field.index &&
          field->parent == loan->field.parent &&
          field->child == loan->field.child &&
          field->parent_incarnation == loan->field.parent_incarnation &&
          field->child_incarnation == loan->field.child_incarnation);
    const NLSemanticContext *worlds[] = {change->before, change->after,
                                         parameters->handoff};
    NLSemanticPlaceView roots[3], fields[3], neighbors[3];
    for (size_t i = 0; i < 3; ++i) {
        CHECK(nl_semantic_place_view(worlds[i], field->parent, &roots[i]) &&
              roots[i].live &&
              roots[i].incarnation == field->parent_incarnation &&
              roots[i].fixed_field_count == 2 &&
              roots[i].fixed_fields[field->index] == field->child &&
              nl_semantic_place_view(worlds[i], field->child, &fields[i]) &&
              fields[i].live &&
              fields[i].incarnation == field->child_incarnation &&
              fields[i].parent_aggregate == field->parent &&
              fields[i].parent_field_index == field->index &&
              roots[i].fixed_fields[1 - field->index] ==
                  roots[0].fixed_fields[1 - field->index] &&
              nl_semantic_place_view(worlds[i],
                                     roots[i].fixed_fields[1 - field->index],
                                     &neighbors[i]) &&
              neighbors[i].live &&
              neighbors[i].incarnation == neighbors[0].incarnation &&
              neighbors[i].current_fact == neighbors[0].current_fact &&
              neighbors[i].current_value == neighbors[0].current_value);
    }
    CHECK(change->result == field->old_value &&
          fields[0].current_value == field->old_value &&
          fields[1].current_value == field->new_value &&
          fields[2].current_value == field->new_value &&
          fields[0].current_fact != fields[1].current_fact &&
          fields[1].current_fact == fields[2].current_fact &&
          u8_value(change->before, field->old_value, old) &&
          u8_value(change->after, field->new_value, current) &&
          u8_value(change->after, neighbors[1].current_value, sibling));
    return true;
}

static bool observe(const TestNode *test)
{
    const NLCheckedNodeId main_id = nl_checked_root(test->entry);
    const NLCheckedNodeView *main_call =
        nl_checked_node_view(test->entry, main_id);
    const NLCheckedFragment *caller =
        nl_checked_call_body(test->entry, main_id);
    const NLCheckedNodeId helper_id =
        unique_node(caller, NL_CHECKED_REGISTERED_CALL);
    const NLCheckedNodeView *helper_call =
        nl_checked_node_view(caller, helper_id);
    const NLCheckedFragment *helper = nl_checked_call_body(caller, helper_id);
    CHECK(main_call && main_call->kind == NL_CHECKED_REGISTERED_CALL &&
          helper_call && helper);
    const NLSemanticContext *world = nl_checked_context(helper);
    const NLCheckedNodeView *root =
        nl_checked_node_view(helper, nl_checked_root(helper));
    const NLCheckedNodeId loan_id = unique_node(helper, NL_CHECKED_LOAN_HEADER);
    const NLCheckedNodeId writer_id =
        unique_node(helper, NL_CHECKED_REGISTERED_CALL);
    const NLCheckedNodeView *loan = nl_checked_node_view(helper, loan_id);
    const NLCheckedNodeView *writer = nl_checked_node_view(helper, writer_id);
    const NLCheckedNodeView *loan_body =
        loan ? nl_checked_node_view(helper, loan->initializer) : NULL;
    const NLCheckedNodeView *result =
        root ? nl_checked_node_view(helper, root->tail) : NULL;
    NLCopyBodyParameters parameters;
    NLCopyBodyView body;
    NLCopyBodyEventView change;
    CHECK(root && root->kind == NL_CHECKED_BLOCK && !root->terminates &&
          root->result_count == 1 && result && result->result_count == 1 &&
          root->results[0].value == result->results[0].value &&
          origin(helper, root->tail) == loan_id && loan && loan_body &&
          writer && loan->loan.body_nonescape_proved &&
          loan->loan.normal_result_forwarded &&
          origin(helper, loan_body->tail) == writer_id &&
          nl_checked_copy_body_parameters(helper, writer_id, &parameters) &&
          parameters.loan == loan_id &&
          nl_checked_copy_body_view(helper, writer_id, &body) &&
          body.result.value == writer->results[0].value &&
          body.event_count == 1 &&
          nl_checked_copy_body_event(helper, writer_id, 0, &change) &&
          copy_old_result(&body, &change,
                          nl_semantic_core_type(world, NL_TYPE_U8)));
    const NLCheckStatus status = nl_checked_copy_body_parameters_validate(
        helper, writer_id, &parameters);
    CHECK(status == NL_CHECK_OK);

    NLSemanticScopeView entry, handoff, finished;
    NLSemanticPlaceView ended_original;
    NLSemanticBindingView formal_value;
    const NLCheckedNodeView *incoming =
        nl_checked_node_view(helper, parameters.arguments[1]);
    const NLCheckedNodeView *loan_binding = binding_for(helper, loan_id);
    size_t requested, old, current, sibling, delivered, copy;
    CHECK(
        incoming && incoming->result_count == 1 &&
        nl_semantic_binding_view(parameters.entry, parameters.parameters[1],
                                 &formal_value) &&
        formal_value.value == incoming->results[0].value &&
        u8_value(parameters.entry, formal_value.value, &requested) &&
        nl_semantic_scope_view(parameters.entry, loan->loan.scope, &entry) &&
        nl_semantic_scope_view(parameters.handoff, loan->loan.scope,
                               &handoff) &&
        nl_semantic_scope_view(world, loan->loan.scope, &finished) &&
        entry.active && handoff.active && !finished.active &&
        nl_semantic_place_view(world, loan->field.parent, &ended_original) &&
        !ended_original.live &&
        observe_change(&parameters, loan, &change, &old, &current, &sibling) &&
        requested == current);
    size_t current_copy, sibling_copy;
    NLSemanticPlaceView original, neighbor;
    CHECK(loan_binding &&
          nl_semantic_place_view(change.after, loan->field.parent, &original));
    const NLPlaceId neighbor_place =
        original.fixed_fields[1 - loan->field.index];
    NLSymbolId current_binding = 0, sibling_binding = 0;
    const NLCheckedNodeView *current_read = field_observation(
        helper, loan_binding->next_item, change.field.child, &current_binding);
    const NLCheckedNodeView *sibling_read = field_observation(
        helper, loan_binding->next_item, neighbor_place, &sibling_binding);
    CHECK(nl_semantic_place_view(change.after, neighbor_place, &neighbor) &&
          current_read && current_read->value_use == NL_VALUE_COPIED &&
          current_read->field.child_incarnation ==
              change.field.child_incarnation &&
          current_read->field.child_fact == change.field.child_post_fact &&
          u8_value(world, current_read->results[0].value, &current_copy) &&
          current_copy == current && sibling_read &&
          sibling_read->value_use == NL_VALUE_COPIED &&
          sibling_read->field.child_incarnation == neighbor.incarnation &&
          sibling_read->field.child_fact == neighbor.current_fact &&
          u8_value(world, sibling_read->results[0].value, &sibling_copy) &&
          sibling_copy == sibling);

    const NLCheckedNodeView *received = binding_for(caller, helper_id);
    const NLCheckedNodeView *report =
        received ? nl_checked_node_view(caller, received->next_item) : NULL;
    const NLCheckedNodeView *use =
        report ? nl_checked_node_view(caller, report->initializer) : NULL;
    CHECK(helper_call->result_count == 1 &&
          helper_call->results[0].value == root->results[0].value && report &&
          report->kind == NL_CHECKED_BINDING && use && use->result_count == 1 &&
          origin(caller, report->initializer) == helper_id &&
          u8_value(nl_checked_context(caller), helper_call->results[0].value,
                   &delivered) &&
          u8_value(nl_checked_context(caller), use->results[0].value, &copy) &&
          old == delivered && old == copy);
    printf("%zu %zu %zu %zu %zu %zu %zu %zu %zu %zu %zu %zu %zu\n",
           main_call->function, helper_call->function, writer->function,
           parameters.parameters[0], loan->field.base, loan->field.index,
           current_binding, sibling_binding, received->symbol, report->symbol,
           old, current, sibling);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    TestNode test = {0};
    const bool ok = node_checked_load(argv[1], &test) && observe(&test);
    node_checked_destroy(&test);
    return ok ? 0 : 1;
}
