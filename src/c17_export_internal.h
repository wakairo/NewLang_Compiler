#ifndef NEWLANG_C17_EXPORT_INTERNAL_H
#define NEWLANG_C17_EXPORT_INTERNAL_H

#include "c17_copy_call_internal.h"
#include "export_internal.h"

#include <limits.h>

/* The files of a C library (section 31.1). `name` is their common leaf name. */
typedef struct {
    FILE *source, *header;
    const char *name;
} ExportLibrary;

/* The checked call that stands for every call of one function from C. The
 * artifact borrows the source, so all of these live until the emission. */
typedef struct {
    const NLSyntaxView *declaration;
    size_t function;
    NLSource *source;
    NLParser *parser;
    NLSyntaxTree *tree;
    NLCheckedFragment *entry;
} ExportCall;

static void export_calls_destroy(ExportCall *calls, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        nl_h_custody_release(calls[i].entry);
        nl_checked_destroy(calls[i].entry);
        nl_syntax_tree_destroy(calls[i].tree);
        nl_parser_destroy(calls[i].parser);
        nl_source_destroy(calls[i].source);
    }
    free(calls);
}

/* The argument names contain the function's number, so that one context can
 * hold the arguments of every call. */
static NLCheckStatus export_call_check(ExportCall *call, NLSemanticContext *c,
                                       NLCheckDiagnostic *diagnostic)
{
    const NLFunctionEntry *const function = &c->functions[call->function - 1];
    char names[NL_SEMANTIC_MAX_PARAMETERS][32];
    const char *arguments[NL_SEMANTIC_MAX_PARAMETERS];
    char *text = NULL;
    size_t length = 0;
    FILE *const stream = open_memstream(&text, &length);
    if (!stream)
        return NL_CHECK_OUT_OF_MEMORY;
    fprintf(stream, "%s(", function->name);
    for (size_t i = 0; i < function->count; ++i) {
        snprintf(names[i], sizeof(names[i]), "nl_c_%zu_%zu", call->function, i);
        arguments[i] = names[i];
        fprintf(stream, "%s%s", i ? ", " : "", names[i]);
    }
    fputc(')', stream);
    const bool written = !ferror(stream);
    const bool closed = fclose(stream) == 0;
    NLCheckStatus status = NL_CHECK_OUT_OF_MEMORY;
    NLParseDiagnostic unread = {0};
    if (written && closed && text &&
        nl_source_create(text, length, "<c-entry>", &call->source) ==
            NL_SOURCE_OK &&
        nl_parser_create(call->source, &call->parser) == NL_PARSE_OK &&
        nl_parser_parse_expression_fragment(call->parser, &call->tree,
                                            &unread) == NL_PARSE_OK) {
        status =
            nl_semantic_bind_external_arguments(c, call->function, arguments);
        if (status == NL_CHECK_OK)
            status = nl_semantic_check_expression(c, call->tree, &call->entry,
                                                  diagnostic);
    }
    free(text);
    return status;
}

static bool export_emit_value_type(FILE *stream, const NLSemanticContext *c,
                                   NLTypeId type)
{
    const NLSemanticTypeKind kind = c->types[type - 1].view.kind;
    const NLIntegerType *const integer = nl_integer_kind(kind);
    return fputs(integer                ? integer->c_type
                 : kind == NL_TYPE_BOOL ? "bool"
                 : kind == NL_TYPE_UNIT ? "void"
                                        : "uint8_t",
                 stream) >= 0;
}

static bool export_span_argument(const NLExportParameter *p)
{
    return p->form == NL_EXPORT_SPAN || p->form == NL_EXPORT_TEXT;
}

/* The header shows the names of the source. The definition numbers its
 * parameters, so that no name of the source can hide what it uses. */
static bool export_emit_signature(FILE *stream, const NLSemanticContext *c,
                                  const ExportCall *call,
                                  const NLExportParameter *forms, bool header)
{
    const NLFunctionEntry *const function = &c->functions[call->function - 1];
    if (!export_emit_value_type(stream, c, function->result) ||
        fprintf(stream, " %s(%s", function->name,
                function->count ? "" : "void") < 0)
        return false;
    for (size_t i = 0; i < function->count; ++i) {
        const NLExportParameter *const p = &forms[i];
        const bool pointer = p->form != NL_EXPORT_VALUE;
        const char *const name = function->body->parameter_names[i];
        if (fputs(i ? ", " : "", stream) < 0 ||
            (pointer && !p->writable && fputs("const ", stream) < 0) ||
            !(p->form == NL_EXPORT_TEXT
                  ? fputs("char", stream) >= 0
                  : export_emit_value_type(stream, c, p->value)) ||
            fputs(pointer ? " *" : " ", stream) < 0 ||
            (header ? fputs(name, stream) < 0
                    : fprintf(stream, "nl_a%zu", i) < 0))
            return false;
        if (nl_export_counted(p) &&
            (header ? fprintf(stream, ", size_t %s_len", name)
                    : fprintf(stream, ", size_t nl_n%zu", i)) < 0)
            return false;
    }
    return fputc(')', stream) != EOF;
}

static bool export_must_differ(const NLExportParameter *a,
                               const NLExportParameter *b)
{
    const bool ranges =
        (export_span_argument(a) || a->form == NL_EXPORT_REFERENCE) &&
        (export_span_argument(b) || b->form == NL_EXPORT_REFERENCE);
    return ranges && (a->writable || b->writable) &&
           !(export_span_argument(a) && export_span_argument(b) &&
             a->value == b->value);
}

/* The parameter as the source writes it. */
static bool export_emit_parameter(FILE *stream, const NLSemanticContext *c,
                                  const NLExportParameter *p, const char *name,
                                  NLTypeId type)
{
    const char *const value = c->types[p->value - 1].name;
    const char *const access = p->writable ? "write" : "read";
    const NLSemanticTypeView t = c->types[type - 1].view;
    if (fprintf(stream, "%s%s%s: ", p->nonnull ? "nonnull " : "",
                p->form == NL_EXPORT_TEXT ? "cstr " : "", name) < 0)
        return false;
    if (p->form == NL_EXPORT_VALUE)
        return fputs(value, stream) >= 0;
    if (p->form == NL_EXPORT_OPTIONAL_VALUE)
        return fprintf(stream, "Option<%s>", value) >= 0;
    if (p->form == NL_EXPORT_REFERENCE)
        return (nl_fixed_array_type(c, t.target)
                    ? fprintf(stream, "ref<%s,Array<%s,%zu>>", access, value,
                              p->count)
                    : fprintf(stream, "ref<%s,%s>", access, value)) >= 0;
    return fprintf(stream, p->nonnull ? "span<%s,%s>" : "Option<span<%s,%s>>",
                   access, value) >= 0;
}

/* What the caller has to know, beside the declaration. */
static bool export_emit_contract(FILE *stream, const NLSemanticContext *c,
                                 const ExportCall *call,
                                 const NLExportParameter *forms)
{
    const NLFunctionEntry *const function = &c->functions[call->function - 1];
    char *const *const names = function->body->parameter_names;
    if (fprintf(stream, "\n/* %s\n", function->name) < 0)
        return false;
    for (size_t i = 0; i < function->count; ++i) {
        const NLExportParameter *const p = &forms[i];
        if (fputs(" *   ", stream) < 0 ||
            !export_emit_parameter(stream, c, p, names[i],
                                   function->parameters[i]) ||
            fputc('\n', stream) == EOF)
            return false;
        if (p->form == NL_EXPORT_VALUE)
            continue;
        if (fputs(" *     ", stream) < 0 ||
            (p->form == NL_EXPORT_TEXT
                 ? fputs("the text before the first zero", stream)
             : p->form == NL_EXPORT_SPAN
                 ? fprintf(stream, "%s_len elements", names[i])
             : p->form == NL_EXPORT_OPTIONAL_VALUE
                 ? fputs("one value, read before the function begins", stream)
                 : fprintf(stream, "%zu element%s", p->count,
                           p->count == 1 ? "" : "s")) < 0 ||
            (p->writable &&
             fputs(", written, and initialized before the call", stream) < 0) ||
            fprintf(stream, "; %s\n",
                    p->nonnull ? "NULL stops the program"
                    : p->form == NL_EXPORT_SPAN
                        ? "NULL is None, whatever the length"
                        : "NULL is None") < 0)
            return false;
    }
    for (size_t i = 0; i < function->count; ++i)
        for (size_t j = i + 1; j < function->count; ++j)
            if (export_must_differ(&forms[i], &forms[j]) &&
                fprintf(stream,
                        " *   an overlap of %s and %s stops the program\n",
                        names[i], names[j]) < 0)
                return false;
    return fputs(" */\n", stream) >= 0;
}

static bool export_emit_header(FILE *stream, const NLSemanticContext *c,
                               const ExportCall *calls, size_t count,
                               const NLExportParameter *const *forms,
                               const char *name)
{
    char guard[NAME_MAX + 1] = {0};
    for (size_t i = 0; name[i] && i < NAME_MAX; ++i)
        guard[i] = name[i] == '-' || name[i] == '.' ? '_' : name[i];
    if (fprintf(stream,
                "#ifndef NEWLANG_EXPORT_%s\n#define NEWLANG_EXPORT_%s\n\n"
                "#include <stdbool.h>\n"
                "#include <stddef.h>\n"
                "#include <stdint.h>\n\n",
                guard, guard) < 0 ||
        fputs(
            "/* A length counts elements, not bytes.\n"
            " *\n"
            " * Each call checks the following, prints a diagnostic and stops "
            "the program\n"
            " * before the function begins, also with --contracts=assume:\n"
            " *   1. a pointer is not NULL where NULL stops the program;\n"
            " *   2. no range is larger than PTRDIFF_MAX bytes;\n"
            " *   3. no range passes the last address;\n"
            " *   4. ranges do not overlap where an overlap stops the "
            "program;\n"
            " *   5. a range that is not empty begins at an address that suits "
            "its type.\n"
            " *\n"
            " * The caller promises the following, which no call can check:\n"
            " *   - every range is alive and initialized to its whole length, "
            "also where\n"
            " *     the function only writes it, and is then writable; each "
            "bool "
            "in it is\n"
            " *     0 or 1;\n"
            " *   - a const char * has a terminating zero;\n"
            " *   - during the call no other thread or signal handler frees or "
            "writes a\n"
            " *     range, or reads one that the function writes;\n"
            " *   - two different addresses do not name the same memory;\n"
            " *   - the call goes through these declarations, and no cast "
            "hides a warning\n"
            " *     about the type of a pointer. A cast from a pointer to a "
            "character type\n"
            " *     to one to uint8_t or int8_t is fine.\n"
            " *   - no longjmp, cancellation of a thread or signal handler "
            "ends the call\n"
            " *     before it returns; the end of the whole program is fine.\n"
            " * The behavior of a call that breaks a promise is undefined, "
            "unless a check stops\n"
            " * the call.\n"
            " *\n"
            " * No other function of the program, its libraries or its target "
            "environment\n"
            " * may have the name of one of these. */\n",
            stream) < 0)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (!export_emit_contract(stream, c, &calls[i], forms[i]) ||
            !export_emit_signature(stream, c, &calls[i], forms[i], true) ||
            fputs(";\n", stream) < 0)
            return false;
    return fputs("\n#endif\n", stream) >= 0;
}

/* Every comparison is of integers. No sum or product can wrap. */
static bool export_emit_checks(FILE *stream, bool range, bool apart, bool text)
{
    return (!range ||
            fputs("#include <stdio.h>\n"
                  "#include <stdlib.h>\n\n"
                  "static _Noreturn void nl_refuse(const char *function, "
                  "const char *argument,\n"
                  "                                const char *reason)\n"
                  "{\n"
                  "    fprintf(stderr, \"NewLang: %s: %s: %s\\n\", function, "
                  "argument, reason);\n"
                  "    abort();\n"
                  "}\n"
                  "static inline uintptr_t nl_range_end(const char *function, "
                  "const char *argument,\n"
                  "                                     const void *start, "
                  "size_t count, size_t size,\n"
                  "                                     size_t alignment)\n"
                  "{\n"
                  "    const uintptr_t first = (uintptr_t)start;\n"
                  "    if (count > PTRDIFF_MAX / size)\n"
                  "        nl_refuse(function, argument, \"2: the range is "
                  "larger than PTRDIFF_MAX bytes\");\n"
                  "    if (count * size > UINTPTR_MAX - first)\n"
                  "        nl_refuse(function, argument, \"3: the range passes "
                  "the last address\");\n"
                  "    if (count && first % alignment)\n"
                  "        nl_refuse(function, argument, \"5: the address does "
                  "not suit the type\");\n"
                  "    return first + count * size;\n"
                  "}\n",
                  stream) >= 0) &&
           (!apart ||
            fputs("static inline void nl_apart(const char *function, const "
                  "char *arguments,\n"
                  "                            const void *a, uintptr_t a_end, "
                  "const void *b,\n"
                  "                            uintptr_t b_end)\n"
                  "{\n"
                  "    const uintptr_t a_start = (uintptr_t)a, b_start = "
                  "(uintptr_t)b;\n"
                  "    if (a_start < b_end && b_start < a_end && a_start < "
                  "a_end && b_start < b_end)\n"
                  "        nl_refuse(function, arguments, \"4: the ranges "
                  "overlap\");\n"
                  "}\n",
                  stream) >= 0) &&
           (!text ||
            fputs("static inline size_t nl_text_length(const char *text)\n"
                  "{\n"
                  "    size_t length = 0;\n"
                  "    while (text[length])\n"
                  "        ++length;\n"
                  "    return length;\n"
                  "}\n",
                  stream) >= 0);
}

static bool export_emit_span(FILE *stream, const NLExportParameter *p, size_t i)
{
    return fputc('(', stream) != EOF &&
           copy_call_emit_span_type(stream, p->value,
                                    p->writable ? NL_ACCESS_WRITE
                                                : NL_ACCESS_READ) &&
           fprintf(stream, "){%snl_a%zu, nl_n%zu}",
                   p->form == NL_EXPORT_TEXT ? "(const uint8_t *)" : "", i,
                   i) >= 0;
}

static bool export_emit_definition(FILE *stream, const NLSemanticContext *c,
                                   const ExportCall *call,
                                   const NLExportParameter *forms)
{
    const NLFunctionEntry *const function = &c->functions[call->function - 1];
    char *const *const names = function->body->parameter_names;
    if (fputc('\n', stream) == EOF ||
        !export_emit_signature(stream, c, call, forms, false) ||
        fputs("\n{\n", stream) < 0)
        return false;
    for (size_t i = 0; i < function->count; ++i)
        if (forms[i].nonnull &&
            fprintf(stream,
                    "    if (!nl_a%zu)\n"
                    "        nl_refuse(\"%s\", \"%s\", \"1: the pointer is "
                    "NULL\");\n",
                    i, function->name, names[i]) < 0)
            return false;
    for (size_t i = 0; i < function->count; ++i) {
        const NLExportParameter *const p = &forms[i];
        if (p->form == NL_EXPORT_VALUE)
            continue;
        if (p->form == NL_EXPORT_TEXT &&
            fprintf(stream,
                    p->nonnull ? "    const size_t nl_n%zu = "
                                 "nl_text_length(nl_a%zu);\n"
                               : "    const size_t nl_n%zu = nl_a%zu ? "
                                 "nl_text_length(nl_a%zu) : 0;\n",
                    i, i, i) < 0)
            return false;
        bool compared = false;
        for (size_t j = 0; j < function->count; ++j)
            compared |= j != i && export_must_differ(p, &forms[j]);
        if (fputs("    ", stream) < 0 ||
            (compared ? fprintf(stream, "const uintptr_t nl_e%zu = ", i)
                      : fputs("(void)", stream)) < 0 ||
            fprintf(stream, "nl_range_end(\"%s\", \"%s\", nl_a%zu, ",
                    function->name, names[i], i) < 0 ||
            (p->form == NL_EXPORT_REFERENCE ? fprintf(stream, "%zu", p->count)
             : p->form == NL_EXPORT_OPTIONAL_VALUE
                 ? fprintf(stream, "nl_a%zu ? 1 : 0", i)
             : p->nonnull || p->form == NL_EXPORT_TEXT
                 ? fprintf(stream, "nl_n%zu", i)
                 : fprintf(stream, "nl_a%zu ? nl_n%zu : 0", i, i)) < 0 ||
            fputs(", sizeof(", stream) < 0 ||
            !export_emit_value_type(stream, c, p->value) ||
            fputs("), _Alignof(", stream) < 0 ||
            !export_emit_value_type(stream, c, p->value) ||
            fputs("));\n", stream) < 0)
            return false;
    }
    for (size_t i = 0; i < function->count; ++i)
        for (size_t j = i + 1; j < function->count; ++j)
            if (export_must_differ(&forms[i], &forms[j]) &&
                fprintf(stream,
                        "    nl_apart(\"%s\", \"%s and %s\", nl_a%zu, nl_e%zu, "
                        "nl_a%zu, nl_e%zu);\n",
                        function->name, names[i], names[j], i, i, j, j) < 0)
                return false;
    for (size_t i = 0; i < function->count; ++i) {
        const NLExportParameter *const p = &forms[i];
        if (p->form == NL_EXPORT_VALUE || p->nonnull)
            continue;
        const NLTypeEntry *const sum = &c->types[function->parameters[i] - 1];
        if (fputs("    ", stream) < 0 ||
            !copy_call_emit_type(stream, c, function->parameters[i]) ||
            fprintf(stream,
                    " nl_o%zu = {.tag = 1};\n"
                    "    if (nl_a%zu) {\n"
                    "        nl_o%zu.tag = 2;\n"
                    "        nl_o%zu.",
                    i, i, i, i) < 0 ||
            !copy_call_emit_variant_field(stream, sum, 1) ||
            fputs(" = ", stream) < 0 ||
            !(p->form == NL_EXPORT_OPTIONAL_VALUE
                  ? fprintf(stream, "*nl_a%zu", i) >= 0
                  : export_emit_span(stream, p, i)) ||
            fputs(";\n    }\n", stream) < 0)
            return false;
    }
    if (fprintf(stream, "    %snl_fn_%zu(",
                function->result == nl_semantic_unit_type(c) ? "" : "return ",
                call->function) < 0)
        return false;
    for (size_t i = 0; i < function->count; ++i) {
        const NLExportParameter *const p = &forms[i];
        const NLTypeId type = function->parameters[i];
        const bool array =
            p->form == NL_EXPORT_REFERENCE &&
            nl_fixed_array_type(c, c->types[type - 1].view.target);
        if (fputs(i ? ", " : "", stream) < 0 ||
            (array && (fputc('(', stream) == EOF ||
                       !copy_call_emit_type(stream, c, type) ||
                       fputc(')', stream) == EOF)) ||
            !(p->form != NL_EXPORT_VALUE && !p->nonnull
                  ? fprintf(stream, "nl_o%zu", i) >= 0
              : export_span_argument(p) ? export_emit_span(stream, p, i)
                                        : fprintf(stream, "nl_a%zu", i) >= 0))
            return false;
    }
    return fputs(");\n}\n", stream) >= 0;
}

static bool export_emit_library(const ExportLibrary *library,
                                const CopyCallPlan *plan,
                                const NLSemanticContext *c,
                                const ExportCall *calls, size_t count,
                                const char *origin)
{
    NLExportParameter **const forms = calloc(count, sizeof(*forms));
    bool ok = forms != NULL, range = false, apart = false, text = false;
    for (size_t i = 0; ok && i < count; ++i) {
        const NLFunctionEntry *const f = &c->functions[calls[i].function - 1];
        forms[i] = calloc(f->count + 1, sizeof(**forms));
        ok = forms[i] != NULL;
        const NLSyntaxNode *n = calls[i].declaration->data.function.parameters;
        for (size_t j = 0; ok && j < f->count; ++j) {
            const NLSyntaxView *const p = nl_syntax_node_view(n);
            ok = !nl_export_parameter(c, f->parameters[j],
                                      p->data.parameter.nonnull,
                                      p->data.parameter.cstr, &forms[i][j]);
            n = nl_syntax_next_argument(n);
            range |= forms[i][j].form != NL_EXPORT_VALUE;
            text |= forms[i][j].form == NL_EXPORT_TEXT;
            for (size_t k = 0; k < j; ++k)
                apart |= export_must_differ(&forms[i][j], &forms[i][k]);
        }
    }
    ok =
        ok && fputs(origin, library->header) >= 0 &&
        export_emit_header(library->header, c, calls, count,
                           (const NLExportParameter *const *)forms,
                           library->name) &&
        fputs(origin, library->source) >= 0 &&
        fprintf(library->source, "#include \"%s.h\"\n\n", library->name) >= 0 &&
        copy_call_emit(library->source, plan, 0) &&
        export_emit_checks(library->source, range, apart, text);
    for (size_t i = 0; ok && i < count; ++i)
        ok = export_emit_definition(library->source, c, &calls[i], forms[i]);
    for (size_t i = 0; forms && i < count; ++i)
        free(forms[i]);
    free(forms);
    return ok;
}

#endif
