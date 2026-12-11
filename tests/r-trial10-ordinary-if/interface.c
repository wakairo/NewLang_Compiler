#include "newlang/checked.h"
#include "newlang/if_field.h"
#include "newlang/parser.h"
#include "newlang/source.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    NLSource *source;
    NLSyntaxTree *tree;
} Unit;

static NLParseStatus parse(Unit *unit, bool declaration)
{
    NLParser *parser = NULL;
    NLParseDiagnostic diagnostic = {0};
    NLParseStatus status = nl_parser_create(unit->source, &parser);
    if (status == NL_PARSE_OK) {
        if (declaration) {
            status = nl_parser_parse_function_unit(parser, &unit->tree, &diagnostic);
        } else {
            status = nl_parser_parse_expression_fragment(parser, &unit->tree, &diagnostic);
        }
        nl_parser_destroy(parser);
    }
    return status;
}

static NLParseStatus parse_file(const char *path, Unit *unit)
{
    if (nl_source_load(path, &unit->source) != NL_SOURCE_OK) {
        return NL_PARSE_INTERNAL_ERROR;
    }
    return parse(unit, true);
}

static void destroy(Unit *unit)
{
    if (unit->tree != NULL) {
        nl_syntax_tree_destroy(unit->tree);
    }
    nl_source_destroy(unit->source);
}

static NLCheckStatus register_unit(NLSemanticContext *context, const Unit *unit)
{
    const NLSyntaxTree *trees[] = {unit->tree};
    NLFunctionUnitDiagnostic diagnostic = {0};
    return nl_semantic_register_function_unit(context, trees, 1, &diagnostic);
}

static NLCheckStatus issue_entry(NLSemanticContext *context, const Unit *entry,
                                 NLCheckedFragment **artifact)
{
    NLCheckDiagnostic diagnostic = {0};
    return nl_semantic_check_expression(context, entry->tree, artifact, &diagnostic);
}

static const NLCheckedFragment *entry_body(const NLCheckedFragment *artifact)
{
    return nl_checked_call_body(artifact, nl_checked_root(artifact));
}

static NLCheckedNodeId unique_if(const NLCheckedFragment *body)
{
    NLCheckedNodeId found = 0;
    for (NLCheckedNodeId n = 1; n <= nl_checked_node_count(body); ++n) {
        const NLCheckedNodeView *view = nl_checked_node_view(body, n);
        if (view != NULL && view->kind == NL_CHECKED_IF) {
            if (found != 0) {
                return 0;
            }
            found = n;
        }
    }
    return found;
}

static bool rejected_view(NLCheckStatus status)
{
    return status == NL_CHECK_SEMANTIC_ERROR || status == NL_CHECK_INTERNAL_ERROR;
}

static int validate_copied_views(const Unit *unit, const Unit *entry)
{
    NLSemanticContext *context[2] = {NULL, NULL};
    NLCheckedFragment *artifact[2] = {NULL, NULL};
    const NLCheckedFragment *body[2] = {NULL, NULL};
    NLCheckedNodeId conditional[2] = {0, 0};
    NLIfFieldView observation[2] = {0};
    int result = 1;
    for (size_t i = 0; i < 2; ++i) {
        if (nl_semantic_create(&context[i]) != NL_CHECK_OK ||
            register_unit(context[i], unit) != NL_CHECK_OK ||
            issue_entry(context[i], entry, &artifact[i]) != NL_CHECK_OK ||
            artifact[i] == NULL) {
            goto cleanup;
        }
        body[i] = entry_body(artifact[i]);
        if (body[i] == NULL) {
            goto cleanup;
        }
        conditional[i] = unique_if(body[i]);
        if (conditional[i] == 0 ||
            !nl_checked_if_field_view(body[i], conditional[i], &observation[i])) {
            puts("NO_PUBLIC_IF_FIELD_VIEW");
            result = 4;
            goto cleanup;
        }
        if (nl_checked_if_field_validate(body[i], conditional[i], &observation[i]) != NL_CHECK_OK) {
            goto cleanup;
        }
    }
    NLIfFieldView wrong_field = observation[0];
    wrong_field.index = wrong_field.index == 0 ? 1 : 0;
    const NLCheckStatus field =
        nl_checked_if_field_validate(body[0], conditional[0], &wrong_field);
    const NLCheckStatus foreign =
        nl_checked_if_field_validate(body[0], conditional[0], &observation[1]);
    printf("PUBLIC_REFUSAL field=%d foreign=%d\n", (int)field, (int)foreign);
    if (rejected_view(field) && rejected_view(foreign) &&
        nl_checked_if_field_validate(body[0], conditional[0], &observation[0]) == NL_CHECK_OK &&
        nl_checked_if_field_validate(body[1], conditional[1], &observation[1]) == NL_CHECK_OK) {
        puts("PUBLIC_IF_GOOD_INVALID_GOOD");
        result = 0;
    }
cleanup:
    for (size_t i = 0; i < 2; ++i) {
        if (artifact[i] != NULL) {
            nl_checked_destroy(artifact[i]);
        }
        if (context[i] != NULL) {
            nl_semantic_destroy(context[i]);
        }
    }
    return result;
}

static int validate_registration_retry(const Unit *bad, const Unit *good, const Unit *entry)
{
    NLSemanticContext *context = NULL;
    NLCheckedFragment *artifact = NULL;
    int result = 1;
    if (nl_semantic_create(&context) != NL_CHECK_OK) {
        return result;
    }
    const NLCheckStatus rejected = register_unit(context, bad);
    const NLCheckStatus leaked = issue_entry(context, entry, &artifact);
    printf("PUBLIC_ROLLBACK registration=%d unregistered_entry=%d\n", (int)rejected, (int)leaked);
    if (rejected == NL_CHECK_SEMANTIC_ERROR && leaked == NL_CHECK_SEMANTIC_ERROR &&
        artifact == NULL && register_unit(context, good) == NL_CHECK_OK &&
        issue_entry(context, entry, &artifact) == NL_CHECK_OK &&
        artifact != NULL && entry_body(artifact) != NULL) {
        puts("PUBLIC_ROLLBACK_AND_SAME_WORLD_REISSUE");
        result = 0;
    }
    if (artifact != NULL) {
        nl_checked_destroy(artifact);
    }
    nl_semantic_destroy(context);
    return result;
}

int main(int argc, char **argv)
{
    Unit first = {0}, second = {0}, entry = {0};
    int result = 1;
    if (argc == 3 && strcmp(argv[1], "--parse") == 0) {
        const NLParseStatus parsed = parse_file(argv[2], &first);
        if (parsed == NL_PARSE_OK) {
            puts("SOURCE_OK");
            result = 0;
        } else if (parsed == NL_PARSE_SYNTAX_ERROR || parsed == NL_PARSE_SYNTAX_UNSUPPORTED) {
            puts("SOURCE_REJECT");
            result = 3;
        }
        destroy(&first);
        return result;
    }
    if ((argc != 3 && argc != 4) ||
        nl_source_create("main()", 6, "r10-entry", &entry.source) != NL_SOURCE_OK ||
        parse(&entry, false) != NL_PARSE_OK || parse_file(argv[2], &first) != NL_PARSE_OK) {
        goto cleanup;
    }
    if (argc == 3 && strcmp(argv[1], "--T10-E01-PUBLIC") == 0) {
        result = validate_copied_views(&first, &entry);
    } else if (argc == 4 && strcmp(argv[1], "--T10-E03-PUBLIC") == 0 &&
               parse_file(argv[3], &second) == NL_PARSE_OK) {
        result = validate_registration_retry(&first, &second, &entry);
    }
cleanup:
    destroy(&entry);
    destroy(&second);
    destroy(&first);
    return result;
}
