#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"

#include <stdlib.h>
#include <string.h>

static bool from_loan(NLReferenceFacts ref, const NLCheckedLoanPlan *loan)
{
    return ref.place == loan->place && ref.incarnation == loan->incarnation &&
           ref.scope == loan->scope && !ref.occurrence_dependency &&
           ref.provenance == NL_PROVENANCE_VALID && ref.readable &&
           ref.writable == (loan->access == NL_ACCESS_WRITE);
}

static bool check_call(const NLCheckedFragment *main_body,
                       const NLCheckedNodeView *node, NLCheckedNodeId call_id)
{
    const NLCheckedLoanPlan *loan = &node->loan;
    const NLCheckedNodeView *call = nl_checked_node_view(main_body, call_id);
    const NLCheckedNodeView *actual =
        nl_checked_node_view(main_body, call->first_argument);
    const NLCheckedFragment *body = nl_checked_call_body(main_body, call_id);
    const NLSemanticContext *world = nl_checked_context(main_body);
    const NLCheckedNodeView *block =
        body ? nl_checked_node_view(body, nl_checked_root(body)) : NULL;
    const NLCheckedNodeView *op =
        block ? nl_checked_node_view(body, block->tail) : NULL;
    const NLCheckedNodeView *target =
        op ? nl_checked_node_view(body, op->first_argument) : NULL;
    NLSemanticValueView argument, destination;
    NLSemanticScopeView scope;
    CHECK(body && nl_checked_source(body) &&
          nl_checked_context(body) == world && loan->implicit_local &&
          loan->normal_result_forwarded && loan->body_nonescape_proved &&
          nl_semantic_scope_view(world, loan->scope, &scope) && !scope.active &&
          actual && actual->symbol == loan->ref_symbol &&
          actual->result_count == 1 &&
          nl_semantic_value_view(world, actual->results[0].value, &argument) &&
          !argument.reference_count && from_loan(argument.reference, loan));
    const bool writes = loan->access == NL_ACCESS_WRITE;
    CHECK(
        op &&
        op->kind == (writes ? NL_CHECKED_REPLACE : NL_CHECKED_LINK_READ) &&
        op->result_count == 1 && call->result_count == 1 &&
        node->result_count == 1 &&
        op->results[0].value == call->results[0].value &&
        op->results[0].type == call->results[0].type &&
        node->results[0].value == call->results[0].value && target &&
        target->result_count == 1 &&
        nl_semantic_value_view(world, target->results[0].value, &destination) &&
        !destination.reference_count);
    if (destination.reference.place == loan->place)
        return from_loan(destination.reference, loan);
    NLSemanticPlaceView member;
    CHECK(nl_semantic_place_view(world, destination.reference.place, &member) &&
          member.parent_aggregate == loan->place &&
          member.parent_incarnation == loan->incarnation &&
          member.incarnation == destination.reference.incarnation);
    NLReferenceFacts root = destination.reference;
    root.place = member.parent_aggregate;
    root.incarnation = member.parent_incarnation;
    CHECK(from_loan(root, loan));
    return !writes || (op->field.present && op->field.parent == loan->place &&
                       op->field.child == destination.reference.place &&
                       op->field.old_value == op->results[0].value &&
                       op->field.child_fact != op->field.child_post_fact);
}

static bool check_payload(const NLCheckedFragment *arm,
                          const NLCheckedNodeView *pattern,
                          const NLCheckedLoanPlan *loan)
{
    const NLSemanticContext *world = nl_checked_context(arm);
    const NLCheckedNodeView *block =
        nl_checked_node_view(arm, pattern->initializer);
    const NLCheckedNodeView *read =
        block ? nl_checked_node_view(arm, block->tail) : NULL;
    const NLCheckedNodeView *target =
        read ? nl_checked_node_view(arm, read->first_argument) : NULL;
    NLSemanticValueView payload;
    CHECK(read && read->kind == NL_CHECKED_LINK_READ && target &&
          target->symbol == pattern->symbol && target->result_count == 1 &&
          nl_semantic_value_view(world, target->results[0].value, &payload) &&
          !payload.reference_count);
    const NLReferenceFacts ref = payload.reference;
    NLSemanticScopeView scope;
    NLSemanticPlaceView root, child;
    NLSemanticOccurrenceView occurrence;
    return ref.provenance == NL_PROVENANCE_VALID && ref.readable &&
           ref.writable == (loan->access == NL_ACCESS_WRITE) &&
           nl_semantic_scope_view(world, ref.scope, &scope) && !scope.active &&
           scope.parent == loan->scope && !scope.parent_authority &&
           nl_semantic_place_view(world, loan->place, &root) &&
           root.incarnation == loan->incarnation &&
           root.payload_occurrence == ref.occurrence_dependency &&
           nl_semantic_occurrence_view(world, ref.occurrence_dependency,
                                       &occurrence) &&
           occurrence.live && occurrence.root == loan->place &&
           occurrence.variant == pattern->variant &&
           occurrence.payload_place == ref.place &&
           nl_semantic_place_view(world, ref.place, &child) &&
           child.parent_sum == loan->place &&
           child.incarnation == ref.incarnation;
}

static bool check_match_call(const NLCheckedFragment *main_body,
                             const NLCheckedNodeView *node, NLCheckedNodeId id)
{
    const NLCheckedFragment *body = nl_checked_call_body(main_body, id);
    const NLSemanticContext *world = nl_checked_context(main_body);
    const NLCheckedNodeView *block =
        body ? nl_checked_node_view(body, nl_checked_root(body)) : NULL;
    const NLCheckedNodeView *match =
        block ? nl_checked_node_view(body, block->tail) : NULL;
    const NLCheckedNodeView *ref =
        match ? nl_checked_node_view(body, match->initializer) : NULL;
    const NLCheckedNodeView *call = nl_checked_node_view(main_body, id);
    NLSemanticScopeView scope;
    NLSemanticValueView formal, result;
    CHECK(body && nl_checked_context(body) == world && match &&
          match->kind == NL_CHECKED_MATCH && match->borrowed_match && ref &&
          ref->result_count == 1 && node->loan.normal_result_forwarded &&
          node->loan.body_nonescape_proved &&
          nl_semantic_scope_view(world, node->loan.scope, &scope) &&
          !scope.active &&
          nl_semantic_value_view(world, ref->results[0].value, &formal) &&
          from_loan(formal.reference, &node->loan) &&
          match->result_count == 1 && call->result_count == 1 &&
          node->result_count == 1 &&
          match->results[0].value == call->results[0].value &&
          call->results[0].value == node->results[0].value &&
          nl_semantic_value_view(world, match->results[0].value, &result) &&
          result.scalar_known && result.scalar_value == 23);
    size_t payloads = 0;
    for (size_t i = 0; i < match->item_count; ++i) {
        const NLCheckedFragment *arm =
            nl_checked_match_arm(body, block->tail, i);
        const NLCheckedNodeView *pattern =
            arm ? nl_checked_node_view(arm, nl_checked_root(arm)) : NULL;
        CHECK(pattern);
        if (pattern->symbol) {
            CHECK(check_payload(arm, pattern, &node->loan));
            ++payloads;
        }
    }
    return payloads == 1;
}

static bool check_unit(const TestNode *unit, bool borrowed_match)
{
    CHECK(nl_h_custody_entry_sealed(unit->entry));
    const NLCheckedFragment *main_body =
        nl_checked_call_body(unit->entry, nl_checked_root(unit->entry));
    CHECK(main_body);
    size_t reads = 0, writes = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(main_body); ++id) {
        const NLCheckedNodeView *node = nl_checked_node_view(main_body, id);
        if (node->kind != NL_CHECKED_LOAN_HEADER)
            continue;
        const NLCheckedNodeView *block =
            nl_checked_node_view(main_body, node->initializer);
        const NLCheckedNodeView *call =
            block ? nl_checked_node_view(main_body, block->tail) : NULL;
        if (!call || call->kind != NL_CHECKED_REGISTERED_CALL)
            continue;
        CHECK(borrowed_match ? check_match_call(main_body, node, block->tail)
                             : check_call(main_body, node, block->tail));
        reads += node->loan.access == NL_ACCESS_READ;
        writes += node->loan.access == NL_ACCESS_WRITE;
    }
    return borrowed_match ? reads == 1 && writes == 0
                          : reads == 2 && writes == 1;
}

int main(int argc, char **argv)
{
    const bool borrowed_match = argc == 3 && !strcmp(argv[2], "borrowed-match");
    if (argc != 2 && !borrowed_match)
        return EXIT_FAILURE;
    TestNode unit = {0};
    const bool ok =
        node_checked_load(argv[1], &unit) && check_unit(&unit, borrowed_match);
    node_checked_destroy(&unit);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
