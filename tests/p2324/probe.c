#include "../../src/h_origin_internal.h"
#include "../../src/semantic_internal.h"
#include "../support/node_checked.h"

#include <stdio.h>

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
    bool ok =
        node_checked_load(argv[2], &test) &&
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
