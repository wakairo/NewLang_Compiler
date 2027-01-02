#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include "address_data_internal.h"
#include "c17_local_field_internal.h"
#include "checked_c_target.h"
#include "copy_body_internal.h"
#include "diagnose.h"
#include "division_usize_internal.h"
#include "function_body_internal.h"
#include "h_origin_internal.h"
#include "newlang/checked.h"
#include "newlang/diagnostic.h"
#include "newlang/lexer.h"
#include "newlang/parser.h"
#include "newlang/semantic.h"
#include "newlang/source.h"
#include "numeric_conversion_internal.h"
#include "ordinary_control_internal.h"
#include "ordinary_integer_internal.h"
#include "pure_u8_internal.h"
#include "scalar_comparison_internal.h"
#include "semantic_internal.h"
#include "source_word_internal.h"
#include "syntax_internal.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define NEWLANG_VERSION "0.1.0 (P0 bootstrap)"

static const char help[] =
    "Usage: newlangc [--version | --help | SOURCE]\n"
    "       newlangc --check SOURCE\n"
    "       newlangc --fix SOURCE\n"
    "       newlangc --trace-definition-proofs SOURCE\n"
    "       newlangc --audit-summaries SOURCE\n"
    "       newlangc --assurance SOURCE\n"
    "       newlangc --emit-c17-to OUTPUT SOURCE\n"
    "       newlangc --emit-c-library OUTPUT SOURCE [--c-header HEADER]...\n"
    "NewLang production compiler P0 bootstrap.\n"
    "  --version  Print the deterministic compiler version.\n"
    "  --help     Print this help.\n"
    "  --check SOURCE  Validate source without backend emission.\n"
    "  --fix SOURCE    Check spelling edits in a copy, write the verified\n"
    "                 source to stdout and list the edits on stderr.\n"
    "  --trace-definition-proofs SOURCE\n"
    "             Run --check and write tab-separated definition attempts:\n"
    "             name, call route, search, result, and proof work units.\n"
    "  --audit-summaries SOURCE\n"
    "             Compare what each definition tells of its calls with the\n"
    "             check of each call, and tell why --check opens a body for\n"
    "             it. Write one JSON object in each line. The result is that\n"
    "             of --check, or 5 if a summary is wrong.\n"
    "  --assurance SOURCE\n"
    "             Write what --audit-summaries does and, where the source is\n"
    "             accepted, its declarations, tokens and checked operations.\n"
    "  SOURCE          Emit supported checked-profile C17 to stdout.\n"
    "  --contracts=check|assume\n"
    "             Check assertions at runtime by default. Assume mode can\n"
    "             omit them and requires the source assertions to be true.\n"
    "  --emit-c17-to OUTPUT SOURCE\n"
    "             Stage and replace a named C17 file (POSIX local host).\n"
    "  --emit-c-library OUTPUT SOURCE\n"
    "             Write OUTPUT.c and OUTPUT.h, with which C calls the\n"
    "             export(c) functions. main is not needed.\n"
    "  --c-header HEADER\n"
    "             Include HEADER, which declares the extern(c) functions and\n"
    "             types, in OUTPUT_extern.c. Repeat it for more, in order.\n"
    "  --c-map    With --emit-c-library, also write OUTPUT_map.jsonl, which\n"
    "             tells the source of each function, local and piece of C.\n"
    "  --errors=one|some\n"
    "             After a refusal, report only that one (the default), or\n"
    "             look for some more. The result stays the same.\n"
    "Only supported checked profiles emit C17; --check success does not "
    "guarantee\n"
    "backend emission. LLVM remains the planned primary backend.\n";

/* A retained attempt holds its diagnostics back until it is selected. */
static FILE *diagnostics;

/* Where a refusal with a place is kept for the search for more of them. */
static NLRefusal *kept_refusal;
static const NLSource *kept_source;
static size_t findings = 1; /* that one function shows */

static int report_error(const char *code, const char *message,
                        const char *argument, int status)
{
    const NLDiagnosticNote note = {argument, NULL};
    const NLDiagnostic diagnostic = {NL_DIAG_ERROR, "cli", code, message,
                                     NULL,          &note, 1};
    return nl_diagnostic_render(diagnostics ? diagnostics : stderr, &diagnostic)
               ? status
               : 1;
}

/* One pure, two-normal scalar IF expression. This is a driver proof consumer,
 * not an effect/CFG join or permission to lower original-object mutation. */
#include "scalar_view_internal.h"

static bool copy_if_source_is(const NLSource *source, NLToken token,
                              const char *expected)
{
    NLSourceView text;
    return nl_source_view(source, token.span, &text) &&
           text.length == strlen(expected) &&
           memcmp(text.bytes, expected, text.length) == 0;
}

static bool v1_emit_scalar(FILE *stream, const NLCheckedNodeView *value)
{
    if (value->kind == NL_CHECKED_U8_LITERAL)
        return fprintf(stream, "%zu", value->scalar_result.value) >= 0;
    if (value->kind == NL_CHECKED_USIZE_LITERAL)
        return fprintf(stream, "((size_t)UINTMAX_C(%zu))",
                       value->scalar_result.value) >= 0;
    if (value->kind == NL_CHECKED_IDENTIFIER)
        return fprintf(stream, "nl_local_%zu", value->symbol) >= 0;
    if (value->kind == NL_CHECKED_FIELD_READ)
        return fprintf(stream, "nl_local_%zu.f%zu", value->field.base,
                       value->field.index) >= 0;
    return false;
}

static bool v0_indent(FILE *stream, size_t depth)
{
    for (size_t i = 0; i < depth; ++i)
        if (fputs("    ", stream) < 0)
            return false;
    return true;
}

static const char *v1_c_scalar_type(const NLSemanticContext *c, NLTypeId type)
{
    if (type == nl_semantic_core_type(c, NL_TYPE_BOOL))
        return "_Bool";
    NLSemanticTypeView view;
    const NLIntegerType *integer = nl_semantic_type_view(c, type, &view)
                                       ? nl_integer_kind(view.kind)
                                       : NULL;
    if (integer)
        return integer->c_type;
    return type == nl_semantic_core_type(c, NL_TYPE_ADDR) ? "uintptr_t"
                                                          : "uint8_t";
}
#include "c17_nominal_internal.h"

static bool emit_usize_target(FILE *stream, const NLNominalUsizeTarget *target,
                              bool layout)
{
    if (fprintf(stream,
                "#include <stddef.h>\n"
                "_Static_assert(SIZE_MAX == UINTMAX_C(%zu), "
                "\"NewLang usize target mismatch\");\n\n",
                target->maximum) < 0)
        return false;
    return !layout || fprintf(stream,
                              "_Static_assert(sizeof(size_t) == %zu, "
                              "\"NewLang usize target size\");\n"
                              "_Static_assert(_Alignof(size_t) == %zu, "
                              "\"NewLang usize target alignment\");\n\n",
                              target->size, target->alignment) >= 0;
}

static int render_parse_failure(const NLSource *source,
                                const NLParseDiagnostic *diagnostic)
{
    if (kept_refusal && source == kept_source &&
        diagnostic->diagnostic.code != NULL)
        *kept_refusal =
            (NLRefusal){.diagnostic = {.diagnostic = diagnostic->diagnostic,
                                       .span = diagnostic->span}};
    if (diagnostic->diagnostic.code != NULL &&
        nl_parse_diagnostic_render(diagnostics ? diagnostics : stderr, source,
                                   diagnostic))
        return 3;
    return report_error("V0-PARSE", "source parsing failed",
                        nl_source_name(source), 3);
}

static int render_check_failure(const NLSource *source,
                                const NLCheckDiagnostic *diagnostic,
                                const NLDiagnosticPath *path)
{
    if (kept_refusal && source == kept_source &&
        diagnostic->diagnostic.code != NULL)
        *kept_refusal = (NLRefusal){
            .diagnostic = *diagnostic, .path = *path, .parsed = true};
    if (diagnostic->diagnostic.code != NULL &&
        nl_check_diagnostic_render_with_path(diagnostics ? diagnostics : stderr,
                                             source, diagnostic, path))
        return 3;
    return report_error("V0-CHECK", "semantic validation failed",
                        nl_source_name(source), 3);
}

#include "c17_export_internal.h"
#include "c17_grant_internal.h"

/* The generated files of a C library begin with what made them. */
#ifdef NEWLANG_HAVE_SOURCE_IDENTITY
#include "newlang_source_identity.h"
#else
#define NEWLANG_SOURCE_IDENTITY "unidentified"
#endif

static int report_export_failure(const NLSource *source,
                                 const NLSyntaxView *function,
                                 NLCheckStatus status,
                                 NLCheckDiagnostic diagnostic)
{
    diagnostic.span = function->data.function.name;
    if (!diagnostic.diagnostic.code)
        return status == NL_CHECK_OUT_OF_MEMORY
                   ? report_error("P3-OUT-OF-MEMORY",
                                  "host allocation failed during semantic "
                                  "checking",
                                  nl_source_name(source), 3)
                   : report_error("P3-RESOURCE-LIMIT",
                                  "the arguments from C exceed the resource "
                                  "budget",
                                  nl_source_name(source), 3);
    return render_check_failure(source, &diagnostic, &(NLDiagnosticPath){0});
}

static int emit_library(const char *path, const ExportLibrary *library,
                        const CopyCallPlan *plan,
                        const NLSemanticContext *context,
                        const ExportCall *calls, size_t count)
{
    const char *const slash = strrchr(path, '/');
    char *origin = NULL;
    size_t length = 0;
    FILE *const stream = open_memstream(&origin, &length);
    bool ok = stream != NULL;
    if (ok) {
        ok = fprintf(stream,
                     "/* Generated from %s. Change that file, not this one.\n"
                     " * newlangc " NEWLANG_VERSION
                     ", sources " NEWLANG_SOURCE_IDENTITY "\n"
                     " * --emit-c-library --contracts=%s */\n",
                     slash ? slash + 1 : path,
                     plan->assume_contracts ? "assume" : "check") >= 0;
        ok =
            fclose(stream) == 0 && ok && origin &&
            export_emit_library(library, plan, context, calls, count, origin) &&
            fflush(library->source) == 0 && fflush(library->header) == 0 &&
            (!library->foreign || fflush(library->foreign) == 0);
        free(origin);
    }
    return ok ? 0
              : report_error("V0-C-OUTPUT", "failed to emit the C library",
                             path, 1);
}

/* Checks every exported function as C calls it (section 31.1). With a library,
 * it then emits the functions, their C definitions and the header. */
static int compile_exports(const char *path, const NLSource *source,
                           const NLSyntaxTree *unit, NLSemanticContext *context,
                           const ExportLibrary *library, bool assume_contracts,
                           NLCheckStatus *failure)
{
    const NLSyntaxView *const root =
        nl_syntax_node_view(nl_syntax_tree_root(unit));
    ExportCall *const calls =
        calloc(root->data.function_unit.count, sizeof(*calls));
    CopyCallPlan plan = {.assume_contracts = assume_contracts,
                         .source = nl_syntax_tree_source(unit),
                         .library = library ? library->name : NULL};
    ExportCall *cycles = NULL;
    size_t count = 0, cycle_count = 0;
    int result = 1;
    if (!calls)
        return report_error("V0-C-RESOURCE", "cannot plan the C entries", path,
                            1);
    for (const NLSyntaxNode *n = root->data.function_unit.declarations; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *const declaration = nl_syntax_node_view(n);
        if (declaration->kind != NL_SYNTAX_FUNCTION ||
            !declaration->data.function.exported)
            continue;
        ExportCall *const call = &calls[count++];
        call->declaration = declaration;
        for (size_t i = 0; i < context->function_count; ++i)
            if (nl_source_word(source, declaration->data.function.name,
                               context->functions[i].name))
                call->function = i + 1;
        NLCheckDiagnostic diagnostic = {0};
        /* A C library keeps every checked entry in one context. Otherwise
         * nothing that is checked for one entry is visible to another one. */
        NLSemanticContext *alone = NULL;
        NLCheckStatus status =
            library ? NL_CHECK_OK : nl_sem_clone(context, &alone);
        if (status == NL_CHECK_OK)
            status =
                export_call_check(call, library ? context : alone, &diagnostic);
        if (alone) {
            nl_checked_destroy(call->entry);
            call->entry = NULL;
            nl_semantic_destroy(alone);
        }
        if (status != NL_CHECK_OK) {
            *failure = status;
            result =
                report_export_failure(source, declaration, status, diagnostic);
            goto done;
        }
        if (!library)
            continue;
        const CopyCallAdmission admission =
            copy_call_enter(&plan, call->entry, true);
        if (admission != COPY_CALL_READY) {
            result =
                admission == COPY_CALL_RESOURCE
                    ? report_error("V0-C-RESOURCE",
                                   "integer range replay workspace unavailable",
                                   path, 1)
                : admission == COPY_CALL_INVALID
                    ? report_error("V0-C-EVIDENCE",
                                   "invalid checked entry evidence", path, 1)
                    : report_error("V1-BACKEND-UNSUPPORTED",
                                   "the exported function uses a construct "
                                   "outside the C17 backend",
                                   context->functions[call->function - 1].name,
                                   4);
            goto done;
        }
        /* The next call extends the context. This one is already validated. */
        nl_h_custody_hold(call->entry);
    }
    if (!library) {
        result = 0;
        goto done;
    }
    if (!count) {
        result = report_error(
            "EXPORT-NONE", "a C library needs an export(c) function", path, 4);
        goto done;
    }
    const CopyCallAdmission bodies =
        export_told(&plan, context, NULL, &cycles, &cycle_count);
    if (bodies == COPY_CALL_RESOURCE) {
        result = report_error("V0-C-RESOURCE",
                              "cannot plan the recursive functions", path, 1);
        goto done;
    }
    if (bodies != COPY_CALL_READY ||
        copy_call_complete(&plan, context) != COPY_CALL_READY) {
        result = report_error("V1-BACKEND-UNSUPPORTED",
                              "a type of the unit has no C17 carrier", path, 4);
        goto done;
    }
    result = emit_library(path, library, &plan, context, calls, count);
done:
    export_calls_destroy(cycles, cycle_count);
    export_calls_destroy(calls, count);
    return result;
}

static bool called_from_c(const ExportCall *call)
{
    return call->declaration->data.function.exported;
}

/* Whether the function is the entry of a program (section 31). */
static bool starts(const NLSemanticContext *c, size_t function)
{
    const NLFunctionEntry *const f = &c->functions[function - 1];
    return !f->count && f->result == nl_semantic_unit_type(c) &&
           strcmp(f->name, "main") == 0;
}

/* Checks the entries and plans the C where the summaries proved every
 * definition: main, and what C calls. Each function is looked at once, and its
 * calls go by the summaries. Negative where that does not do. Then the ordinary
 * way, which opens the body of every call, decides from the start.
 *
 * Where the summaries save nothing, the ordinary way comes first: *later
 * becomes true, and the call after its refusal has it true. Which of the
 * two comes first changes no verdict: the size of a unit does not matter. */
static int compile_told(const char *path, const NLSource *source,
                        const NLSyntaxTree *unit, NLSemanticContext *context,
                        NLSummaries *told, const ExportLibrary *library,
                        bool check_only, bool assume_contracts, FILE *output,
                        bool *later)
{
    const NLSyntaxView *const root =
        nl_syntax_node_view(nl_syntax_tree_root(unit));
    ExportCall *const calls =
        calloc(root->data.function_unit.count, sizeof(*calls));
    CopyCallPlan plan = {.assume_contracts = assume_contracts,
                         .source = source,
                         .library = library ? library->name : NULL};
    ExportCall *rest = NULL;
    size_t count = 0, rest_count = 0;
    CopyCallAdmission admission = calls ? COPY_CALL_READY : COPY_CALL_RESOURCE;
    for (const NLSyntaxNode *n = root->data.function_unit.declarations;
         n && admission == COPY_CALL_READY; n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *const declaration = nl_syntax_node_view(n);
        if (declaration->kind != NL_SYNTAX_FUNCTION)
            continue;
        ExportCall call = {.declaration = declaration};
        for (size_t i = 0; i < context->function_count; ++i)
            if (nl_source_word(source, declaration->data.function.name,
                               context->functions[i].name))
                call.function = i + 1;
        if (called_from_c(&call) ? library || check_only
                                 : !library && starts(context, call.function))
            calls[count++] = call;
    }
    /* The ordinary way says what a unit without an entry lacks. */
    if (admission == COPY_CALL_READY && !count)
        admission = COPY_CALL_UNSUPPORTED;
    if (admission == COPY_CALL_READY && !*later)
        admission = export_walks_again(context, told, calls, count, later);
    for (size_t i = 0; i < count && admission == COPY_CALL_READY; ++i)
        admission = export_enter(check_only ? NULL : &plan, context, told,
                                 &calls[i], called_from_c(&calls[i]));
    if (admission == COPY_CALL_READY && !check_only)
        admission = export_told(&plan, context, told, &rest, &rest_count);
    if (admission == COPY_CALL_READY && !check_only)
        admission = copy_call_complete(&plan, context);
    int result = -1;
    if (admission == COPY_CALL_RESOURCE)
        result =
            report_error("V0-C-RESOURCE", "cannot plan the C entries", path, 1);
    else if (admission == COPY_CALL_READY && check_only)
        result = 0;
    else if (admission == COPY_CALL_READY && library)
        result = emit_library(path, library, &plan, context, calls, count);
    else if (admission == COPY_CALL_READY)
        result = copy_call_emit(output, &plan, plan.entry_function) &&
                         fflush(output) == 0
                     ? 0
                     : report_error("V0-C-OUTPUT", "failed to emit Checked-C",
                                    path, 1);
    export_calls_destroy(rest, rest_count);
    export_calls_destroy(calls, count);
    return result;
}

/* One reading of the unit. */
typedef struct {
    const NLSource *source;
    bool with_bodies;          /* input: no definition goes by a summary */
    FILE *definition_trace;    /* input: optional definition proof attempts */
    bool defined;              /* output: every definition passes, so a refusal
                                * is of an entry that is there */
    NLCheckStatus status;      /* output: why CHECK or C17 refused the unit */
    NLUnenteredArms unentered; /* output: what to tell where it is accepted */
    NLPromises promises;       /* output: what the C says is not proved */
    NLSummaries *summaries;    /* input: to audit, or NULL */
    NLSummaries *told; /* they proved every definition; owned, or NULL */
    bool later;        /* output: they can decide if the ordinary way refuses */
} UnitReading;

/* An accepted unit that does not become C. A main with another result is one of
 * its functions, and only not the entry of a program (section 31). */
/* The name in the declaration of a function; false if the unit has none. */
static bool declared_name(const NLSource *source, const NLSyntaxTree *unit,
                          const char *name, NLSourceSpan *span)
{
    const NLSyntaxView *const root =
        nl_syntax_node_view(nl_syntax_tree_root(unit));
    for (const NLSyntaxNode *n = root->data.function_unit.declarations; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *const declaration = nl_syntax_node_view(n);
        if (declaration->kind == NL_SYNTAX_FUNCTION &&
            nl_source_word(source, declaration->data.function.name, name)) {
            *span = declaration->data.function.name;
            return true;
        }
    }
    return false;
}

static int report_unsupported(const NLSource *source, const NLSyntaxTree *unit,
                              const NLSemanticContext *context,
                              const char *message, const char *path)
{
    NLSourceSpan name;
    for (size_t i = 0; i < context->function_count; ++i)
        if (!strcmp(context->functions[i].name, "main") &&
            context->functions[i].result != nl_semantic_unit_type(context) &&
            declared_name(source, unit, "main", &name)) {
            const NLCheckDiagnostic entry = {
                .diagnostic = {.severity = NL_DIAG_ERROR,
                               .category = "unsupported",
                               .code = "V1-BACKEND-UNSUPPORTED",
                               .message =
                                   "a program starts at fn main() -> unit, "
                                   "and this main returns another type"},
                .span = name};
            return render_check_failure(source, &entry,
                                        &(NLDiagnosticPath){0}) == 3
                       ? 4
                       : 1;
        }
    return report_error("V1-BACKEND-UNSUPPORTED", message, path, 4);
}

/* The contract modes differ only in an assertion. Every one that the unit
 * writes counts, also one in a function that nothing calls. */
static bool unit_asserts(const NLSyntaxTree *unit)
{
    for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next) {
        const NLToken callee = {.span = n->view.data.call.callee};
        if (n->view.kind == NL_SYNTAX_EXPR_CALL &&
            copy_if_source_is(unit->source, callee, "assert"))
            return true;
    }
    return false;
}

static int compile_v0_reading(const char *path, bool check_only, FILE *output,
                              const ExportLibrary *library,
                              bool assume_contracts, UnitReading *reading)
{
    reading->status = NL_CHECK_SEMANTIC_UNSUPPORTED;
    static const char entry_text[] = "main()";
    const NLSource *const source = reading->source;
    NLSource *entry_source = NULL;
    NLParser *parser = NULL, *entry_parser = NULL;
    NLSyntaxTree *unit = NULL, *entry_tree = NULL;
    NLSemanticContext *context = NULL, *by_summaries = NULL;
    NLCheckedFragment *entry = NULL;
    ExportCall *cycles = NULL;
    size_t cycle_count = 0;
    int result = 1;

    NLParseDiagnostic parse_diagnostic = {0};
    NLParseStatus parse = nl_parser_create(source, &parser);
    if (parse != NL_PARSE_OK) {
        result = report_error("V0-PARSER", "cannot create parser", path, 1);
        goto cleanup;
    }
    parse = nl_parser_parse_function_unit(parser, &unit, &parse_diagnostic);
    if (parse != NL_PARSE_OK) {
        if (parse == NL_PARSE_OUT_OF_MEMORY)
            reading->status = NL_CHECK_OUT_OF_MEMORY;
        result = render_parse_failure(source, &parse_diagnostic);
        goto cleanup;
    }

    if (nl_semantic_create(&context) != NL_CHECK_OK) {
        result = report_error("V0-CHECKER", "cannot create semantic context",
                              path, 1);
        goto cleanup;
    }
    context->with_bodies = reading->with_bodies;
    context->unentered = &reading->unentered;
    context->promises = &reading->promises;
    context->definition_trace = reading->definition_trace;
    context->summaries = reading->summaries;
    context->told = &reading->told;

    const NLSyntaxTree *inputs[] = {unit};
    NLFunctionUnitDiagnostic unit_diagnostic = {0};
    NLDiagnosticPath diagnostic_path;
    const NLCheckStatus registered =
        nl_semantic_register_function_unit_with_path(
            context, inputs, 1, &unit_diagnostic, &diagnostic_path);
    if (registered != NL_CHECK_OK) {
        reading->status = registered;
        result = render_check_failure(source, &unit_diagnostic.diagnostic,
                                      &diagnostic_path);
        goto cleanup;
    }
    reading->defined = true;

    if (!check_only && (!library || !library->header_count))
        for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next)
            if ((n->view.kind == NL_SYNTAX_FUNCTION &&
                 n->view.data.function.foreign) ||
                (n->view.kind == NL_SYNTAX_AVS_STRUCT &&
                 n->view.data.avs_struct.foreign)) {
                result = report_error(
                    "EXTERN-HEADER",
                    library ? "extern(c) needs --c-header with the header "
                              "that declares it"
                            : "extern(c) needs --emit-c-library",
                    path, 4);
                goto cleanup;
            }
    if (reading->told &&
        (library || !assume_contracts || !unit_asserts(unit))) {
        /* Each way has a context of its own from here on. A way changes it as
         * it checks, also where it refuses, and nothing of that may reach the
         * other one. */
        if (nl_sem_clone(context, &by_summaries) != NL_CHECK_OK) {
            result = report_error("V0-C-RESOURCE", "cannot plan the C entries",
                                  path, 1);
            goto cleanup;
        }
        result = compile_told(path, source, unit, by_summaries, reading->told,
                              library, check_only, assume_contracts, output,
                              &reading->later);
        if (result >= 0)
            goto cleanup;
        result = 1;
    }
    if (library || check_only) {
        bool exports = library != NULL;
        for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next)
            exports |= n->view.kind == NL_SYNTAX_FUNCTION &&
                       n->view.data.function.exported;
        if (exports) {
            result = compile_exports(path, source, unit, context, library,
                                     assume_contracts, &reading->status);
            if (result || library)
                goto cleanup;
        }
    }

    bool sum = false, entry_point = false, named = false;
    for (NLTypeId i = 1; i <= context->type_count; ++i)
        sum |=
            context->types[i - 1].name && nl_ordinary_copy_sum_type(context, i);
    for (size_t i = 0; i < context->function_count; ++i) {
        const NLFunctionEntry *function = &context->functions[i];
        if (!function->body || strcmp(function->name, "main") != 0)
            continue;
        named = true;
        entry_point |= !function->count &&
                       function->result == nl_semantic_unit_type(context);
    }
    for (size_t i = 0; !check_only && i < context->function_count; ++i)
        if (context->functions[i].body &&
            !strcmp(context->functions[i].name, "main") &&
            context->functions[i].result != nl_semantic_unit_type(context)) {
            result = report_unsupported(source, unit, context,
                                        "a program starts at fn main() -> unit",
                                        path);
            goto cleanup;
        }
    /* Registration already completed every definition using symbolic
     * formals. A unit without an entry has nothing else to check. */
    if (check_only && !entry_point) {
        result = 0;
        goto cleanup;
    }
    /* No body tells more about a main that is not there. */
    reading->defined = entry_point;
    if (!named || (sum && !entry_point)) {
        result = report_error(
            "C17-ENTRY-SIGNATURE",
            "executable requires fn main() -> unit; --emit-c-library makes "
            "a C library of export(c) functions",
            path, 4);
        goto cleanup;
    }

    if (nl_source_create(entry_text, strlen(entry_text), "<v0-entry>",
                         &entry_source) != NL_SOURCE_OK ||
        nl_parser_create(entry_source, &entry_parser) != NL_PARSE_OK) {
        result = report_error("V0-ENTRY", "cannot create checked entry call",
                              path, 1);
        goto cleanup;
    }

    parse_diagnostic = (NLParseDiagnostic){0};
    parse = nl_parser_parse_expression_fragment(entry_parser, &entry_tree,
                                                &parse_diagnostic);
    if (parse != NL_PARSE_OK) {
        if (parse == NL_PARSE_OUT_OF_MEMORY)
            reading->status = NL_CHECK_OUT_OF_MEMORY;
        result = render_parse_failure(entry_source, &parse_diagnostic);
        goto cleanup;
    }

    NLCheckDiagnostic check_diagnostic = {0};
    const NLCheckStatus checked = nl_semantic_check_expression(
        context, entry_tree, &entry, &check_diagnostic);
    if (checked != NL_CHECK_OK) {
        reading->status = checked;
        /* Nothing calls the entry in the source, so its name stands for that.
         */
        const bool named =
            check_diagnostic.diagnostic.code &&
            declared_name(source, unit, "main", &check_diagnostic.span);
        result =
            render_check_failure(named ? source : entry_source,
                                 &check_diagnostic, &(NLDiagnosticPath){0});
        goto cleanup;
    }

    /* A real owned entry has been checked. No backend admission or output is
     * needed in this mode; keep the same destruction order on every exit. */
    if (check_only) {
        result = 0;
        goto cleanup;
    }

    const bool refuses_assume = assume_contracts && unit_asserts(unit);
    const NLCheckedNodeId root = nl_checked_root(entry);
    const NLCheckedNodeView *root_view = nl_checked_node_view(entry, root);
    CopyCallPlan copy_calls = {0};
    CopyCallAdmission admission = COPY_CALL_UNSUPPORTED;
    if (refuses_assume &&
        (nl_h_origin_has_sites(entry) || context->domain_count))
        goto unsupported_contracts;
    /* The entry of a process returns unit. */
    if (root_view && root_view->type == nl_semantic_unit_type(context))
        admission = copy_call_enter(&copy_calls, entry, false);
    if (admission == COPY_CALL_READY) {
        nl_h_custody_hold(entry);
        admission =
            export_told(&copy_calls, context, NULL, &cycles, &cycle_count);
        nl_h_custody_release(entry);
    }
    if (admission == COPY_CALL_READY)
        admission = copy_call_complete(&copy_calls, context);
    if (admission == COPY_CALL_INVALID)
        goto invalid_evidence;
    if (admission == COPY_CALL_RESOURCE) {
        result =
            report_error("V0-C-RESOURCE",
                         "integer range replay workspace unavailable", path, 1);
        goto cleanup;
    }
    if (admission != COPY_CALL_READY) {
        result =
            report_unsupported(source, unit, context,
                               "accepted program uses a construct outside the "
                               "V0/V1 Checked-C spine",
                               path);
        goto cleanup;
    }
    copy_calls.assume_contracts = assume_contracts;
    copy_calls.source = source;
    /* Emission only reads the graph that the plan has validated. */
    nl_h_custody_hold(entry);
    const bool emitted =
        copy_call_emit(output, &copy_calls, copy_calls.entry_function);
    nl_h_custody_release(entry);
    result =
        emitted && fflush(output) == 0
            ? 0
            : report_error("V0-C-OUTPUT", "failed to emit Checked-C", path, 1);
    goto cleanup;

unsupported_contracts:
    result = report_unsupported(source, unit, context,
                                "contracts=assume needs qualified ordinary C17 "
                                "assertion lowering",
                                path);
    goto cleanup;

invalid_evidence:
    result = report_error("V0-C-EVIDENCE", "invalid checked entry evidence",
                          path, 1);
cleanup:
    export_calls_destroy(cycles, cycle_count);
    nl_checked_destroy(entry);
    if (reading->later && result > 1 &&
        reading->status != NL_CHECK_OUT_OF_MEMORY) {
        const int told = compile_told(
            path, source, unit, by_summaries, reading->told, library,
            check_only, assume_contracts, output, &reading->later);
        if (told >= 0)
            result = told;
    }
    nl_semantic_destroy(by_summaries);
    nl_syntax_tree_destroy(entry_tree);
    nl_parser_destroy(entry_parser);
    nl_source_destroy(entry_source);
    nl_semantic_destroy(context);
    nl_syntax_tree_destroy(unit);
    nl_parser_destroy(parser);
    return result;
}

/* The diagnostics of one reading. They stay in memory, because an output
 * failure can be the thing to report. */
typedef struct {
    FILE *stream;
    char *text;
    size_t length;
} DiagnosticStage;

static bool open_stage(DiagnosticStage *stage)
{
    return (stage->stream = open_memstream(&stage->text, &stage->length));
}

/* Writes the text to the stream, if there is one, and ends the stage. */
static bool close_stage(DiagnosticStage *stage, FILE *stream)
{
    if (!stage->stream)
        return true;
    bool ok = fclose(stage->stream) == 0;
    stage->stream = NULL;
    if (ok && stream)
        ok = fwrite(stage->text, 1, stage->length, stream) == stage->length;
    free(stage->text);
    return ok;
}

/* An entry can be refused where every definition passes by the summaries. The
 * check with the bodies then tells the place in them. An audit walks every
 * body, and some prove less than the summaries. So the answer is what the check
 * without the audit says. */
static int compile_unit(const char *path, const NLSource *source,
                        bool check_only, FILE *output,
                        const ExportLibrary *library, bool assume_contracts,
                        FILE *stream, NLRefusal *refusal, FILE *audit,
                        FILE *definition_trace)
{
    enum {
        CHECK_REFUSED = 3,
        SUMMARY_DENIED = 5
    };
    UnitReading reading = {.source = source,
                           .definition_trace = definition_trace};
    DiagnosticStage stage = {0};
    int result;
    if (!open_stage(&stage))
        return report_error("V0-C-OUTPUT", "cannot stage diagnostics", path, 1);
    if (audit && !(reading.summaries = nl_summaries_create(true))) {
        (void)close_stage(&stage, NULL);
        return report_error("SUMMARY-AUDIT", "out of memory", path, 1);
    }
    NLSummaries *const audited = reading.summaries;
    kept_source = source;
    for (;;) {
        *refusal = (NLRefusal){0};
        diagnostics = stage.stream;
        kept_refusal = refusal;
        result = compile_v0_reading(path, check_only, output, library,
                                    assume_contracts, &reading);
        diagnostics = NULL;
        kept_refusal = NULL;
        if (result != CHECK_REFUSED ||
            (!reading.defined && !reading.summaries) ||
            reading.status == NL_CHECK_OUT_OF_MEMORY || reading.with_bodies ||
            (audited && !reading.summaries) || !close_stage(&stage, NULL) ||
            !open_stage(&stage))
            break;
        nl_summaries_destroy(reading.told);
        free(reading.promises.items);
        reading = (UnitReading){.source = source,
                                .with_bodies = !audited,
                                .definition_trace = definition_trace};
    }
    if (!close_stage(&stage, result ? stream : NULL))
        result = 1;
    /* A changed copy has no stream, and tells nothing of its own. */
    if (!result && stream)
        (void)nl_unentered_arms_render(stream, source, &reading.unentered);
    if (audited) {
        size_t wrong;
        if (!nl_summaries_render(audited, !result, audit, &wrong))
            result = report_error("SUMMARY-AUDIT", "cannot tell the result",
                                  path, 1);
        else if (wrong)
            result = SUMMARY_DENIED;
    }
    nl_summaries_destroy(audited);
    nl_summaries_destroy(reading.told);
    free(reading.promises.items);
    return result;
}

typedef struct {
    const char *path;
    bool assume_contracts;
} CopyCheck;

/* A copy only gives findings. Its result does not reach the caller of the
 * compiler. */
static NLRecheck check_copy(void *context, const NLSource *copy, NLRefusal *out)
{
    const CopyCheck *const check = context;
    const int result =
        compile_unit(check->path, copy, true, NULL, NULL,
                     check->assume_contracts, NULL, out, NULL, NULL);
    return result == 0 ? NL_RECHECK_ACCEPTED
           : result == 3 && out->diagnostic.diagnostic.code ? NL_RECHECK_REFUSED
                                                            : NL_RECHECK_FAILED;
}

/* The verdict is known. The search runs in a process of its own: it cannot
 * change the verdict, and a check that takes too long can be stopped. */
static void show_more(const NLSource *source, const NLRefusal *refusal,
                      CopyCheck *check)
{
    enum {
        SECONDS = 9
    };
    int status = 0;
    fflush(NULL);
    const pid_t child = fork();
    if (child == 0) {
        /* The caller may have started the compiler with the signal ignored or
         * blocked. */
        sigset_t alarms;
        (void)sigemptyset(&alarms);
        (void)sigaddset(&alarms, SIGALRM);
        (void)signal(SIGALRM, SIG_DFL);
        (void)sigprocmask(SIG_UNBLOCK, &alarms, NULL);
        alarm(SECONDS);
        nl_diagnose_more(stderr, source, refusal, findings, check_copy, check);
        fflush(stderr);
        _exit(0);
    }
    if (child > 0)
        while (waitpid(child, &status, 0) < 0 && errno == EINTR)
            ;
    if (child < 0 || status != 0)
        fprintf(stderr, "note: the search for more refusals stopped here%s\n",
                child > 0 && WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM
                    ? ", because it took too long"
                    : ", because of a failure in the compiler");
}

static void show_check_notes(const char *path, const NLSource *source,
                             const NLRefusal *refusal, bool assume_contracts)
{
    nl_diagnose_arithmetic_hint(stderr, source, refusal);
    if (findings == 1) {
        nl_diagnose_first(stderr, source, refusal);
    } else if (refusal->diagnostic.diagnostic.code) {
        CopyCheck check = {path, assume_contracts};
        show_more(source, refusal, &check);
    }
}

static int compile_v0_to_with_contracts(const char *path, bool check_only,
                                        FILE *output,
                                        const ExportLibrary *library,
                                        bool assume_contracts,
                                        FILE *definition_trace)
{
    NLSource *source = NULL;
    NLRefusal refusal = {0};
    if (nl_source_load(path, &source) != NL_SOURCE_OK)
        return report_error("V0-SOURCE-IO", "cannot read source", path, 1);
    const int result = compile_unit(path, source, check_only, output, library,
                                    assume_contracts, stderr, &refusal, NULL,
                                    definition_trace);
    if (result == 3)
        show_check_notes(path, source, &refusal, assume_contracts);
    nl_source_destroy(source);
    return result;
}

#include "assurance_internal.h"

static int audit_summaries(const char *path, bool assured,
                           bool assume_contracts)
{
    NLSource *source = NULL;
    NLRefusal refusal = {0};
    if (nl_source_load(path, &source) != NL_SOURCE_OK)
        return report_error("V0-SOURCE-IO", "cannot read source", path, 1);
    int result = compile_unit(path, source, true, stdout, NULL,
                              assume_contracts, stderr, &refusal, stdout, NULL);
    if (assured && result == 0 &&
        !assurance_render(stdout, source, assume_contracts))
        result =
            report_error("ASSURANCE", "cannot tell what was checked", path, 1);
    nl_source_destroy(source);
    return fflush(stdout) == 0 ? result : 1;
}

static int compile_v0_with_contracts(const char *path, bool check_only,
                                     bool assume_contracts)
{
    if (check_only)
        return compile_v0_to_with_contracts(path, true, stdout, NULL, false,
                                            NULL);

    /* Checked output can fail after a renderer has generated a prefix. The
     * named-output path already stages it in a sibling file. Stage stdout
     * too and publish only after admission, emission and flush succeed. */
    FILE *stage = tmpfile();
    if (!stage)
        return report_error("V0-C-OUTPUT", "cannot stage Checked-C", path, 1);
    int result = compile_v0_to_with_contracts(path, false, stage, NULL,
                                              assume_contracts, NULL);
    if (result == 0) {
        char buffer[8192];
        size_t count;
        bool published = fseek(stage, 0, SEEK_SET) == 0;
        while (published && (count = fread(buffer, 1, sizeof(buffer), stage)))
            published = fwrite(buffer, 1, count, stdout) == count;
        if (!published || ferror(stage) || fflush(stdout) != 0)
            result = report_error("V0-C-OUTPUT", "failed to publish Checked-C",
                                  path, 1);
    }
    if (fclose(stage) != 0 && result == 0)
        result = report_error("V0-C-OUTPUT", "cannot close Checked-C staging",
                              path, 1);
    return result;
}

static int compile_v0(const char *path, bool check_only)
{
    return compile_v0_with_contracts(path, check_only, false);
}

static int fix_source(const char *path)
{
    NLSource *source = NULL;
    if (nl_source_load(path, &source) != NL_SOURCE_OK)
        return report_error("V0-SOURCE-IO", "cannot read source", path, 1);
    CopyCheck check = {.path = path};
    const NLRecheck result =
        nl_fix_source(stdout, stderr, source, check_copy, &check);
    int status;
    if (result == NL_RECHECK_REFUSED) {
        NLRefusal refusal = {0};
        status = compile_unit(path, source, true, NULL, NULL, false, stderr,
                              &refusal, NULL, NULL);
        if (status == 3)
            show_check_notes(path, source, &refusal, false);
    } else if (result == NL_RECHECK_ACCEPTED) {
        status = 0;
    } else {
        status =
            report_error("V0-SOURCE-FIX",
                         "cannot verify or write corrected source", path, 1);
    }
    nl_source_destroy(source);
    return status;
}

/* Local POSIX files only. The compiler never changes cwd. Parent resolution
 * is fixed before staging; hostile concurrent path mutation is not supported.
 * Final symlinks/special files and every source inode alias are refused. */
static bool output_target_safe(const char *target, const char *source)
{
    struct stat input, destination;
    if (stat(source, &input) != 0 || !S_ISREG(input.st_mode))
        return false;
    if (lstat(target, &destination) != 0)
        return errno == ENOENT;
    return S_ISREG(destination.st_mode) &&
           (input.st_dev != destination.st_dev ||
            input.st_ino != destination.st_ino);
}

/* A named output appears only after everything was written to its sibling. */
typedef struct {
    char *target, *temporary;
    FILE *stream;
    bool created;
} StagedOutput;

static bool staged_open(StagedOutput *staged, const char *output,
                        const char *source)
{
    char *directory = NULL, *parent = NULL;
    int fd = -1;
    bool ok = false;
    const char *slash = strrchr(output, '/');
    const char *leaf = slash ? slash + 1 : output;
    if (*leaf == '\0' || strcmp(leaf, ".") == 0 || strcmp(leaf, "..") == 0)
        goto done;
    directory = strdup(output);
    if (directory == NULL)
        goto done;
    if (slash == NULL) {
        directory[0] = '.';
        directory[1] = '\0';
    } else {
        directory[slash - output + (slash == output)] = '\0';
    }
    parent = realpath(directory, NULL);
    if (parent == NULL)
        goto done;
    size_t length = strlen(parent), name_length = strlen(leaf);
    if (name_length > SIZE_MAX - sizeof("/.tmp.XXXXXX") ||
        length > SIZE_MAX - name_length - sizeof("/.tmp.XXXXXX"))
        goto done;
    staged->target = malloc(length + name_length + 2);
    staged->temporary = malloc(length + name_length + sizeof("/.tmp.XXXXXX"));
    if (staged->target == NULL || staged->temporary == NULL)
        goto done;
    memcpy(staged->target, parent, length);
    if (staged->target[length - 1] != '/')
        staged->target[length++] = '/';
    memcpy(staged->target + length, leaf, name_length + 1);
    if (!output_target_safe(staged->target, source))
        goto done;
    strcpy(staged->temporary, staged->target);
    strcat(staged->temporary, ".tmp.XXXXXX");
    /* exclusive, unpredictable, mode0600 sibling */
    fd = mkstemp(staged->temporary);
    if (fd < 0)
        goto done;
    staged->created = true;
    staged->stream = fdopen(fd, "wb");
    if (staged->stream == NULL)
        goto done;
    fd = -1; /* stream owns the descriptor */
    ok = true;
done:
    if (fd >= 0)
        (void)close(fd);
    free(parent);
    free(directory);
    return ok;
}

static bool staged_close(StagedOutput *staged)
{
    FILE *const stream = staged->stream;
    staged->stream = NULL;
    return fclose(stream) == 0;
}

static bool staged_publish(StagedOutput *staged, const char *source)
{
    if (!output_target_safe(staged->target, source) ||
        rename(staged->temporary, staged->target) != 0)
        return false;
    staged->created = false;
    return true;
}

static int staged_destroy(StagedOutput *staged, int result)
{
    if (staged->stream != NULL)
        (void)fclose(staged->stream);
    if (staged->created && unlink(staged->temporary) != 0)
        result = report_error("V0-C-FILE-CLEANUP",
                              "cannot remove temporary C17 output",
                              staged->temporary, 1);
    free(staged->temporary);
    free(staged->target);
    return result;
}

static int emit_c17_to_with_contracts(const char *output, const char *source,
                                      bool assume_contracts)
{
    StagedOutput staged = {0};
    int result = 1;
    bool ok = staged_open(&staged, output, source);
    if (ok) {
        result = compile_v0_to_with_contracts(source, false, staged.stream,
                                              NULL, assume_contracts, NULL);
        ok = staged_close(&staged) || result != 0;
        if (ok && result == 0)
            ok = staged_publish(&staged, source);
    }
    if (!ok)
        result = report_error(
            "V0-C-FILE", "cannot safely write named C17 output", output, 1);
    return staged_destroy(&staged, result);
}

/* The leaf name of the output also stands in an include line and in a macro. */
static bool library_name_safe(const char *name)
{
    static const char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                  "abcdefghijklmnopqrstuvwxyz0123456789_-.";
    return *name && *name != '.' && name[strspn(name, allowed)] == '\0';
}

/* Writes OUTPUT.c and OUTPUT.h, and OUTPUT_extern.c for calls of C. */
static int emit_c_library(const char *output, const char *source,
                          const char *const *headers, size_t header_count,
                          bool assume_contracts, bool mapped)
{
    const char *const suffixes[] = {
        ".c", ".h", header_count ? "_extern.c" : "_map.jsonl", "_map.jsonl"};
    StagedOutput staged[4] = {{0}};
    const size_t files = 2 + (header_count != 0) + (mapped != 0);
    const char *const slash = strrchr(output, '/');
    const size_t length = strlen(output);
    char *const path = malloc(length + sizeof("_map.jsonl"));
    int result = 1;
    bool ok = path != NULL && library_name_safe(slash ? slash + 1 : output);
    for (size_t i = 0; ok && i < files; ++i) {
        memcpy(path, output, length);
        strcpy(path + length, suffixes[i]);
        ok = staged_open(&staged[i], path, source);
    }
    if (ok) {
        const ExportLibrary library = {
            .source = staged[0].stream,
            .header = staged[1].stream,
            .foreign = header_count ? staged[2].stream : NULL,
            .name = slash ? slash + 1 : output,
            .headers = headers,
            .header_count = header_count};
        c17_map.out = mapped ? staged[files - 1].stream : NULL;
        result = compile_v0_to_with_contracts(source, false, NULL, &library,
                                              assume_contracts, NULL);
        c17_map.out = NULL;
        bool closed = true;
        for (size_t i = 0; i < files; ++i)
            closed = staged_close(&staged[i]) && closed;
        ok = closed || result != 0;
        for (size_t i = 0; ok && result == 0 && i < files; ++i)
            ok = staged_publish(&staged[i], source);
    }
    if (!ok)
        result = report_error("V0-C-FILE", "cannot safely write the C library",
                              output, 1);
    free(path);
    for (size_t i = 0; i < files; ++i)
        result = staged_destroy(&staged[i], result);
    return result;
}

static int emit_c17_to(const char *output, const char *source)
{
    return emit_c17_to_with_contracts(output, source, false);
}

int main(int argc, char **argv)
{
    bool explicit_contracts = false, assume_contracts = false;
    /* Embedded callers may supply exactly argc slots. Keep that vector intact.
     */
    const char *arguments[4] = {NULL};
    enum {
        MAX_C_HEADERS = 32
    };
    const char *headers[MAX_C_HEADERS];
    size_t header_count = 0;
    bool mapped = false;
    int positional = 1;
    for (int i = 1; i < argc; ++i) {
        static const char option[] = "--contracts=";
        if (strcmp(argv[i], "--c-header") == 0) {
            if (++i == argc || header_count == MAX_C_HEADERS || !*argv[i] ||
                strpbrk(argv[i], "\"\\\n\r"))
                return report_error("P0-CLI-C-HEADER",
                                    "expected the name of a C header",
                                    i < argc ? argv[i] : "--c-header", 2);
            headers[header_count++] = argv[i];
            continue;
        }
        if (strcmp(argv[i], "--c-map") == 0) {
            mapped = true;
            continue;
        }
        if (strcmp(argv[i], "--errors=some") == 0 ||
            strcmp(argv[i], "--errors=one") == 0) {
            findings = argv[i][9] == 's' ? 5 : 1;
            continue;
        }
        if (strncmp(argv[i], option, sizeof(option) - 1) != 0) {
            if (positional < 4)
                arguments[positional] = argv[i];
            ++positional;
            continue;
        }
        const char *mode = argv[i] + sizeof(option) - 1;
        const bool assume = strcmp(mode, "assume") == 0;
        if (!assume && strcmp(mode, "check") != 0)
            return report_error("P0-CLI-CONTRACTS",
                                "expected contracts=check or contracts=assume",
                                argv[i], 2);
        if (explicit_contracts && assume != assume_contracts)
            return report_error("P0-CLI-CONTRACTS",
                                "conflicting contracts modes", argv[i], 2);
        explicit_contracts = true;
        assume_contracts = assume;
    }
    argc = positional;
    if (header_count &&
        (argc != 4 || strcmp(arguments[1], "--emit-c-library") != 0))
        return report_error("P0-CLI-C-HEADER",
                            "--c-header needs --emit-c-library", headers[0], 2);
    if (mapped && (argc != 4 || strcmp(arguments[1], "--emit-c-library") != 0))
        return report_error("P0-CLI-C-MAP", "--c-map needs --emit-c-library",
                            "--c-map", 2);
    if (explicit_contracts && argc == 1)
        return report_error("P0-CLI-ARGUMENT", "contracts mode needs a source",
                            "use --help", 2);
    if (argc == 1 || (argc == 2 && strcmp(arguments[1], "--help") == 0)) {
        return fputs(help, stdout) >= 0 && fflush(stdout) == 0 ? 0 : 1;
    }
    if (argc == 3 && strcmp(arguments[1], "--check") == 0 &&
        arguments[2][0] != '-') {
        return compile_v0(arguments[2], true);
    }
    if (argc == 3 && strcmp(arguments[1], "--fix") == 0 &&
        arguments[2][0] != '-')
        return fix_source(arguments[2]);
    if (argc == 3 && strcmp(arguments[1], "--trace-definition-proofs") == 0 &&
        arguments[2][0] != '-') {
        const int result = compile_v0_to_with_contracts(
            arguments[2], true, stdout, NULL, false, stdout);
        return fflush(stdout) == 0 && !ferror(stdout) ? result : 1;
    }
    if (argc == 3 && strcmp(arguments[1], "--audit-summaries") == 0 &&
        arguments[2][0] != '-')
        return audit_summaries(arguments[2], false, false);
    if (argc == 3 && strcmp(arguments[1], "--assurance") == 0 &&
        arguments[2][0] != '-')
        return audit_summaries(arguments[2], true, assume_contracts);
    if (argc == 4 && strcmp(arguments[1], "--emit-c17-to") == 0 &&
        arguments[2][0] != '-' && arguments[3][0] != '-') {
        return assume_contracts ? emit_c17_to_with_contracts(arguments[2],
                                                             arguments[3], true)
                                : emit_c17_to(arguments[2], arguments[3]);
    }
    if (argc == 4 && strcmp(arguments[1], "--emit-c-library") == 0 &&
        arguments[2][0] != '-' && arguments[2][0] != '\0' &&
        arguments[3][0] != '-')
        return emit_c_library(arguments[2], arguments[3], headers, header_count,
                              assume_contracts, mapped);
    if (argc > 1 && strcmp(arguments[1], "--experimental-c17-u8-export") == 0)
        return report_error("P0-CLI-OPTION",
                            "this option is gone: write export(c) before the "
                            "function and use --emit-c-library",
                            arguments[1], 2);
    if (argc != 2) {
        return report_error("P0-CLI-ARGUMENT", "expected exactly one argument",
                            "use --help for usage", 2);
    }
    if (strcmp(arguments[1], "--version") == 0) {
        return fputs("newlangc " NEWLANG_VERSION "\n", stdout) >= 0 &&
                       fflush(stdout) == 0
                   ? 0
                   : 1;
    }
    if (arguments[1][0] == '-') {
        return report_error("P0-CLI-OPTION", "unknown option", arguments[1], 2);
    }
    return assume_contracts
               ? compile_v0_with_contracts(arguments[1], false, true)
               : compile_v0(arguments[1], false);
}
