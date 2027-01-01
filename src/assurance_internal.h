#ifndef NEWLANG_ASSURANCE_INTERNAL_H
#define NEWLANG_ASSURANCE_INTERNAL_H

/* ---- What an accepted source has checked, for a record of it (#2677) ----
 *
 * Writes one JSON object in each line: every declaration with the tokens that
 * it is read from, and every operation that CHECK has to prove something of,
 * or that it leaves to somebody else. It reads only the syntax of a source
 * that was checked before, and decides nothing. Whoever compares two records
 * goes by the tokens, and never by the place of an operation. */

typedef struct {
    NLSyntaxKind kind;
    const char *guarantee;
} AssuredKind;

static const char *assured_call(const NLSource *source, NLSourceSpan name)
{
    static const char *const ends[] = {
        "destroy",    "deallocate",      "release_heap",
        "erase_slot", "finalize_domain", "release",
    };
    static const char *const numbers[] = {
        "u8", "u16", "u32", "u64", "usize", "uintptr", "m8",  "m16",
        "i8", "i16", "i32", "i64", "isize", "m32",     "m64",
    };
    if (nl_array4_word(source, name, "assert"))
        return "stop";
    for (size_t i = 0; i < sizeof(ends) / sizeof(*ends); ++i)
        if (nl_array4_word(source, name, ends[i]))
            return "release";
    for (size_t i = 0; i < sizeof(numbers) / sizeof(*numbers); ++i)
        if (nl_array4_word(source, name, numbers[i]))
            return "arithmetic";
    return "access";
}

/* What CHECK proves of this kind of node, or NULL if it has no duty. */
static const char *assured_node(const NLSource *source, const NLSyntaxView *v)
{
    static const AssuredKind kinds[] = {
        {NL_SYNTAX_LOAN, "access"},
        {NL_SYNTAX_LOCAL_READ_LOAN, "access"},
        {NL_SYNTAX_LOCAL_WRITE_LOAN, "access"},
        {NL_SYNTAX_ALLOCATED_REF, "access"},
        {NL_SYNTAX_ALLOCATED_TRY, "access"},
        {NL_SYNTAX_ALLOCATED_INTO_SLOT, "access"},
        {NL_SYNTAX_ALLOCATED_ERASE_SLOT, "release"},
        {NL_SYNTAX_USIZE_ADDITION, "arithmetic"},
        {NL_SYNTAX_USIZE_SUBTRACTION, "arithmetic"},
        {NL_SYNTAX_USIZE_MULTIPLICATION, "arithmetic"},
        {NL_SYNTAX_USIZE_DIVISION, "arithmetic"},
        {NL_SYNTAX_USIZE_REMAINDER, "arithmetic"},
        {NL_SYNTAX_SHIFT, "arithmetic"},
        {NL_SYNTAX_NEGATION, "arithmetic"},
        {NL_SYNTAX_LOOP, "stop"},
    };
    if (v->kind == NL_SYNTAX_EXPR_CALL)
        return assured_call(source, v->data.call.callee);
    for (size_t i = 0; i < sizeof(kinds) / sizeof(*kinds); ++i)
        if (v->kind == kinds[i].kind)
            return kinds[i].guarantee;
    return NULL;
}

static bool assured_text(FILE *out, const NLSource *source, NLSourceSpan span)
{
    NLSourceView text;
    if (!nl_source_view(source, span, &text))
        return false;
    /* A token has no quote, backslash or control character. */
    for (size_t i = 0; i < text.length; ++i)
        if (text.bytes[i] < ' ' || text.bytes[i] == '"' ||
            text.bytes[i] == '\\')
            return false;
    return fprintf(out, "\"%.*s\"", (int)text.length,
                   (const char *)text.bytes) > 0;
}

static bool assured_place(FILE *out, const NLSource *source, size_t byte)
{
    size_t line, column;
    return nl_source_position(source, byte, &line, &column) &&
           fprintf(out, ",\"at\":\"%zu:%zu\",\"byte\":%zu", line, column,
                   byte) > 0;
}

static bool assured_names(FILE *out, const NLSource *source,
                          const NLSyntaxNode *parameters)
{
    const char *next = "";
    fputs(",\"parameters\":[", out);
    for (const NLSyntaxNode *p = parameters; p;
         p = nl_syntax_next_argument(p), next = ",") {
        fputs(next, out);
        if (!assured_text(out, source,
                          nl_syntax_node_view(p)->data.parameter.name))
            return false;
    }
    return fputs("]", out) >= 0;
}

static const char *assured_at(FILE *out, const char *next, NLSourceSpan name)
{
    if (name.end_byte <= name.start_byte)
        return next;
    fprintf(out, "%s%zu", next, name.start_byte);
    return ",";
}

typedef enum {
    ASSURED_LOCALS,
    ASSURED_FIELDS,
    ASSURED_USES
} AssuredNames;

/* Writes where the names of this sort in the function begin: where it brings a
 * local in, the labels of a pattern, or where it uses a local. The short form
 * of a label is a local too. A reader may take a name for a local only if all
 * tokens with that name are in the lists of locals or uses. */
static void assured_names_at(FILE *out, const NLSyntaxTree *unit,
                             const NLSyntaxView *function, AssuredNames sort)
{
    const NLSourceSpan within = function->span;
    const NLSyntaxNode *const parameters = function->data.function.parameters;
    const char *next = "";
    for (const NLSyntaxNode *p = sort == ASSURED_LOCALS ? parameters : NULL; p;
         p = nl_syntax_next_argument(p))
        next =
            assured_at(out, next, nl_syntax_node_view(p)->data.parameter.name);
    for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next) {
        const NLSyntaxView *const v = &n->view;
        if (v->span.start_byte < within.start_byte ||
            v->span.end_byte > within.end_byte)
            continue;
        if (sort == ASSURED_USES) {
            if (v->kind == NL_SYNTAX_EXPR_NAME)
                next = assured_at(out, next, v->data.name);
            else if (v->kind == NL_SYNTAX_FIELD_DESIGNATOR)
                next = assured_at(out, next, v->data.field_designator.base);
            continue;
        }
        /* The parser also makes a receiver of the type name of a pattern. */
        const NLSyntaxNode *receivers =
            v->kind == NL_SYNTAX_AGGREGATE_BINDING ? v->data.aggregate.fields
            : v->kind == NL_SYNTAX_MULTI_BINDING && sort == ASSURED_LOCALS
                ? v->data.multi_binding.receivers
                : NULL;
        for (; receivers; receivers = nl_syntax_next_argument(receivers)) {
            const NLSyntaxView *const r = nl_syntax_node_view(receivers);
            next = assured_at(out, next,
                              sort == ASSURED_FIELDS ? r->data.receiver.field
                                                     : r->data.receiver.name);
        }
        if (sort == ASSURED_LOCALS)
            next = assured_at(
                out, next,
                v->kind == NL_SYNTAX_BINDING          ? v->data.binding.name
                : v->kind == NL_SYNTAX_LOOP_PARAMETER ? v->data.name
                : v->kind == NL_SYNTAX_MATCH_ARM      ? v->data.arm.binding
                : v->kind == NL_SYNTAX_LOAN ||
                        v->kind == NL_SYNTAX_LOCAL_READ_LOAN ||
                        v->kind == NL_SYNTAX_LOCAL_WRITE_LOAN
                    ? v->data.loan.binding
                    : (NLSourceSpan){0});
    }
}

static bool assured_declaration(FILE *out, const NLSource *source,
                                const NLSyntaxTree *unit, const NLSyntaxView *v,
                                NLSourceSpan whole)
{
    const bool function = v->kind == NL_SYNTAX_FUNCTION;
    const bool sum = v->kind == NL_SYNTAX_SUM_DECLARATION;
    fprintf(out,
            "{\"declares\":\"%s\",\"name\":", function ? "function" : "type");
    if (!assured_text(out, source,
                      function ? v->data.function.name
                      : sum    ? v->data.sum_declaration.name
                               : v->data.avs_struct.name) ||
        !assured_place(out, source, whole.start_byte))
        return false;
    fprintf(out, ",\"end\":%zu", whole.end_byte);
    if (function) {
        fprintf(out, ",\"exported\":%s,\"foreign\":%s",
                v->data.function.exported ? "true" : "false",
                v->data.function.foreign ? "true" : "false");
        if (!assured_names(out, source, v->data.function.parameters))
            return false;
        fputs(",\"locals\":[", out);
        assured_names_at(out, unit, v, ASSURED_LOCALS);
        fputs("],\"fields\":[", out);
        assured_names_at(out, unit, v, ASSURED_FIELDS);
        fputs("],\"uses\":[", out);
        assured_names_at(out, unit, v, ASSURED_USES);
        fputs("]", out);
    } else if (!sum) {
        fprintf(out, ",\"foreign\":%s",
                v->data.avs_struct.foreign ? "true" : "false");
    }
    return fputs("}\n", out) >= 0;
}

static bool assured_operation(FILE *out, const NLSource *source,
                              const NLSyntaxNode *n, const char *guarantee)
{
    const NLSyntaxView *const v = &n->view;
    const NLSourceSpan name =
        v->kind == NL_SYNTAX_EXPR_CALL || v->kind == NL_SYNTAX_ALLOCATED_REF
            ? v->data.call.callee
        : !strcmp(guarantee, "arithmetic") ? v->data.equality.operator_span
                                           : (NLSourceSpan){0};
    const size_t at =
        name.end_byte > name.start_byte ? name.start_byte : v->span.start_byte;
    fputs("{\"operation\":", out);
    if (name.end_byte <= name.start_byte)
        fprintf(out, "\"%s\"",
                v->kind == NL_SYNTAX_LOOP                   ? "loop"
                : v->kind == NL_SYNTAX_ALLOCATED_TRY        ? "allocate"
                : v->kind == NL_SYNTAX_ALLOCATED_INTO_SLOT  ? "into_slot"
                : v->kind == NL_SYNTAX_ALLOCATED_ERASE_SLOT ? "erase_slot"
                                                            : "loan");
    else if (!assured_text(out, source, name))
        return false;
    fprintf(out, ",\"guarantee\":\"%s\",\"unchecked\":%s", guarantee,
            n->unchecked_read ? "true" : "false");
    return assured_place(out, source, at) && fputs("}\n", out) >= 0;
}

static bool assured_tokens(FILE *out, const NLSource *source)
{
    NLLexer lexer;
    NLToken token;
    NLLexResult got;
    if (!nl_lexer_init_source(&lexer, source))
        return false;
    fputs("{\"tokens\":[", out);
    for (const char *next = "";
         (got = nl_lexer_next(&lexer, &token)) == NL_LEX_TOKEN; next = ",") {
        fprintf(out, "%s[%zu,", next, token.span.start_byte);
        if (!assured_text(out, source, token.span))
            return false;
        fputs("]", out);
    }
    return got == NL_LEX_EOF && fputs("]}\n", out) >= 0;
}

/* False if it cannot tell everything. Then it did not write the last line. */
static bool assurance_render(FILE *out, const NLSource *source,
                             bool assume_contracts)
{
    NLParser *parser = NULL;
    NLSyntaxTree *unit = NULL;
    bool ok =
        nl_parser_create(source, &parser) == NL_PARSE_OK &&
        nl_parser_parse_function_unit(parser, &unit, NULL) == NL_PARSE_OK &&
        assured_tokens(out, source);
    const NLSyntaxNode *const first =
        ok ? nl_syntax_node_view(nl_syntax_tree_root(unit))
                 ->data.function_unit.declarations
           : NULL;
    for (const NLSyntaxNode *n = first; ok && n; n = nl_syntax_next_argument(n))
        ok = assured_declaration(out, source, unit, &n->view, n->view.span);
    for (const NLSyntaxNode *n = ok ? unit->nodes : NULL; ok && n;
         n = n->owned_next) {
        const char *const guarantee = assured_node(source, &n->view);
        ok = !guarantee || assured_operation(out, source, n, guarantee);
    }
    nl_syntax_tree_destroy(unit);
    nl_parser_destroy(parser);
    return ok &&
           fprintf(out, "{\"assured\":\"newlangc %s\",\"contracts\":\"%s\"}\n",
                   NEWLANG_VERSION, assume_contracts ? "assume" : "check") > 0;
}

#endif
