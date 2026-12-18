#include "../../src/h_origin_internal.h"
#include "../../src/semantic_internal.h"
#include "../support/node_checked.h"

#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint8_t tag;
    uint8_t payload;
} ByteOption;

typedef struct {
    uint8_t tag;
    size_t payload;
} Detail;

typedef struct {
    uint8_t tag;
    union {
        size_t fresh, cached;
        Detail detail;
        ByteOption option;
    } data;
} Reading;

static bool named(const NLCheckedFragment *f, const NLCheckedNodeView *node,
                  const char *name)
{
    NLSourceView spelling;
    return nl_source_view(nl_checked_source(f), node->name, &spelling) &&
           spelling.length == strlen(name) &&
           memcmp(spelling.bytes, name, spelling.length) == 0;
}

static bool observe_arms(const NLCheckedFragment *body,
                         const NLSemanticContext *context,
                         NLSemanticValueView actual)
{
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
        const NLCheckedNodeView *match = nl_checked_node_view(body, id);
        if (match->kind != NL_CHECKED_MATCH)
            continue;
        NLSemanticTypeView type;
        CHECK(nl_semantic_type_view(context, actual.type, &type) &&
              type.kind == NL_TYPE_SUM && type.layout_known && type.is_copy &&
              type.is_discardable && type.size == sizeof(Reading) &&
              type.alignment == _Alignof(Reading));
        CHECK(type.variant_count == 5 && match->item_count == 5 &&
              match->normal_arms == 5 && !match->terminates);
        const NLCheckedNodeView *input =
            nl_checked_node_view(body, match->initializer);
        NLSemanticValueView copied;
        CHECK(
            input && input->type == actual.type && input->result_count == 1 &&
            input->value_use == NL_VALUE_COPIED &&
            nl_semantic_value_view(context, input->results[0].value, &copied) &&
            copied.variant == actual.variant &&
            (!actual.sum_payload || copied.sum_payload != actual.sum_payload));
        for (size_t i = 0; i < 5; ++i) {
            const NLCheckedFragment *arm = nl_checked_match_arm(body, id, i);
            const NLCheckedNodeView *edge =
                nl_checked_node_view(arm, nl_checked_root(arm));
            CHECK(arm && nl_checked_context(arm) != context && edge &&
                  edge->variant == i + 1 && !edge->terminates);
            if (!i) {
                CHECK(!edge->symbol);
                continue;
            }
            NLSemanticBindingView binding;
            CHECK(edge->symbol &&
                  nl_semantic_binding_view(nl_checked_context(arm),
                                           edge->symbol, &binding));
            if (i == 1 || i == 2)
                CHECK(binding.type ==
                      nl_semantic_core_type(context, NL_TYPE_USIZE));
            if (copied.variant == i + 1)
                CHECK(binding.value == copied.sum_payload);
        }
        return true;
    }
    CHECK(false);
}

static bool owned_transport(const TestNode *test)
{
    const NLCheckedFragment *main =
        nl_checked_call_body(test->entry, nl_checked_root(test->entry));
    const NLSemanticContext *world = nl_checked_context(main);
    CHECK(main && world &&
          nl_h_custody_entry_evidence(test->entry) == NL_ENTRY_EVIDENCE_WORLD &&
          nl_checked_proof_class(test->entry) != NL_CHECKED_PROOF_INVALID);
    NLSymbolId original = 0;
    size_t forwarded = 0, observed = 0, selected = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(main); ++id) {
        const NLCheckedNodeView *call = nl_checked_node_view(main, id);
        if (call->kind != NL_CHECKED_REGISTERED_CALL)
            continue;
        const NLCheckedFragment *body = nl_checked_call_body(main, id);
        const NLCheckedNodeView *arg =
            nl_checked_node_view(main, call->first_argument);
        const NLSymbolId formal = nl_h_custody_exact_formals(main, id);
        NLSemanticBindingView bound;
        NLSemanticValueView actual;
        CHECK(body && world == nl_checked_context(body) && arg && formal &&
              nl_semantic_binding_view(world, formal, &bound) &&
              bound.value == arg->results[0].value && bound.type == arg->type &&
              nl_semantic_value_view(world, bound.value, &actual));
        if (named(main, call, "select")) {
            const NLCheckedNodeView *second =
                nl_checked_node_view(main, arg->next_argument);
            CHECK(second &&
                  arg->type == nl_semantic_core_type(world, NL_TYPE_BOOL) &&
                  second->type == nl_semantic_core_type(world, NL_TYPE_USIZE) &&
                  nl_semantic_binding_view(world, formal + 1, &bound) &&
                  bound.value == second->results[0].value &&
                  bound.type == second->type);
            ++selected;
        } else if (named(main, call, "forward")) {
            CHECK(call->result_count == 1 && call->type == arg->type &&
                  call->results[0].value != arg->results[0].value);
            if (forwarded++ == 0) {
                CHECK(arg->value_use == NL_VALUE_COPIED && arg->symbol);
                original = arg->symbol;
            }
        } else if (named(main, call, "observe")) {
            CHECK(observe_arms(body, world, actual));
            if (observed++ == 1)
                CHECK(arg->symbol == original);
        }
    }
    CHECK(selected == 2 && forwarded == 2 && observed == 7 && original);
    return true;
}

static bool layout_rollback(const char *path)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *unit = NULL;
    NLSemanticContext *context = NULL;
    CHECK(nl_source_load(path, &source) == NL_SOURCE_OK &&
          nl_parser_create(source, &parser) == NL_PARSE_OK &&
          nl_parser_parse_function_unit(parser, &unit, NULL) == NL_PARSE_OK &&
          nl_semantic_create(&context) == NL_CHECK_OK);
    const NLSyntaxTree *inputs[] = {unit};
    const NLTypeId usize = nl_semantic_core_type(context, NL_TYPE_USIZE);
    CHECK(nl_semantic_set_layout(context, usize, sizeof(size_t) + 1,
                                 _Alignof(size_t)) == NL_CHECK_OK);
    const NLTypeEntry *types = context->types;
    const NLFunctionEntry *functions = context->functions;
    NLSemanticSnapshot before = {0}, after = {0};
    NLFunctionUnitDiagnostic diagnostic = {0};
    CHECK(nl_semantic_snapshot(context, &before) &&
          nl_semantic_register_function_unit(context, inputs, 1, &diagnostic) ==
              NL_CHECK_SEMANTIC_UNSUPPORTED &&
          strcmp(diagnostic.diagnostic.diagnostic.code,
                 "SUM-PAYLOAD-PROFILE") == 0 &&
          nl_semantic_snapshot(context, &after) &&
          before.types == after.types && before.functions == after.functions &&
          before.values == after.values && before.places == after.places &&
          context->types == types && context->functions == functions);
    nl_semantic_destroy(context);
    NLSemanticContext *native = NULL;
    const bool native_completed = nl_semantic_create(&native) == NL_CHECK_OK &&
                                  nl_semantic_register_function_unit(
                                      native, inputs, 1, NULL) == NL_CHECK_OK;
    nl_semantic_destroy(native);
    nl_syntax_tree_destroy(unit);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return native_completed;
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return 2;
    if (strcmp(argv[1], "layout") == 0)
        return layout_rollback(argv[2]) ? 0 : 1;
    TestNode test = {0};
    bool ok = node_checked_load(argv[2], &test);
    if (ok && strcmp(argv[1], "transport") == 0)
        ok = owned_transport(&test);
    ok = ok &&
         nl_h_custody_entry_evidence(test.entry) == NL_ENTRY_EVIDENCE_WORLD;
    if (ok) {
        for (int a = 3; a < argc; ++a) {
            size_t id = 1;
            while (id <= test.context->function_count &&
                   strcmp(test.context->functions[id - 1].name, argv[a]) != 0)
                ++id;
            if (id > test.context->function_count) {
                ok = false;
                break;
            }
            printf("%zu\n", id);
        }
    }
    node_checked_destroy(&test);
    return ok ? 0 : 1;
}
