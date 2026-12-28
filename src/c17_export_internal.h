#ifndef NEWLANG_C17_EXPORT_INTERNAL_H
#define NEWLANG_C17_EXPORT_INTERNAL_H

#include "c17_copy_call_internal.h"
#include "export_internal.h"

#include <limits.h>

/* The files of a C library (section 31.1). `name` is their common leaf name. */
typedef struct {
    FILE *source, *header;
    FILE *foreign; /* NAME_extern.c, empty without a call of C */
    const char *name;
    const char *const *headers; /* those that declare what C defines */
    size_t header_count;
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
    NLSemanticContext *alone; /* its own context, or NULL */
} ExportCall;

static void export_call_release(ExportCall *call)
{
    nl_h_custody_release(call->entry);
    nl_checked_destroy(call->entry);
    nl_syntax_tree_destroy(call->tree);
    nl_parser_destroy(call->parser);
    nl_source_destroy(call->source);
    nl_semantic_destroy(call->alone);
}

static void export_calls_destroy(ExportCall *calls, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        export_call_release(&calls[i]);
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

/* When the entries go by the summaries first (NEWLANG_SUMMARY_ENTRIES). The
 * first and the last one are to compare with: the answer is the same. */
enum {
    ENTRIES_NEVER,
    ENTRIES_NEEDED, /* where the ordinary way looks at much more than once */
    ENTRIES_ALWAYS
};
/* That much, in nodes of the source. Below it the summaries save nothing. */
enum {
    WALKS_AGAIN = 1000
};

/* The nodes that a walk of the function and of all that it calls meets. A cycle
 * goes on by its signatures. */
static size_t export_walk(const NLSemanticContext *c, size_t function,
                          size_t *walks, size_t *once)
{
    const NLFunctionBody *const body = c->functions[function - 1].body;
    size_t *const known = &walks[function - 1];
    if (*known || !body || body->foreign)
        return *known;
    size_t met = 0;
    *known = 1;
    for (const NLSyntaxNode *n = body->syntax->nodes; n; n = n->owned_next) {
        ++met;
        ++*once;
        for (size_t i = 0;
             n->view.kind == NL_SYNTAX_EXPR_CALL && i < c->function_count; ++i)
            if (nl_array4_word(body->source, n->view.data.call.callee,
                               c->functions[i].name)) {
                const size_t below = export_walk(c, i + 1, walks, once);
                met = below > SIZE_MAX / 2 - met ? SIZE_MAX / 2 : met + below;
            }
    }
    return *known = met;
}

/* Whether the bodies of what the calls enter are worth more than one look. If
 * not, the summaries can decide later. They come first as well where one of
 * those needs the wide search, which costs much more with the bodies. */
static CopyCallAdmission export_walks_again(const NLSemanticContext *c,
                                            const NLSummaries *told,
                                            const ExportCall *calls,
                                            size_t count, bool *later)
{
    size_t *const walks = calloc(c->function_count + 1, sizeof(*walks));
    size_t met = 0, once = 0;
    if (!walks)
        return COPY_CALL_RESOURCE;
    for (size_t i = 0; i < count; ++i) {
        const size_t below = export_walk(c, calls[i].function, walks, &once);
        met = below > SIZE_MAX / 2 - met ? SIZE_MAX / 2 : met + below;
    }
    free(walks);
    const bool much =
        (met > once && met - once > WALKS_AGAIN) || nl_summaries_wide(told);
    *later = NL_SUMMARY_ENTRIES == ENTRIES_NEVER ||
             (NL_SUMMARY_ENTRIES == ENTRIES_NEEDED && !much);
    return *later ? COPY_CALL_UNSUPPORTED : COPY_CALL_READY;
}

/* Checks a call of the function in a context of its own, and plans the
 * function. Each has the values of its own body, as in the check of the
 * definition. Only the types are common, as the plan numbers them. With
 * summaries, its calls go by them, and by the bodies only where they do not
 * prove it. Without a plan it is only checked. */
static CopyCallAdmission export_enter(CopyCallPlan *plan, NLSemanticContext *c,
                                      NLSummaries *told, ExportCall *call,
                                      bool external)
{
    bool telling = told && nl_summaries_tell(told, call->function, true);
    for (;;) {
        NLCheckDiagnostic ignored = {0};
        NLCheckStatus status = nl_sem_clone(c, &call->alone);
        if (status == NL_CHECK_OK) {
            call->alone->summaries = told;
            status = export_call_check(call, call->alone, &ignored);
        }
        if (status == NL_CHECK_OK)
            status = nl_sem_extend_types(c, call->alone);
        if (status == NL_CHECK_OUT_OF_MEMORY ||
            (told && nl_summaries_failed(told)))
            return COPY_CALL_RESOURCE;
        if (status == NL_CHECK_OK)
            break;
        if (!telling)
            return COPY_CALL_UNSUPPORTED;
        export_call_release(call);
        *call = (ExportCall){.declaration = call->declaration,
                             .function = call->function};
        telling = nl_summaries_tell(told, call->function, false);
    }
    const CopyCallAdmission admission =
        plan ? copy_call_enter(plan, call->entry,
                               nl_h_custody_entry_evidence(call->entry), true,
                               external)
             : COPY_CALL_READY;
    nl_h_custody_hold(call->entry);
    return admission;
}

/* Plans each function that a call saw only as its signature or its summary.
 * The calls live as long as the plan. */
static CopyCallAdmission export_told(CopyCallPlan *plan, NLSemanticContext *c,
                                     NLSummaries *told, ExportCall **calls,
                                     size_t *count)
{
    for (size_t function = 0; function < c->function_count;) {
        bool known = !plan->told[function];
        for (size_t i = 0; !known && i < plan->count; ++i)
            known = plan->functions[i].id == function + 1;
        if (known) {
            ++function;
            continue;
        }
        ExportCall *const more = realloc(*calls, (*count + 1) * sizeof(*more));
        if (!more)
            return COPY_CALL_RESOURCE;
        *calls = more;
        ExportCall *const call = &more[(*count)++];
        *call = (ExportCall){.function = function + 1};
        const CopyCallAdmission admission =
            export_enter(plan, c, told, call, true);
        if (admission != COPY_CALL_READY)
            return admission;
        function = 0; /* its body can call one that was passed over */
    }
    return COPY_CALL_READY;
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
typedef enum {
    EXPORT_HEADER, /* what C includes */
    EXPORT_ENTRY,  /* the definition of the same function */
    EXPORT_INNER   /* the entry of the unit, behind one that names C's types */
} ExportSignature;

static bool export_names_foreign(const NLExportParameter *forms, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (forms[i].form == NL_EXPORT_FOREIGN)
            return true;
    return false;
}

static bool export_emit_signature(FILE *stream, const NLSemanticContext *c,
                                  const ExportCall *call,
                                  const NLExportParameter *forms,
                                  ExportSignature kind, const char *library)
{
    const bool header = kind == EXPORT_HEADER;
    const NLFunctionEntry *const function = &c->functions[call->function - 1];
    if (!export_emit_value_type(stream, c, function->result) ||
        fputc(' ', stream) == EOF ||
        !(kind == EXPORT_INNER
              ? foreign_emit_symbol(stream, "entry", library, function->name)
              : fputs(function->name, stream) >= 0) ||
        fputs(function->count ? "(" : "(void", stream) < 0)
        return false;
    for (size_t i = 0; i < function->count; ++i) {
        const NLExportParameter *const p = &forms[i];
        const bool pointer = p->form != NL_EXPORT_VALUE;
        const char *const name = function->body->parameter_names[i];
        if (fputs(i ? ", " : "", stream) < 0 ||
            (pointer && !p->writable && fputs("const ", stream) < 0) ||
            !(p->form == NL_EXPORT_TEXT ? fputs("char", stream) >= 0
              : p->form == NL_EXPORT_FOREIGN
                  ? fputs(kind == EXPORT_INNER
                              ? "void"
                              : nl_foreign_type_name(&c->types[p->value - 1]),
                          stream) >= 0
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
        (export_span_argument(a) || a->form == NL_EXPORT_REFERENCE ||
         a->form == NL_EXPORT_FOREIGN) &&
        (export_span_argument(b) || b->form == NL_EXPORT_REFERENCE ||
         b->form == NL_EXPORT_FOREIGN);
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
    if (p->form == NL_EXPORT_REFERENCE || p->form == NL_EXPORT_FOREIGN)
        return (nl_fixed_array_type(c, t.target)
                    ? fprintf(stream, "ref<%s,Array<%s,%zu>>", access, value,
                              p->count)
                    : fprintf(stream, "ref<%s,%s>", access, value)) >= 0;
    return fprintf(stream, p->nonnull ? "span<%s,%s>" : "Option<span<%s,%s>>",
                   access, value) >= 0;
}

/* Marks each function that the bodies of a marked one name in a call. */
static void export_mark_reached(const NLSemanticContext *c, bool *reached)
{
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < c->function_count; ++i) {
            const NLFunctionBody *const body = c->functions[i].body;
            if (!reached[i] || !body || body->foreign)
                continue;
            for (const NLSyntaxNode *n = body->syntax->nodes; n;
                 n = n->owned_next)
                for (size_t j = 0; j < c->function_count; ++j)
                    if (n->view.kind == NL_SYNTAX_EXPR_CALL && !reached[j] &&
                        nl_array4_word(body->source, n->view.data.call.callee,
                                       c->functions[j].name))
                        more = reached[j] = true;
        }
    }
}

/* Two declarations can give one function of C. */
static bool export_reached_before(const NLSemanticContext *c,
                                  const bool *reached, size_t function)
{
    for (size_t i = 0; i < function; ++i)
        if (reached[i] && c->functions[i].body &&
            c->functions[i].body->foreign &&
            !strcmp(c->functions[i].body->foreign,
                    c->functions[function].body->foreign))
            return true;
    return false;
}

/* Whether a declaration of the function of C has a range or an object of C. */
static bool export_receives_address(const NLSemanticContext *c,
                                    const bool *reached, const char *name)
{
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *const f = &c->functions[i];
        if (!reached[i] || !f->body || !f->body->foreign ||
            strcmp(f->body->foreign, name))
            continue;
        for (size_t j = 0; j < f->count; ++j)
            switch (c->types[f->parameters[j] - 1].view.kind) {
            case NL_TYPE_REF:
            case NL_TYPE_SPAN:
            case NL_TYPE_SUM: /* Option<span> */
                return true;
            default:
                break;
            }
    }
    return false;
}

static bool export_emit_reached(FILE *stream, const NLSemanticContext *c,
                                size_t function)
{
    bool *const reached = calloc(c->function_count, sizeof(*reached));
    if (!reached)
        return false;
    reached[function - 1] = true;
    export_mark_reached(c, reached);
    bool ok = true;
    for (int values = 0; values < 2; ++values) {
        bool any = false;
        for (size_t i = 0; i < c->function_count; ++i) {
            const NLFunctionBody *const body = c->functions[i].body;
            if (!reached[i] || !body || !body->foreign ||
                export_reached_before(c, reached, i) ||
                export_receives_address(c, reached, body->foreign) == values)
                continue;
            ok = ok && fprintf(stream, "%s%s",
                               any      ? ", "
                               : values ? " *   can call, with values only, "
                                        : " *   can call ",
                               body->foreign) >= 0;
            any = true;
        }
        ok = ok && (!any || fputc('\n', stream) != EOF);
    }
    free(reached);
    return ok;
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
             : p->form == NL_EXPORT_FOREIGN
                 ? fputs("one object of C, whose size is not known", stream)
                 : fprintf(stream, "%zu element%s", p->count,
                           p->count == 1 ? "" : "s")) < 0 ||
            (p->writable && p->form != NL_EXPORT_FOREIGN &&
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
    return export_emit_reached(stream, c, call->function) &&
           fputs(" */\n", stream) >= 0;
}

static bool export_emit_includes(FILE *stream, const ExportLibrary *library)
{
    for (size_t i = 0; i < library->header_count; ++i)
        if (fprintf(stream, "#include \"%s\"\n", library->headers[i]) < 0)
            return false;
    return true;
}

/* The types of C that the declarations name. struct and union names need no
 * header of the product, which not every file can include twice. */
static bool export_emit_foreign_types(FILE *stream, const NLSemanticContext *c,
                                      const ExportLibrary *library)
{
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].foreign &&
            !strchr(nl_foreign_type_name(&c->types[i]), ' '))
            return export_emit_includes(stream, library);
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].foreign &&
            fprintf(stream, "%s;\n", nl_foreign_type_name(&c->types[i])) < 0)
            return false;
    return true;
}

static bool export_emit_header(FILE *stream, const NLSemanticContext *c,
                               const ExportCall *calls, size_t count,
                               const NLExportParameter *const *forms,
                               const ExportLibrary *library, bool foreign)
{
    const char *const name = library->name;
    bool typed = false;
    for (size_t i = 0; i < count; ++i)
        typed |= export_names_foreign(
            forms[i], c->functions[calls[i].function - 1].count);
    char guard[NAME_MAX + 1] = {0};
    for (size_t i = 0; name[i] && i < NAME_MAX; ++i)
        guard[i] = name[i] == '-' || name[i] == '.' ? '_' : name[i];
    if (fprintf(stream,
                "#ifndef NEWLANG_EXPORT_%s\n#define NEWLANG_EXPORT_%s\n\n"
                "#include <stdbool.h>\n"
                "#include <stddef.h>\n"
                "#include <stdint.h>\n",
                guard, guard) < 0 ||
        (typed && !export_emit_foreign_types(stream, c, library)) ||
        fputc('\n', stream) == EOF ||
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
            stream) < 0 ||
        (foreign &&
         fputs(
             "/* Some of these call C again. For each, the caller also "
             "promises:\n"
             " *   - the functions of C that it names do not touch a range "
             "of this call,\n"
             " *     also through a function that they call, unless the "
             "range is passed to\n"
             " *     them. For those that it names with values only, the "
             "author of the\n"
             " *     declaration promises this, and the caller has nothing to "
             "read;\n"
             " *   - an object of a type of C is alive during the call, and "
             "what those\n"
             " *     functions can free or write through it does not overlap "
             "a range or\n"
             " *     another object of this call. */\n",
             stream) < 0))
        return false;
    for (size_t i = 0; i < count; ++i)
        if (!export_emit_contract(stream, c, &calls[i], forms[i]) ||
            !export_emit_signature(stream, c, &calls[i], forms[i],
                                   EXPORT_HEADER, name) ||
            fputs(";\n", stream) < 0)
            return false;
    return fputs("\n#endif\n", stream) >= 0;
}

/* Every comparison is of integers. No sum or product can wrap. */
static bool export_emit_checks(FILE *stream, bool pointer, bool range,
                               bool apart, bool text)
{
    return (!pointer ||
            fputs("#include <stdio.h>\n"
                  "#include <stdlib.h>\n\n"
                  "static _Noreturn void nl_refuse(const char *function, "
                  "const char *argument,\n"
                  "                                const char *reason)\n"
                  "{\n"
                  "    fprintf(stderr, \"NewLang: %s: %s: %s\\n\", function, "
                  "argument, reason);\n"
                  "    abort();\n"
                  "}\n",
                  stream) >= 0) &&
           (!range ||
            fputs("static inline uintptr_t nl_range_end(const char *function, "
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
                                   const NLExportParameter *forms,
                                   const char *library)
{
    const NLFunctionEntry *const function = &c->functions[call->function - 1];
    char *const *const names = function->body->parameter_names;
    if (fputc('\n', stream) == EOF ||
        !export_emit_signature(stream, c, call, forms,
                               export_names_foreign(forms, function->count)
                                   ? EXPORT_INNER
                                   : EXPORT_ENTRY,
                               library) ||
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
        if (p->form == NL_EXPORT_FOREIGN) {
            /* Its size is not known, but it has a first byte. */
            if (compared &&
                fprintf(stream,
                        "    const uintptr_t nl_e%zu = (uintptr_t)nl_a%zu + "
                        "1;\n",
                        i, i) < 0)
                return false;
            continue;
        }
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
                call->function) < 0 ||
        (function->enters_cycle &&
         fprintf(stream, "nl_stack_end()%s", function->count ? ", " : "") < 0))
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

/* NAME_extern.c. Only this file sees the headers of the product, whose macros
 * could change any other generated line. */
static bool export_emit_foreign(const ExportLibrary *library,
                                const CopyCallPlan *plan,
                                const NLSemanticContext *c,
                                const ExportCall *calls, size_t count,
                                const NLExportParameter *const *forms,
                                const char *origin)
{
    FILE *const stream = library->foreign;
    if (fputs(origin, stream) < 0 || !export_emit_includes(stream, library) ||
        fputs("#include <stdbool.h>\n"
              "#include <stddef.h>\n"
              "#include <stdint.h>\n\n"
              "/* The C compiler compares each call with the declaration of "
              "C. */\n"
              "#pragma GCC diagnostic error \"-Wconversion\"\n"
              "#pragma GCC diagnostic error \"-Wsign-conversion\"\n"
              "#pragma GCC diagnostic error \"-Wint-conversion\"\n"
              "#pragma GCC diagnostic error \"-Wincompatible-pointer-types\"\n"
              "#pragma GCC diagnostic error "
              "\"-Wimplicit-function-declaration\"\n"
              "#ifdef __clang__\n"
              "#pragma GCC diagnostic error "
              "\"-Wincompatible-pointer-types-discards-qualifiers\"\n"
              "#else\n"
              "#pragma GCC diagnostic error \"-Wdiscarded-qualifiers\"\n"
              "#endif\n"
              "#pragma GCC diagnostic ignored \"-Wpointer-sign\"\n"
              "struct nl_none;\n",
              stream) < 0)
        return false;
    for (size_t i = 0; i < plan->count; ++i) {
        const NLFunctionEntry *const f =
            copy_call_declaration(&plan->functions[i]);
        if (f->body->foreign &&
            (!foreign_emit_wrapper(stream, c, f, library->name) ||
             fputs(";\n", stream) < 0 ||
             !foreign_emit_call(stream, c, f, library->name)))
            return false;
    }
    for (size_t i = 0; i < count; ++i) {
        const NLFunctionEntry *const f = &c->functions[calls[i].function - 1];
        if (!export_names_foreign(forms[i], f->count))
            continue;
        if (!export_emit_signature(stream, c, &calls[i], forms[i], EXPORT_INNER,
                                   library->name) ||
            fputs(";\n", stream) < 0 ||
            !export_emit_signature(stream, c, &calls[i], forms[i], EXPORT_ENTRY,
                                   library->name) ||
            fputs(";\n", stream) < 0 ||
            !export_emit_signature(stream, c, &calls[i], forms[i], EXPORT_ENTRY,
                                   library->name) ||
            fputs(f->result == nl_semantic_unit_type(c) ? "\n{\n    "
                                                        : "\n{\n    return ",
                  stream) < 0 ||
            !foreign_emit_symbol(stream, "entry", library->name, f->name) ||
            fputc('(', stream) == EOF)
            return false;
        for (size_t j = 0; j < f->count; ++j)
            if (fprintf(stream, "%snl_a%zu", j ? ", " : "", j) < 0 ||
                (nl_export_counted(&forms[i][j]) &&
                 fprintf(stream, ", nl_n%zu", j) < 0))
                return false;
        if (fputs(");\n}\n", stream) < 0)
            return false;
    }
    return true;
}

static bool export_emit_library(const ExportLibrary *library,
                                const CopyCallPlan *plan,
                                const NLSemanticContext *c,
                                const ExportCall *calls, size_t count,
                                const char *origin)
{
    NLExportParameter **const forms = calloc(count, sizeof(*forms));
    bool ok = forms != NULL, pointer = false, range = false, apart = false,
         text = false;
    bool typed = false;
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
            pointer |= forms[i][j].form != NL_EXPORT_VALUE;
            range |= forms[i][j].form != NL_EXPORT_VALUE &&
                     forms[i][j].form != NL_EXPORT_FOREIGN;
            typed |= forms[i][j].form == NL_EXPORT_FOREIGN;
            text |= forms[i][j].form == NL_EXPORT_TEXT;
            for (size_t k = 0; k < j; ++k)
                apart |= export_must_differ(&forms[i][j], &forms[i][k]);
        }
    }
    ok = ok && fputs(origin, library->header) >= 0 &&
         export_emit_header(library->header, c, calls, count,
                            (const NLExportParameter *const *)forms, library,
                            plan->calls_foreign) &&
         fputs(origin, library->source) >= 0 &&
         (typed ? fputs("#include <stdbool.h>\n\n", library->source)
                : fprintf(library->source, "#include \"%s.h\"\n\n",
                          library->name)) >= 0 &&
         (!(typed || plan->calls_foreign) ||
          export_emit_foreign(library, plan, c, calls, count,
                              (const NLExportParameter *const *)forms,
                              origin)) &&
         copy_call_emit(library->source, plan, 0) &&
         export_emit_checks(library->source, pointer, range, apart, text);
    for (size_t i = 0; ok && i < count; ++i)
        ok = (!typed ||
              (export_emit_signature(
                   library->source, c, &calls[i], forms[i],
                   export_names_foreign(
                       forms[i], c->functions[calls[i].function - 1].count)
                       ? EXPORT_INNER
                       : EXPORT_ENTRY,
                   library->name) &&
               fputs(";\n", library->source) >= 0)) &&
             export_emit_definition(library->source, c, &calls[i], forms[i],
                                    library->name);
    for (size_t i = 0; forms && i < count; ++i)
        free(forms[i]);
    free(forms);
    return ok;
}

#endif
