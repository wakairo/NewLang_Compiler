#include "../support/node_checked.h"

static bool inspect_actual(const NLSemanticContext *c,
                           const NLCheckedNodeView *actual, size_t bindings,
                           size_t index)
{
    NLSemanticTypeView type;
    CHECK(actual && nl_semantic_type_view(c, actual->type, &type));
    const bool boolean = type.kind == NL_TYPE_BOOL;
    if (!boolean && type.field_count == 0)
        return true;
    CHECK(
        type.is_copy &&
        (boolean || (type.kind == NL_TYPE_NOMINAL && type.field_count == 2)) &&
        actual->parameter_type == actual->type && actual->result_count == 1 &&
        actual->results[0].type == actual->type);
    const NLValueId id = actual->results[0].value;
    NLSemanticValueView package;
    CHECK(nl_semantic_value_view(c, id, &package) &&
          package.field_count == type.field_count &&
          package.type == actual->type && !package.domain);
    NLSemanticBindingView formal = {0};
    for (NLSymbolId s = 1; s <= bindings; ++s) {
        NLSemanticBindingView binding;
        CHECK(nl_semantic_binding_view(c, s, &binding));
        if (binding.value == id) {
            CHECK(!formal.place && binding.type == actual->type &&
                  binding.availability == NL_CONSUMED);
            formal = binding;
        }
    }
    NLSemanticPlaceView place;
    CHECK(nl_semantic_place_view(c, formal.place, &place) && !place.live &&
          place.independent_root && (boolean || place.implicit_local) &&
          place.type == actual->type);
    NLSemanticValueView original = {0};
    if (actual->kind == NL_CHECKED_IDENTIFIER) {
        NLSemanticBindingView from;
        CHECK(actual->value_use == NL_VALUE_COPIED &&
              nl_semantic_binding_view(c, actual->symbol, &from) &&
              from.value != id && from.place != formal.place &&
              from.type == actual->type &&
              nl_semantic_value_view(c, from.value, &original) &&
              original.field_count == package.field_count);
    } else if (!boolean) {
        CHECK(actual->kind == NL_CHECKED_AGGREGATE);
    }
    if (boolean) {
        CHECK(package.scalar_known && package.scalar_value <= 1);
        if (original.type)
            CHECK(original.scalar_known &&
                  original.scalar_value == package.scalar_value);
        printf("bool[%zu] %zu\n", index, package.scalar_value);
        return true;
    }
    printf("actual[%zu]", index);
    for (size_t i = 0; i < package.field_count; ++i) {
        NLSemanticValueView value;
        NLAggregateField field;
        CHECK(nl_semantic_aggregate_field_view(c, formal.type, i, &field) &&
              nl_semantic_value_view(c, package.fields[i], &value) &&
              value.type == field.type && value.scalar_known);
        if (original.field_count) {
            NLSemanticValueView old;
            CHECK(original.fields[i] != package.fields[i] &&
                  nl_semantic_value_view(c, original.fields[i], &old) &&
                  old.type == value.type && old.scalar_known &&
                  old.scalar_value == value.scalar_value);
        }
        printf(" %zu", value.scalar_value);
    }
    puts("");
    return true;
}

static bool invocations(const NLCheckedFragment *parent, size_t bindings)
{
    const NLSemanticContext *c = nl_checked_context(parent);
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(parent); ++id) {
        const NLCheckedFragment *body = nl_checked_call_body(parent, id);
        if (!body)
            continue;
        const NLCheckedNodeView *call = nl_checked_node_view(parent, id);
        const NLCheckedNodeView *block =
            nl_checked_node_view(body, nl_checked_root(body));
        CHECK(call && call->body_backed && block &&
              nl_checked_context(body) == c);
        NLCheckedNodeId arg = call->first_argument;
        for (size_t i = 0; i < call->argument_count; ++i) {
            const NLCheckedNodeView *actual = nl_checked_node_view(parent, arg);
            CHECK(inspect_actual(c, actual, bindings, i));
            arg = actual->next_argument;
        }
        CHECK(arg == 0 && invocations(body, bindings));
        if (call->result_count) {
            const NLCheckedResult result =
                block->terminates ? block->returned : block->results[0];
            NLSemanticValueView value;
            CHECK(result.value == call->results[0].value &&
                  result.type == call->type &&
                  nl_semantic_value_view(c, result.value, &value) &&
                  value.scalar_known);
            printf("result %zu\n", value.scalar_value);
        }
    }
    return true;
}

int main(int argc, char **argv)
{
    TestNode n = {0};
    NLSemanticSnapshot s;
    const bool ok =
        argc == 2 && node_checked_load(argv[1], &n) &&
        nl_checked_proof_class(n.entry) == NL_CHECKED_MACHINE_PROVED &&
        nl_semantic_snapshot(n.context, &s) && invocations(n.entry, s.bindings);
    node_checked_destroy(&n);
    return ok ? 0 : 1;
}
