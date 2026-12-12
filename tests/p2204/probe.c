#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"

#include <stdio.h>

static NLCheckedNodeId find_after(const NLCheckedFragment *f,
                                  NLCheckedKind kind, NLCheckedNodeId start)
{
    for (NLCheckedNodeId i = start + 1; i <= nl_checked_node_count(f); ++i)
        if (nl_checked_node_view(f, i)->kind == kind)
            return i;
    return 0;
}

static bool same_result(NLCheckedResult a, NLCheckedResult b)
{
    return a.type == b.type && a.value == b.value;
}

static const NLCheckedNodeView *block(const NLCheckedFragment *f)
{
    return nl_checked_node_view(f, nl_checked_root(f));
}

static bool same_scalar(const NLSemanticContext *left, NLValueId a,
                        const NLSemanticContext *right, NLValueId b)
{
    NLSemanticValueView x, y;
    return nl_semantic_value_view(left, a, &x) &&
           nl_semantic_value_view(right, b, &y) && x.type == y.type &&
           x.scalar_known && y.scalar_known && x.scalar_value == y.scalar_value;
}

static bool producer_payload(const NLCheckedFragment *f, NLCheckedNodeId id,
                             const NLSemanticContext *entry, NLSymbolId first,
                             size_t variant, NLCheckedResult result)
{
    const NLCheckedNodeView *construct = nl_checked_node_view(f, id);
    CHECK(construct && construct->kind == NL_CHECKED_SUM_CONSTRUCTOR &&
          construct->variant == variant &&
          same_result(construct->results[0], result));
    const NLCheckedNodeView *operand =
        nl_checked_node_view(f, construct->initializer);
    const NLSemanticContext *world = nl_checked_context(f);
    NLSemanticBindingView formal;
    NLSemanticValueView package;
    CHECK(operand && operand->symbol == first + variant &&
          nl_semantic_binding_view(entry, operand->symbol, &formal) &&
          nl_semantic_value_view(world, result.value, &package) &&
          package.variant == variant);
    if (package.sum_payload != operand->results[0].value)
        fprintf(stderr, "tag %zu package %zu payload %zu, issued operand %zu\n",
                variant, result.value, package.sum_payload,
                operand->results[0].value);
    CHECK(package.sum_payload == operand->results[0].value &&
          same_scalar(world, package.sum_payload, entry, formal.value));
    return true;
}

static bool producer_values(const NLCheckedFragment *adapter,
                            NLCheckedNodeId id, size_t *variant)
{
    const NLCheckedNodeView *call = nl_checked_node_view(adapter, id);
    const NLCheckedFragment *producer = nl_checked_call_body(adapter, id);
    const NLSymbolId first = nl_h_custody_exact_formals(adapter, id);
    CHECK(call && producer && block(producer) && call->argument_count == 3 &&
          first && same_result(call->results[0], block(producer)->results[0]));
    const NLSemanticContext *world = nl_checked_context(producer);
    NLCheckedNodeId arg = call->first_argument;
    for (size_t i = 0; i < 3; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(adapter, arg);
        NLSemanticBindingView formal;
        CHECK(actual && actual->result_count == 1 &&
              nl_semantic_binding_view(world, first + i, &formal) &&
              formal.value == actual->results[0].value &&
              formal.type == actual->type);
        arg = actual->next_argument;
    }
    const NLCheckedNodeId selection = find_after(producer, NL_CHECKED_IF, 0);
    *variant = 0;
    if (!selection) {
        const NLCheckedNodeView *root = block(producer);
        const NLCheckedNodeView *tail =
            nl_checked_node_view(producer, root->tail);
        CHECK(tail && (tail->variant == 1 || tail->variant == 2));
        *variant = tail->variant;
        return producer_payload(producer, root->tail, world, first, *variant,
                                root->results[0]);
    }
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm =
            nl_checked_if_arm(producer, selection, i);
        const NLCheckedNodeView *edge = block(arm);
        CHECK(edge && !edge->terminates && edge->result_count == 1);
        const NLCheckedNodeView *body =
            nl_checked_node_view(arm, edge->initializer);
        CHECK(body && same_result(body->results[0], edge->results[0]));
        CHECK(producer_payload(arm, body->tail, world, first, i + 1,
                               edge->results[0]));
    }
    return true;
}

static bool adapter_exits(const NLCheckedFragment *adapter,
                          NLCheckedNodeId producer, size_t variant)
{
    const NLCheckedNodeId id = find_after(adapter, NL_CHECKED_MATCH, 0);
    const NLCheckedNodeView *match = nl_checked_node_view(adapter, id);
    CHECK(match && !match->terminates && match->normal_arms == 1 &&
          match->result_count == 1 && !match->returned.type);
    const NLCheckedNodeView *input =
        nl_checked_node_view(adapter, match->initializer);
    const NLSemanticContext *world = nl_checked_context(adapter);
    NLSemanticValueView scrutinee;
    CHECK(input && input->result_count == 1 &&
          nl_semantic_value_view(world, input->results[0].value, &scrutinee) &&
          scrutinee.variant == variant);
    if (variant) {
        const NLCheckedFragment *body = nl_checked_call_body(adapter, producer);
        const NLSemanticContext *post = nl_checked_context(body);
        NLSemanticValueView package;
        CHECK(input == nl_checked_node_view(adapter, producer) && block(body) &&
              nl_semantic_value_view(post, block(body)->results[0].value,
                                     &package) &&
              package.variant == variant);
        if (!scrutinee.sum_payload)
            fprintf(stderr, "issued tag %zu lost its match payload\n", variant);
        CHECK(same_scalar(world, scrutinee.sum_payload, post,
                          package.sum_payload));
    } else {
        CHECK(!scrutinee.sum_payload);
    }
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(adapter, id, i);
        const NLCheckedNodeView *edge = block(arm);
        CHECK(edge && edge->kind == NL_CHECKED_MATCH_ARM);
        const NLCheckedNodeView *body =
            nl_checked_node_view(arm, edge->initializer);
        CHECK(body && edge->symbol);
        NLSemanticBindingView binder;
        CHECK(nl_semantic_binding_view(nl_checked_context(arm), edge->symbol,
                                       &binder));
        if (edge->variant == variant)
            CHECK(binder.value == scrutinee.sum_payload &&
                  same_scalar(nl_checked_context(arm), binder.value, world,
                              scrutinee.sum_payload));
        const NLControlExits *exits = nl_checked_control_exits(arm);
        if (edge->variant == 1) {
            const NLCheckedNodeView *tail =
                nl_checked_node_view(arm, body->tail);
            CHECK(!edge->terminates && !nl_control_exits_count(exits) &&
                  edge->type == match->type && edge->result_count == 1 &&
                  tail && same_result(edge->results[0], tail->results[0]));
            if (tail->kind == NL_CHECKED_SUM_CONSTRUCTOR) {
                NLSemanticValueView package;
                CHECK(tail->variant == 1 &&
                      nl_semantic_value_view(nl_checked_context(arm),
                                             edge->results[0].value, &package));
                tail = nl_checked_node_view(arm, tail->initializer);
                CHECK(tail && package.variant == 1 &&
                      package.sum_payload == tail->results[0].value);
            }
            CHECK(tail->symbol == edge->symbol);
        } else {
            CHECK(edge->variant == 2 && edge->terminates &&
                  nl_control_exits_count(exits) == 1 && !edge->result_count);
            const NLCheckedNodeView *first =
                nl_checked_node_view(arm, body->first_item);
            CHECK(first);
            const NLCheckedNodeView *ret =
                first->kind == NL_CHECKED_BINDING
                    ? nl_checked_node_view(arm, first->next_item)
                    : first;
            const NLControlExitView *exit = nl_control_exit_view(exits, 0);
            CHECK(ret && ret->kind == NL_CHECKED_RETURN && ret->terminates &&
                  exit && exit->kind == NL_EXIT_RETURN && exit->count == 1 &&
                  exit->target == adapter->function_target &&
                  same_result(ret->returned, exit->values[0]) &&
                  same_result(edge->returned, exit->values[0]));
            const NLCheckedNodeView *construct =
                nl_checked_node_view(arm, ret->initializer);
            CHECK(construct && construct->kind == NL_CHECKED_SUM_CONSTRUCTOR &&
                  construct->variant == 2);
            const NLCheckedNodeView *operand =
                nl_checked_node_view(arm, construct->initializer);
            NLSemanticValueView package;
            CHECK(operand &&
                  nl_semantic_value_view(
                      nl_control_state_context((NLControlState *)exit->state),
                      exit->values[0].value, &package) &&
                  package.variant == 2 &&
                  package.sum_payload == operand->results[0].value);
            if (first != ret) {
                const NLCheckedNodeView *copy =
                    nl_checked_node_view(arm, first->initializer);
                CHECK(copy && copy->value_use == NL_VALUE_COPIED &&
                      copy->symbol == edge->symbol &&
                      first->symbol == operand->symbol);
            } else {
                CHECK(operand->symbol == edge->symbol);
            }
        }
    }
    return true;
}

static bool observe(const TestNode *n)
{
    const NLCheckedNodeId entry = nl_checked_root(n->entry);
    const NLCheckedFragment *caller = nl_checked_call_body(n->entry, entry);
    CHECK(caller &&
          nl_h_custody_entry_evidence(n->entry) == NL_ENTRY_EVIDENCE_WORLD);
    const NLCheckedNodeId id =
        find_after(caller, NL_CHECKED_REGISTERED_CALL, 0);
    const NLCheckedNodeView *call = nl_checked_node_view(caller, id);
    const NLCheckedFragment *adapter = nl_checked_call_body(caller, id);
    CHECK(call && adapter && block(adapter) &&
          same_result(call->results[0], block(adapter)->results[0]));
    const NLCheckedNodeId producer =
        find_after(adapter, NL_CHECKED_REGISTERED_CALL, 0);
    const NLCheckedNodeId post =
        find_after(adapter, NL_CHECKED_REGISTERED_CALL, producer);
    const NLCheckedNodeView *ack = nl_checked_node_view(adapter, post);
    const NLCheckedNodeId matching = find_after(caller, NL_CHECKED_MATCH, 0);
    const NLCheckedNodeView *match = nl_checked_node_view(caller, matching);
    size_t variant;
    CHECK(producer_values(adapter, producer, &variant) &&
          adapter_exits(adapter, producer, variant) && ack &&
          nl_checked_call_body(adapter, post) && match &&
          match->normal_arms == 2);
    const NLCheckedNodeView *input =
        nl_checked_node_view(caller, match->initializer);
    NLSemanticBindingView received;
    CHECK(input &&
          nl_semantic_binding_view(n->context, input->symbol, &received) &&
          received.value == call->results[0].value);
    const NLCheckedNodeView *producer_call =
        nl_checked_node_view(adapter, producer);
    printf("%zu %zu %zu %zu", nl_checked_node_view(n->entry, entry)->function,
           ack->function, producer_call->function, input->symbol);
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm =
            nl_checked_match_arm(caller, matching, i);
        const NLCheckedNodeView *edge = block(arm);
        CHECK(edge && !edge->terminates && edge->symbol);
        const NLCheckedNodeView *body =
            nl_checked_node_view(arm, edge->initializer);
        CHECK(body);
        const NLCheckedNodeView *observation =
            nl_checked_node_view(arm, body->first_item);
        CHECK(observation && observation->kind == NL_CHECKED_BINDING);
        const NLCheckedNodeView *value =
            nl_checked_node_view(arm, observation->initializer);
        CHECK(value && value->symbol == edge->symbol);
        printf(" %zu %zu", edge->variant, observation->symbol);
    }
    puts("");
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    TestNode n = {0};
    const bool ok = node_checked_load(argv[1], &n) && observe(&n);
    node_checked_destroy(&n);
    return ok ? 0 : 1;
}
