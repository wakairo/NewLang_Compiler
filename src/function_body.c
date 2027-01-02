#include "newlang/parser.h"
#include "semantic_internal.h"
#include "syntax_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

NLCheckStatus nl_body_retain(NLFunctionBody *body)
{
    if (body->owners == SIZE_MAX)
        return NL_CHECK_RESOURCE_LIMIT;
    ++body->owners;
    return NL_CHECK_OK;
}
void nl_body_release(NLFunctionBody *body)
{
    if (body == NULL || --body->owners != 0)
        return;
    for (size_t i = 0; i < body->count; ++i)
        free(body->parameter_names[i]);
    free(body->foreign);
    nl_syntax_tree_destroy(body->syntax);
    nl_source_destroy(body->source);
    free(body);
}
NLCheckStatus nl_body_create_span(const NLSource *source, NLSourceSpan span,
                                  const NLFunctionParameter *parameters,
                                  size_t count, NLFunctionBody **out)
{
    NLFunctionBody *body = malloc(sizeof(*body));
    if (body == NULL)
        return NL_CHECK_OUT_OF_MEMORY;
    *body =
        (NLFunctionBody){.owners = 1, .count = count, .start = span.start_byte};
    NLCheckStatus status = NL_CHECK_OK;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(parameters[i].name);
        body->parameter_names[i] = malloc(length + 1);
        if (body->parameter_names[i] == NULL) {
            status = NL_CHECK_OUT_OF_MEMORY;
            goto failure;
        }
        memcpy(body->parameter_names[i], parameters[i].name, length + 1);
    }
    NLSourceView bytes;
    if (!nl_source_view(source, span, &bytes)) {
        status = NL_CHECK_INTERNAL_ERROR;
        goto failure;
    }
    NLSourceStatus source_status = nl_source_create(
        bytes.bytes, bytes.length, nl_source_name(source), &body->source);
    if (source_status != NL_SOURCE_OK) {
        status = source_status == NL_SOURCE_OUT_OF_MEMORY
                     ? NL_CHECK_OUT_OF_MEMORY
                     : NL_CHECK_RESOURCE_LIMIT;
        goto failure;
    }
    NLParser *parser = NULL;
    NLParseStatus parse_status = nl_parser_create(body->source, &parser);
    if (parse_status == NL_PARSE_OK)
        parse_status =
            nl_parser_parse_source_fragment(parser, &body->syntax, NULL);
    nl_parser_destroy(parser);
    if (parse_status != NL_PARSE_OK) {
        status = parse_status == NL_PARSE_OUT_OF_MEMORY ? NL_CHECK_OUT_OF_MEMORY
                 : parse_status == NL_PARSE_RESOURCE_LIMIT
                     ? NL_CHECK_RESOURCE_LIMIT
                     : NL_CHECK_SEMANTIC_UNSUPPORTED;
        goto failure;
    }
    if (nl_syntax_node_view(nl_syntax_tree_root(body->syntax))->kind !=
        NL_SYNTAX_BLOCK) {
        status = NL_CHECK_SEMANTIC_UNSUPPORTED;
        goto failure;
    }
    *out = body;
    return NL_CHECK_OK;
failure:
    nl_body_release(body);
    return status;
}

NLCheckStatus nl_body_create_summary(const NLFunctionParameter *parameters,
                                     size_t count, NLFunctionBody **out)
{
    size_t size = sizeof("{c()}");
    for (size_t i = 0; i < count; ++i)
        size += strlen(parameters[i].name) + 1;
    char *const text = malloc(size);
    if (!text)
        return NL_CHECK_OUT_OF_MEMORY;
    strcpy(text, "{c(");
    for (size_t i = 0; i < count; ++i) {
        strcat(text, i ? "," : "");
        strcat(text, parameters[i].name);
    }
    strcat(text, ")}");
    const NLCheckStatus status =
        nl_body_create_told(text, parameters, count, out);
    free(text);
    return status;
}

NLCheckStatus nl_body_create_told(const char *text,
                                  const NLFunctionParameter *parameters,
                                  size_t count, NLFunctionBody **out)
{
    const size_t length = strlen(text);
    NLSource *source = NULL;
    const NLSourceStatus created =
        nl_source_create(text, length, "<summary>", &source);
    NLFunctionBody *body = NULL;
    NLCheckStatus status =
        created == NL_SOURCE_OK
            ? nl_body_create_span(source, (NLSourceSpan){0, length}, parameters,
                                  count, &body)
        : created == NL_SOURCE_OUT_OF_MEMORY ? NL_CHECK_OUT_OF_MEMORY
                                             : NL_CHECK_RESOURCE_LIMIT;
    nl_source_destroy(source);
    if (status != NL_CHECK_OK)
        return status;
    for (NLSyntaxNode *n = body->syntax->nodes; n; n = n->owned_next)
        if (n->view.kind == NL_SYNTAX_EXPR_CALL &&
            n->view.data.call.callee.end_byte -
                    n->view.data.call.callee.start_byte ==
                1) /* `c`, and not `len` or `assert` */
            n->view.kind = NL_SYNTAX_FOREIGN_CALL;
    *out = body;
    return NL_CHECK_OK;
}

NLCheckStatus nl_body_create_foreign(const char *name,
                                     const NLFunctionParameter *parameters,
                                     size_t count, NLFunctionBody **out)
{
    NLFunctionBody *body = NULL;
    const NLCheckStatus status =
        nl_body_create_summary(parameters, count, &body);
    if (status != NL_CHECK_OK)
        return status;
    body->foreign = malloc(strlen(name) + 1);
    if (!body->foreign) {
        nl_body_release(body);
        return NL_CHECK_OUT_OF_MEMORY;
    }
    strcpy(body->foreign, name);
    *out = body;
    return NL_CHECK_OK;
}

NLCheckStatus nl_body_create(const NLSyntaxTree *syntax,
                             const NLFunctionParameter *parameters,
                             size_t count, NLFunctionBody **out)
{
    const NLSource *source = nl_syntax_tree_source(syntax);
    return nl_body_create_span(source,
                               (NLSourceSpan){0, nl_source_length(source)},
                               parameters, count, out);
}

NLCheckStatus nl_sem_function_exit(const NLSemanticContext *c,
                                   size_t scope_floor, size_t place_floor)
{
    for (size_t i = 0; i < c->value_count; ++i) {
        const NLSemanticValueView v = c->values[i];
        if (v.carrier == NL_CARRIER_ENDED)
            continue;
        if (v.dependencies != NL_DEPENDENCY_FREE &&
            v.dependencies != NL_EXACT_VALUE_DEPENDENCIES)
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        if (v.dependencies == NL_EXACT_VALUE_DEPENDENCIES) {
            if (v.value_dependency_count == 0 ||
                v.value_dependency_count > NL_SEMANTIC_MAX_VALUE_DEPENDENCIES)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            for (size_t d = 0; d < v.value_dependency_count; ++d)
                if (v.value_dependencies[d].place > place_floor ||
                    !nl_fixed_live(c, v.value_dependencies[d].place) ||
                    c->places[v.value_dependencies[d].place - 1].current_fact !=
                        v.value_dependencies[d].fact)
                    return NL_CHECK_SEMANTIC_ERROR;
        }
        const NLSemanticTypeKind kind = c->types[v.type - 1].view.kind;
        if (kind != NL_TYPE_REF && kind != NL_TYPE_SPAN)
            continue;
        for (size_t j = 0; j < nl_sem_ref_count(v); ++j) {
            const NLReferenceFacts fact = nl_sem_ref_fact(v, j);
            if (fact.scope == 0 || fact.place == 0)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            if (fact.place > place_floor)
                return NL_CHECK_SEMANTIC_ERROR;
            NLScopeId scope = fact.scope;
            size_t remaining = c->scope_count;
            while (scope != 0 && remaining-- != 0) {
                if (scope > scope_floor)
                    return NL_CHECK_SEMANTIC_ERROR;
                scope = c->scopes[scope - 1].parent;
            }
            if (scope != 0)
                return NL_CHECK_INTERNAL_ERROR;
        }
    }
    return NL_CHECK_OK;
}
