#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"

#include <stdio.h>

static const NLCheckedNodeView *root(const NLCheckedFragment *f)
{
    return nl_checked_node_view(f, nl_checked_root(f));
}

static NLCheckedNodeId find(const NLCheckedFragment *f, NLCheckedKind kind)
{
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i)
        if (nl_checked_node_view(f, i)->kind == kind)
            return i;
    return 0;
}

static bool named(const NLCheckedFragment *f, const NLCheckedNodeView *n,
                  const char *name)
{
    NLSourceView word;
    return nl_source_view(nl_checked_source(f), n->name, &word) &&
           word.length == strlen(name) &&
           memcmp(word.bytes, name, word.length) == 0;
}

static bool same_result(NLCheckedResult a, NLCheckedResult b)
{
    return a.type == b.type && a.value == b.value;
}

static bool plain_unknown(const NLCheckedFragment *f, NLCheckedResult result)
{
    NLSemanticValueView value;
    return nl_semantic_value_view(nl_checked_context(f), result.value,
                                  &value) &&
           value.type == result.type && !value.variant && !value.sum_payload;
}

static bool constructor(const NLCheckedFragment *arm, size_t tag, NLTypeId type,
                        NLTypeId payload_type, size_t expected,
                        size_t *producer)
{
    const NLCheckedNodeView *edge = root(arm);
    CHECK(edge && !edge->terminates && edge->result_count == 1 &&
          edge->type == type);
    const NLCheckedNodeView *block =
        nl_checked_node_view(arm, edge->initializer);
    CHECK(block && same_result(block->results[0], edge->results[0]));
    const NLCheckedNodeView *node = nl_checked_node_view(arm, block->tail);
    const NLSemanticContext *world = nl_checked_context(arm);
    NLSemanticValueView value;
    CHECK(node && node->kind == NL_CHECKED_SUM_CONSTRUCTOR &&
          same_result(edge->results[0], node->results[0]) &&
          nl_semantic_value_view(world, node->results[0].value, &value) &&
          value.type == type && node->variant == tag && value.variant == tag);
    if (tag == 1) {
        CHECK(!node->initializer && !value.sum_payload);
    } else {
        const NLCheckedNodeView *call =
            nl_checked_node_view(arm, node->initializer);
        NLSemanticValueView payload;
        CHECK(call && named(arm, call, "payload") &&
              call->kind == NL_CHECKED_REGISTERED_CALL &&
              call->results[0].value == value.sum_payload &&
              nl_checked_call_body(arm, node->initializer) &&
              nl_semantic_value_view(world, value.sum_payload, &payload) &&
              payload.type == payload_type &&
              payload.sum_owner == node->results[0].value &&
              payload.scalar_known && payload.scalar_value == expected);
        *producer = call->function;
    }
    return true;
}

static bool inspect_match(const NLCheckedFragment *body, NLTypeId option,
                          NLTypeId scalar, size_t *witness)
{
    const NLCheckedNodeId id = find(body, NL_CHECKED_MATCH);
    const NLCheckedNodeView *match = nl_checked_node_view(body, id);
    CHECK(match && match->normal_arms == 2 && !match->terminates &&
          match->type == scalar && match->result_count == 1);
    const NLCheckedNodeView *input =
        nl_checked_node_view(body, match->initializer);
    CHECK(input && input->type == option &&
          input->value_use == NL_VALUE_COPIED &&
          plain_unknown(body, input->results[0]));
    unsigned tags = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(body, id, i);
        const NLCheckedNodeView *edge = root(arm);
        const NLSemanticContext *world = nl_checked_context(arm);
        CHECK(edge && world != nl_checked_context(body) && !edge->terminates &&
              edge->type == scalar && edge->variant >= 1 && edge->variant <= 2);
        tags |= 1U << edge->variant;
        const NLCheckedNodeView *block =
            nl_checked_node_view(arm, edge->initializer);
        CHECK(block && same_result(edge->results[0], block->results[0]));
        const NLCheckedNodeView *call = nl_checked_node_view(arm, block->tail);
        CHECK(call && named(arm, call, "witness") &&
              nl_checked_call_body(arm, block->tail));
        const NLCheckedNodeView *actual =
            nl_checked_node_view(arm, call->first_argument);
        CHECK(actual && actual->type == scalar);
        if (edge->variant == 2) {
            NLSemanticBindingView binder;
            CHECK(edge->symbol && actual->symbol == edge->symbol &&
                  nl_semantic_binding_view(world, edge->symbol, &binder) &&
                  binder.type == scalar);
        } else {
            CHECK(!edge->symbol && !actual->symbol);
        }
        CHECK(!*witness || *witness == call->function);
        *witness = call->function;
    }
    CHECK(tags == ((1U << 1) | (1U << 2)));
    return true;
}

static bool observe(const TestNode *fixture, size_t first)
{
    const NLCheckedFragment *entry = fixture->entry;
    const NLCheckedFragment *main =
        nl_checked_call_body(entry, nl_checked_root(entry));
    const NLSemanticContext *world = nl_checked_context(main);
    CHECK(main &&
          nl_h_custody_entry_evidence(entry) == NL_ENTRY_EVIDENCE_WORLD &&
          nl_checked_proof_class(entry) != NL_CHECKED_PROOF_INVALID);
    size_t producer = 0, forward = 0, observer = 0, witness = 0;
    NLSymbolId original = 0;
    NLTypeId option = 0, scalar = 0;
    size_t made = 0, forwarded = 0, observed = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(main); ++i) {
        const NLCheckedNodeView *call = nl_checked_node_view(main, i);
        if (call->kind != NL_CHECKED_REGISTERED_CALL)
            continue;
        const NLCheckedFragment *body = nl_checked_call_body(main, i);
        const NLCheckedNodeView *actual =
            nl_checked_node_view(main, call->first_argument);
        CHECK(body && nl_checked_context(body) == world && actual &&
              root(body) &&
              same_result(root(body)->results[0], call->results[0]));
        const NLSymbolId formal = nl_h_custody_exact_formals(main, i);
        NLSemanticBindingView bound;
        CHECK(formal && nl_semantic_binding_view(world, formal, &bound) &&
              bound.type == actual->type &&
              bound.value == actual->results[0].value);
        if (named(main, call, "make")) {
            const NLCheckedNodeView *incoming =
                nl_checked_node_view(main, actual->next_argument);
            NLSemanticTypeView type;
            CHECK(incoming && plain_unknown(main, call->results[0]) &&
                  nl_semantic_type_view(world, call->type, &type) &&
                  type.kind == NL_TYPE_SUM && type.variant_count == 2 &&
                  type.is_copy && type.is_discardable &&
                  (!option ||
                   (option == call->type && scalar == incoming->type)));
            option = call->type;
            scalar = incoming->type;
            const NLCheckedNodeId id = find(body, NL_CHECKED_IF);
            CHECK(constructor(nl_checked_if_arm(body, id, 0), 2, option, scalar,
                              first + made, &producer) &&
                  constructor(nl_checked_if_arm(body, id, 1), 1, option, scalar,
                              0, &producer));
            ++made;
        } else if (named(main, call, "forward")) {
            CHECK(actual->type == option && call->type == option &&
                  bound.value != call->results[0].value &&
                  plain_unknown(main, call->results[0]));
            if (!forwarded) {
                CHECK(actual->value_use == NL_VALUE_COPIED && actual->symbol);
                original = actual->symbol;
            }
            forward = call->function;
            ++forwarded;
        } else {
            CHECK(named(main, call, "observe") && actual->type == option &&
                  actual->value_use == NL_VALUE_COPIED &&
                  inspect_match(body, option, scalar, &witness));
            if (observed == 2)
                CHECK(actual->symbol == original);
            observer = call->function;
            ++observed;
        }
    }
    CHECK(made == 2 && forwarded == 2 && observed == 3 && original);
    printf("%zu %zu %zu %zu\n", producer, forward, observer, witness);
    return true;
}

int main(int argc, char **argv)
{
    TestNode fixture = {0};
    size_t value = 0;
    if (argc != 3 || sscanf(argv[2], "%zu", &value) != 1)
        return 2;
    const bool ok =
        node_checked_load(argv[1], &fixture) && observe(&fixture, value);
    node_checked_destroy(&fixture);
    return ok ? 0 : 1;
}
