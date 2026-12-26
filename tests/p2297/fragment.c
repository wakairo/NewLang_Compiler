#include "../../src/control.h"
#include "../../src/integer_guard_internal.h"
#include "../support/semantic_check.h"

#include <stdio.h>

static bool check_fragment(const char *path, bool succeeds, bool second)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *syntax = NULL;
    NLSemanticContext *context = NULL;
    NLCheckedFragment *artifact = NULL;
    CHECK(nl_source_load(path, &source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(source, &parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_source_fragment(parser, &syntax, NULL) ==
          NL_PARSE_OK);
    CHECK(nl_semantic_create(&context) == NL_CHECK_OK);

    NLSymbolId original;
    const NLTypeId usize = nl_semantic_core_type(context, NL_TYPE_USIZE);
    CHECK(nl_semantic_seed_scalar(context, "original",
                                  (NLScalarValue){usize, true, 42},
                                  &original) == NL_CHECK_OK);
    TestState before;
    CHECK(test_state(context, &before));
    NLCheckDiagnostic diagnostic = {0};
    const NLCheckStatus status = nl_semantic_check_source_fragment(
        context, syntax, &artifact, &diagnostic);
    if (succeeds) {
        CHECK(status == NL_CHECK_OK && artifact &&
              nl_checked_context(artifact) == context &&
              nl_checked_source(artifact) == source);
        const NLCheckedNodeId root = nl_checked_root(artifact);
        const NLCheckedNodeView *node = nl_checked_node_view(artifact, root);
        CHECK(node && node->kind == NL_CHECKED_LOOP && node->type == usize &&
              node->header_inductive &&
              node->continue_edges == (second ? 2 : 1) &&
              node->break_edges == (second ? 2 : 1) && !node->return_edges);
        NLScalarLoopView loop;
        CHECK(nl_control_scalar_loop(artifact, root, &loop) &&
              nl_loop_relations_replay(loop.body) == NL_CHECK_OK &&
              loop.count == (second ? 2 : 1));
        /* The parameter carries what it needs since #2437. */
        const NLSemanticContext *start = nl_checked_context(loop.body);
        NLSemanticBindingView parameter;
        NLSemanticValueView value;
        CHECK(nl_semantic_binding_view(start, loop.parameter + (second ? 1 : 0),
                                       &parameter) &&
              nl_semantic_value_view(start, parameter.value, &value) &&
              value.scalar_bounds.present &&
              (second ? value.scalar_bounds.lower == 2
                      : value.scalar_bounds.lower == 1 ||
                            value.scalar_bounds.excludes_zero));
        puts("fragment CHECK, the parameter keeps its bound");
    } else {
        CHECK(status == NL_CHECK_ANALYSIS_PRECISION_LIMIT && !artifact &&
              diagnostic.diagnostic.code &&
              !strcmp(diagnostic.diagnostic.code,
                      "USIZE-SUBTRACTION-PRECISION") &&
              test_unchanged(context, &before));
        puts("fragment CHECK refused with context and output owner preserved");
    }
    nl_checked_destroy(artifact);
    nl_semantic_destroy(context);
    nl_syntax_tree_destroy(syntax);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    const bool second = !strcmp(argv[1], "accept-second");
    const bool succeeds = second || !strcmp(argv[1], "accept");
    if (!succeeds && strcmp(argv[1], "reject"))
        return 2;
    return check_fragment(argv[2], succeeds, second) ? 0 : 1;
}
