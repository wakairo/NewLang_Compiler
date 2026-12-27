#include "../support/semantic_check.h"
#include "newlang/parser.h"
#include <stdio.h>
#include <string.h>

/* A missing context is an internal error that writes neither output. */
static bool internal_argument(void)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *call = NULL;
    CHECK(nl_source_create("main()", 6, "p1446", &source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(source, &parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_expression_fragment(parser, &call, NULL) ==
          NL_PARSE_OK);
    NLCheckedFragment *out = NULL;
    NLCheckDiagnostic d = {
        .diagnostic = {.code = "unchanged-internal-argument-sentinel"},
        .span = {1, 2}};
    NLCheckDiagnostic before;
    memcpy(&before, &d, sizeof(d));
    const NLCheckStatus status =
        nl_semantic_check_expression(NULL, call, &out, &d);
    printf("real invalid API argument status=%d artifact=%s\n", (int)status,
           out ? "present" : "NULL");
    CHECK(status == NL_CHECK_INTERNAL_ERROR && !out &&
          !memcmp(&before, &d, sizeof(d)));
    nl_syntax_tree_destroy(call);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return true;
}

int main(void)
{
    return internal_argument() ? 0 : 1;
}
