#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include "diagnose.h"
#include "newlang/parser.h"
#include "syntax_internal.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_CHECKS = 256,  /* of copies, for one unit */
    MAX_DOUBTFUL = 64, /* names */
    MAX_FINDINGS = 128,
    MAX_SHOWN_CODE = 64
};

/* ---- repairs ---- */

static char *formatted(const char *format, va_list arguments)
{
    va_list again;
    va_copy(again, arguments);
    const int length = vsnprintf(NULL, 0, format, again);
    va_end(again);
    char *const text = length < 0 ? NULL : malloc((size_t)length + 1);
    if (text)
        (void)vsnprintf(text, (size_t)length + 1, format, arguments);
    return text;
}

static void add_edit(NLRepair *repair, NLEdit *edits, size_t *count,
                     NLSourceSpan at, char *text)
{
    if (!text || *count == NL_REPAIR_EDITS) {
        repair->failed = true;
        free(text);
        return;
    }
    edits[(*count)++] = (NLEdit){at, text};
}

void nl_repair_edit(NLRepair *repair, NLSourceSpan at, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    add_edit(repair, repair->edits, &repair->edit_count, at,
             formatted(format, arguments));
    va_end(arguments);
}

NLFix *nl_repair_fix(NLRepair *repair, NLFixKind kind, NLFixTrust trust,
                     const char *format, ...)
{
    if (repair->fix_count == NL_REPAIR_FIXES) {
        repair->failed = true;
        return NULL;
    }
    va_list arguments;
    va_start(arguments, format);
    NLFix *const fix = &repair->fixes[repair->fix_count++];
    *fix = (NLFix){
        .kind = kind, .trust = trust, .words = formatted(format, arguments)};
    va_end(arguments);
    repair->failed |= !fix->words;
    return fix;
}

void nl_fix_edit(NLRepair *repair, NLSourceSpan at, const char *format, ...)
{
    if (!repair->fix_count)
        return;
    NLFix *const fix = &repair->fixes[repair->fix_count - 1];
    va_list arguments;
    va_start(arguments, format);
    add_edit(repair, fix->edits, &fix->edit_count, at,
             formatted(format, arguments));
    va_end(arguments);
}

void nl_repair_clear(NLRepair *repair)
{
    for (size_t i = 0; i < repair->edit_count; ++i)
        free(repair->edits[i].text);
    for (size_t i = 0; i < repair->fix_count; ++i) {
        for (size_t k = 0; k < repair->fixes[i].edit_count; ++k)
            free(repair->fixes[i].edits[k].text);
        free(repair->fixes[i].words);
    }
    *repair = (NLRepair){0};
}

static bool word_byte(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}

bool nl_has_word(const char *text, size_t length, const char *word,
                 size_t word_length)
{
    for (size_t i = 0; word_length && i + word_length <= length; ++i)
        if (!memcmp(text + i, word, word_length) &&
            (!i || !word_byte(text[i - 1])) &&
            (i + word_length == length || !word_byte(text[i + word_length])))
            return true;
    return false;
}

/* ---- copies ---- */

/* `origin` has the place of each byte in the source. An inserted byte has
 * none. INSERTED is one of the last edits, and EARLIER one of those before. */
#define INSERTED SIZE_MAX
#define EARLIER (SIZE_MAX - 1)

typedef struct {
    char *text;
    size_t *origin;
    size_t length;
} Copy;

static void copy_free(Copy *copy)
{
    free(copy->text);
    free(copy->origin);
    *copy = (Copy){0};
}

static bool copy_make(Copy *copy, size_t length)
{
    copy->length = length;
    copy->text = malloc(length + 1);
    copy->origin = malloc((length + 1) * sizeof(*copy->origin));
    if (copy->text && copy->origin)
        return true;
    copy_free(copy);
    return false;
}

static int edit_order(const void *a, const void *b)
{
    const NLEdit *const x = a, *const y = b;
    return x->at.start_byte < y->at.start_byte   ? -1
           : x->at.start_byte > y->at.start_byte ? 1
           : x->at.end_byte < y->at.end_byte ? -1
                                             : x->at.end_byte > y->at.end_byte;
}

/* False when the edits do not fit the copy, or without memory. */
static bool copy_edited(const Copy *from, const NLEdit *edits, size_t count,
                        Copy *out)
{
    NLEdit sorted[NL_REPAIR_EDITS];
    if (!count || count > NL_REPAIR_EDITS)
        return false;
    memcpy(sorted, edits, count * sizeof(*edits));
    qsort(sorted, count, sizeof(*sorted), edit_order);
    size_t length = from->length, done = 0;
    for (size_t i = 0; i < count; ++i) {
        const NLSourceSpan at = sorted[i].at;
        if (at.start_byte < done || at.end_byte < at.start_byte ||
            at.end_byte > from->length)
            return false;
        length += strlen(sorted[i].text);
        length -= at.end_byte - at.start_byte;
        done = at.end_byte;
    }
    if (!copy_make(out, length))
        return false;
    size_t read = 0, write = 0;
    for (size_t i = 0; i <= count; ++i) {
        const size_t stop = i < count ? sorted[i].at.start_byte : from->length;
        for (; read < stop; ++read) {
            const size_t origin = from->origin[read];
            out->text[write] = from->text[read];
            out->origin[write++] = origin == INSERTED ? EARLIER : origin;
        }
        if (i == count)
            break;
        for (const char *c = sorted[i].text; *c; ++c) {
            out->text[write] = *c;
            out->origin[write++] = INSERTED;
        }
        read = sorted[i].at.end_byte;
    }
    out->text[write] = '\0';
    out->origin[write] = from->origin[from->length];
    return true;
}

/* The same place in the source. False when an edit wrote a part of it. */
static bool original_span(const Copy *copy, NLSourceSpan at, NLSourceSpan *out)
{
    if (at.start_byte > at.end_byte || at.end_byte > copy->length)
        return false;
    const size_t last =
        at.end_byte > at.start_byte ? at.end_byte - 1 : at.start_byte;
    const size_t start = copy->origin[at.start_byte], end = copy->origin[last];
    if (start >= EARLIER || end >= EARLIER || end < start)
        return false;
    *out = (NLSourceSpan){start, end + (at.end_byte > at.start_byte)};
    return true;
}

bool nl_original_byte(const NLRefusal *refusal, size_t at)
{
    return at < refusal->length && refusal->origin[at] < EARLIER;
}

/* `origin` has one entry more than the text: the end of the source. */
NLSourceSpan nl_original_place(const NLRefusal *refusal, NLSourceSpan at)
{
    const size_t *const origin = refusal->origin;
    NLSourceSpan place = {0, 0};
    size_t start = at.start_byte, end = at.end_byte;
    if (origin[start] < EARLIER) {
        place.start_byte = origin[start];
    } else {
        while (start && origin[start - 1] >= EARLIER)
            --start;
        place.start_byte = start ? origin[start - 1] + 1 : 0;
    }
    if (end && origin[end - 1] < EARLIER) {
        place.end_byte = origin[end - 1] + 1;
    } else {
        while (origin[end] >= EARLIER)
            ++end;
        place.end_byte = origin[end];
    }
    if (place.end_byte < place.start_byte)
        place.end_byte = place.start_byte;
    return place;
}

static bool last_edit(const Copy *copy, NLSourceSpan at)
{
    for (size_t i = at.start_byte; i < at.end_byte && i < copy->length; ++i)
        if (copy->origin[i] == INSERTED)
            return true;
    return at.start_byte >= copy->length ||
           copy->origin[at.start_byte] == INSERTED;
}

/* ---- the loop ---- */

typedef struct {
    NLSourceSpan at; /* in the source */
    const char *code;
    size_t function; /* the start of its name in the source, or INSERTED */
    bool stray;      /* in the text of an earlier edit; it is never shown */
    bool again;      /* it has been shown */
} Finding;

typedef struct {
    size_t function;
    size_t shown;
    bool assumed; /* a condition of it was assumed */
    bool guess;   /* one of them may have changed what it means */
    bool left;    /* its body was replaced */
} Function;

typedef struct {
    FILE *stream;
    const NLSource *source;
    const char *text; /* of the source */
    size_t each, checks;
    NLRechecker *recheck;
    void *context;
    Copy copy;
    Finding findings[MAX_FINDINGS];
    size_t finding_count;
    Function functions[MAX_FINDINGS];
    size_t function_count;
    /* Types that the copy declares because the source does not. Nobody knows
     * what they are, so nothing is said about a function that has to do with
     * one. */
    char invented[8][64];
    size_t invented_count;
    bool stopped; /* too many checks */
    bool endless; /* a body never ends now, and a loan has to end */
} More;

static NLSyntaxTree *parse_copy(const NLRefusal *refusal, NLSource **source)
{
    NLParser *parser = NULL;
    NLSyntaxTree *tree = NULL;
    NLParseDiagnostic ignored = {0};
    if (nl_source_create(refusal->text, refusal->length, "copy", source) !=
        NL_SOURCE_OK)
        return NULL;
    if (nl_parser_create(*source, &parser) == NL_PARSE_OK &&
        nl_parser_parse_function_unit(parser, &tree, &ignored) != NL_PARSE_OK)
        tree = NULL;
    nl_parser_destroy(parser);
    return tree;
}

typedef struct {
    bool found;
    NLSourceSpan name, body;      /* in the copy; the body with its braces */
    char *result;                 /* owned; the text of the result type */
    char *arguments, *parameters; /* owned */
    bool doubtful;                /* it has to do with an invented type */
} Definition;

static char *text_of(const NLRefusal *r, NLSourceSpan at)
{
    const size_t length = at.end_byte - at.start_byte;
    char *const text = malloc(length + 1);
    if (text) {
        memcpy(text, r->text + at.start_byte, length);
        text[length] = '\0';
    }
    return text;
}

static char *joined(char *left, const char *between, const char *right)
{
    const size_t length =
        left && right ? strlen(left) + strlen(between) + strlen(right) + 1 : 0;
    char *const text = length ? malloc(length) : NULL;
    if (text)
        (void)snprintf(text, length, "%s%s%s", left, between, right);
    free(left);
    return text;
}

static void definition_free(Definition *d)
{
    free(d->result);
    free(d->arguments);
    free(d->parameters);
    *d = (Definition){0};
}

/* Without a tree, the names of the functions are found by their words. */
static NLSourceSpan word_definition(const NLRefusal *r)
{
    NLSourceSpan name = {0};
    for (size_t i = 0; i + 3 < r->length && i <= r->diagnostic.span.start_byte;
         ++i) {
        const char *const at = r->text + i;
        if (memcmp(at, "fn ", 3) || (i && at[-1] != ' ' && at[-1] != '\n'))
            continue;
        size_t end = i + 3;
        while (end < r->length && strchr("( <\n", r->text[end]) == NULL)
            ++end;
        name = (NLSourceSpan){i + 3, end};
    }
    return name;
}

/* The part of a declaration that says something about its name. */
static bool declaration(const NLSyntaxView *v, NLSourceSpan *name,
                        NLSourceSpan *part)
{
    *part = v->span;
    if (v->kind == NL_SYNTAX_FUNCTION) {
        *name = v->data.function.name;
        if (v->data.function.body)
            part->end_byte = v->data.function.body->view.span.start_byte;
    } else if (v->kind == NL_SYNTAX_SUM_DECLARATION)
        *name = v->data.sum_declaration.name;
    else if (v->kind == NL_SYNTAX_AVS_STRUCT)
        *name = v->data.avs_struct.name;
    else
        return false;
    return true;
}

static bool part_has(const NLRefusal *r, NLSourceSpan part, const char *word,
                     size_t length)
{
    return nl_has_word(r->text + part.start_byte,
                       part.end_byte - part.start_byte, word, length);
}

static bool doubtful(const More *more, const NLRefusal *r,
                     const NLSyntaxTree *tree, NLSourceSpan function)
{
    struct {
        const char *text;
        size_t length;
    } names[MAX_DOUBTFUL];
    size_t count = 0, known = 0;
    for (; count < more->invented_count; ++count) {
        names[count].text = more->invented[count];
        names[count].length = strlen(more->invented[count]);
    }
    /* What says something about a doubtful name is doubtful too. */
    while (known != count) {
        known = count;
        for (const NLSyntaxNode *n = tree->nodes; n; n = n->owned_next) {
            NLSourceSpan name, part;
            if (!declaration(&n->view, &name, &part))
                continue;
            bool doubt = false, old = false;
            for (size_t i = 0; i < count; ++i) {
                old |= names[i].text == r->text + name.start_byte;
                doubt |= part_has(r, part, names[i].text, names[i].length);
            }
            if (doubt && !old && count < MAX_DOUBTFUL) {
                names[count].text = r->text + name.start_byte;
                names[count++].length = name.end_byte - name.start_byte;
            }
        }
    }
    for (size_t i = 0; i < count; ++i)
        if (part_has(r, function, names[i].text, names[i].length))
            return true;
    return false;
}

static Definition definition_around(const More *more, const NLRefusal *r)
{
    Definition d = {0};
    NLSource *source = NULL;
    NLSyntaxTree *const tree = r->parsed ? parse_copy(r, &source) : NULL;
    if (!tree) {
        d.name = word_definition(r);
        d.found = d.name.end_byte > d.name.start_byte;
        nl_source_destroy(source);
        return d;
    }
    const size_t at = r->diagnostic.span.start_byte;
    for (const NLSyntaxNode *n = tree->nodes; n; n = n->owned_next) {
        if (n->view.kind != NL_SYNTAX_FUNCTION || !n->view.data.function.body)
            continue;
        const NLSourceSpan body = n->view.data.function.body->view.span;
        if (at < n->view.span.start_byte || at >= body.end_byte)
            continue;
        d.found = true;
        d.doubtful = doubtful(more, r, tree, n->view.span);
        d.name = n->view.data.function.name;
        d.body = body;
        d.result = text_of(r, n->view.data.function.result->view.span);
        d.arguments = calloc(1, 1);
        d.parameters = calloc(1, 1);
        for (const NLSyntaxNode *p = n->view.data.function.parameters;
             p && d.arguments && d.parameters; p = p->argument_next) {
            char *const name = text_of(r, p->view.data.parameter.name);
            char *const type =
                text_of(r, p->view.data.parameter.type->view.span);
            const char *const comma = *d.arguments ? ", " : "";
            d.arguments = joined(d.arguments, comma, name);
            d.parameters = joined(d.parameters, comma, name);
            d.parameters = joined(d.parameters, ": ", type);
            free(name);
            free(type);
        }
        break;
    }
    nl_syntax_tree_destroy(tree);
    nl_source_destroy(source);
    return d;
}

static Function *function_at(More *more, size_t start)
{
    for (size_t i = 0; i < more->function_count; ++i)
        if (more->functions[i].function == start)
            return &more->functions[i];
    if (more->function_count == MAX_FINDINGS)
        return NULL;
    more->functions[more->function_count] = (Function){.function = start};
    return &more->functions[more->function_count++];
}

static bool same_place(const Finding *a, const Finding *b)
{
    return a->at.start_byte == b->at.start_byte &&
           a->at.end_byte == b->at.end_byte && !strcmp(a->code, b->code);
}

static bool listed(const More *more, const Finding *finding)
{
    for (size_t i = 0; i < more->finding_count; ++i)
        if (same_place(&more->findings[i], finding))
            return true;
    return false;
}

static bool proof_code(const NLRefusal *r)
{
    return !strcmp(r->diagnostic.diagnostic.category, "precision");
}

/* Only words and texts to write. The first line of the diagnostic stays that
 * of a check that stops there. */
static bool show_fixes(FILE *stream, const NLRepair *r)
{
    static const char *const trust[] = {"fix: ", "likely fix: ", ""};
    for (size_t i = 0; i < r->fix_count; ++i) {
        const NLFix *const fix = &r->fixes[i];
        if (fprintf(stream, "note: %s%s\n", trust[fix->trust], fix->words) < 0)
            return false;
    }
    return true;
}

static bool show(const More *more, const NLRefusal *refusal,
                 const Finding *finding, bool assumed)
{
    NLCheckDiagnostic diagnostic = refusal->diagnostic;
    NLDiagnosticPath path = {0};
    diagnostic.span = finding->at;
    for (size_t i = 0; i < refusal->path.count; ++i)
        if (original_span(&more->copy, refusal->path.spans[i],
                          &path.spans[path.count]))
            ++path.count;
    if (path.count != refusal->path.count)
        path.count = 0;
    return nl_check_diagnostic_render_with_path(more->stream, more->source,
                                                &diagnostic, &path) &&
           (!assumed ||
            fputs("note: found after assuming the earlier conditions of this "
                  "function\n",
                  more->stream) >= 0);
}

typedef enum {
    STEP_ACCEPTED, /* the copy passes: every finding is shown */
    STEP_NEXT,     /* another place is refused */
    STEP_SAME,     /* the candidate did not help */
    STEP_STOP
} Step;

/* Checks the copy with these edits, and takes it when it goes further. */
static Step try_edits(More *more, const NLRefusal *before,
                      const Finding *finding, const NLEdit *edits, size_t count,
                      NLRefusal *after, Finding *next)
{
    Copy copy = {0};
    if (more->checks == MAX_CHECKS) {
        more->stopped = true;
        return STEP_STOP;
    }
    if (!copy_edited(&more->copy, edits, count, &copy))
        return STEP_SAME;
    NLSource *source = NULL;
    if (nl_source_create(copy.text, copy.length, nl_source_name(more->source),
                         &source) != NL_SOURCE_OK) {
        copy_free(&copy);
        return STEP_STOP;
    }
    ++more->checks;
    *after = (NLRefusal){0};
    const NLRecheck result = more->recheck(more->context, source, after);
    nl_source_destroy(source);
    Step step = result == NL_RECHECK_ACCEPTED ? STEP_ACCEPTED : STEP_SAME;
    if (result == NL_RECHECK_REFUSED && (after->parsed || !before->parsed)) {
        *next = (Finding){.code = after->diagnostic.diagnostic.code,
                          .function = INSERTED};
        if (original_span(&copy, after->diagnostic.span, &next->at)) {
            next->again = listed(more, next);
            if (!next->again || (finding->stray && !same_place(next, finding)))
                step = STEP_NEXT;
        } else if (!last_edit(&copy, after->diagnostic.span)) {
            /* While the text did not parse, nobody checked that edit. */
            next->stray = true;
            step = STEP_NEXT;
        }
    }
    if (step == STEP_SAME) {
        copy_free(&copy);
        return step;
    }
    copy_free(&more->copy);
    more->copy = copy;
    after->text = more->copy.text;
    after->length = more->copy.length;
    after->origin = more->copy.origin;
    after->source = more->text;
    return step;
}

/* The rest of the function is left out. A function of C that takes the same
 * arguments says nothing about its result, so what follows a call is still
 * checked. Types that C does not have need a body that never ends. */
static Step leave_function(More *more, const NLRefusal *before,
                           const Finding *finding, const Definition *d,
                           NLRefusal *after, Finding *next)
{
    const NLSourceSpan end = {before->length, before->length};
    Step step = STEP_SAME;
    if (!before->parsed || !d->found || !d->result || !d->arguments ||
        !d->parameters)
        return STEP_SAME;
    for (int form = 0; form < 3 && step == STEP_SAME; ++form) {
        NLRepair repair = {0};
        const bool plain = form == 1;
        if (plain && !*d->arguments)
            continue;
        if (form == 2) {
            nl_repair_edit(&repair, d->body, "%s",
                           "{ loop (left = usize(0)) { continue(left); } }");
        } else {
            nl_repair_edit(&repair, d->body, "{ left_out_%zu(%s) }",
                           more->checks, plain ? "" : d->arguments);
            nl_repair_edit(&repair, end,
                           "\nunchecked extern(c) fn left_out_%zu(%s) -> %s;\n",
                           more->checks, plain ? "" : d->parameters, d->result);
        }
        if (repair.failed)
            step = STEP_STOP;
        else
            step = try_edits(more, before, finding, repair.edits,
                             repair.edit_count, after, next);
        nl_repair_clear(&repair);
        more->endless |= form == 2 && step == STEP_NEXT;
    }
    return step;
}

/* One unknown type in a signature keeps every body from being checked. */
static Step declare_type(More *more, const NLRefusal *before,
                         const Finding *finding, NLRefusal *after,
                         Finding *next)
{
    const NLSourceSpan at = before->diagnostic.span;
    const size_t length = at.end_byte - at.start_byte;
    NLRepair repair = {0};
    if (strcmp(finding->code, "P3-UNKNOWN-TYPE") || !length ||
        length >= sizeof(more->invented[0]) ||
        more->invented_count ==
            sizeof(more->invented) / sizeof(*more->invented))
        return STEP_SAME;
    for (size_t i = at.start_byte; i < at.end_byte; ++i)
        if (!word_byte(before->text[i]))
            return STEP_SAME;
    char *const name = more->invented[more->invented_count];
    memcpy(name, before->text + at.start_byte, length);
    name[length] = '\0';
    nl_repair_edit(&repair, (NLSourceSpan){before->length, before->length},
                   "\nstruct %s { left_out: u8 }\n", name);
    const Step step = repair.failed
                          ? STEP_STOP
                          : try_edits(more, before, finding, repair.edits,
                                      repair.edit_count, after, next);
    more->invented_count += step == STEP_NEXT;
    nl_repair_clear(&repair);
    return step;
}

static NLRepairer *const repairers[] = {nl_diagnose_syntax, nl_diagnose_proof};

static bool copy_source(const NLSourceView *source, Copy *copy)
{
    if (!copy_make(copy, source->length))
        return false;
    if (source->length)
        memcpy(copy->text, source->bytes, source->length);
    copy->text[source->length] = '\0';
    for (size_t i = 0; i <= source->length; ++i)
        copy->origin[i] = i;
    return true;
}

void nl_diagnose_first(FILE *stream, const NLSource *source,
                       const NLRefusal *first)
{
    NLSourceView all;
    Copy copy = {0};
    const size_t length = nl_source_length(source);
    if (!first->diagnostic.diagnostic.code ||
        !nl_source_view(source, (NLSourceSpan){0, length}, &all) ||
        !copy_source(&all, &copy))
        return;
    NLRefusal refusal = *first;
    refusal.text = copy.text;
    refusal.length = copy.length;
    refusal.origin = copy.origin;
    refusal.source = copy.text;
    for (size_t i = 0; i < sizeof(repairers) / sizeof(*repairers); ++i) {
        NLRepair repair = {0};
        (void)repairers[i](&refusal, 0, &repair);
        const bool finished = repair.failed || repair.fix_count;
        if (!repair.failed && repair.fix_count)
            (void)show_fixes(stream, &repair);
        nl_repair_clear(&repair);
        if (finished)
            break;
    }
    copy_free(&copy);
}

static bool record_fix(FILE *stream, const NLSource *source,
                       const NLRefusal *refusal, const NLFix *fix)
{
    for (size_t edit = 0; edit < fix->edit_count; ++edit) {
        const size_t at =
            nl_original_place(refusal, fix->edits[edit].at).start_byte;
        size_t line = 1, column = 1;
        for (size_t i = 0; i < at; ++i) {
            if (refusal->source[i] == '\n') {
                ++line;
                column = 1;
            } else {
                ++column;
            }
        }
        if (fprintf(stream, "%s:%zu:%zu: note: applied %sspelling fix: %s\n",
                    nl_source_name(source), line, column,
                    fix->trust == NL_FIX_LIKELY ? "likely " : "",
                    fix->words) < 0)
            return false;
    }
    return true;
}

NLRecheck nl_fix_source(FILE *stream, FILE *notes, const NLSource *source,
                        NLRechecker *recheck, void *context)
{
    NLSourceView all;
    Copy text = {0};
    const size_t length = nl_source_length(source);
    if (!nl_source_view(source, (NLSourceSpan){0, length}, &all) ||
        !copy_source(&all, &text))
        return NL_RECHECK_FAILED;

    char *applied = NULL;
    size_t applied_length = 0;
    FILE *const report = open_memstream(&applied, &applied_length);
    if (!report) {
        copy_free(&text);
        return NL_RECHECK_FAILED;
    }

    NLRecheck result = NL_RECHECK_REFUSED;
    for (size_t attempt = 0; attempt < MAX_CHECKS; ++attempt) {
        NLSource *copy = NULL;
        if (nl_source_create(text.text, text.length, nl_source_name(source),
                             &copy) != NL_SOURCE_OK) {
            result = NL_RECHECK_FAILED;
            break;
        }
        NLRefusal refusal = {0};
        result = recheck(context, copy, &refusal);
        nl_source_destroy(copy);
        if (result != NL_RECHECK_REFUSED)
            break;
        refusal.text = text.text;
        refusal.length = text.length;
        refusal.origin = text.origin;
        refusal.source = (const char *)all.bytes;
        NLRepair repair = {0};
        (void)nl_diagnose_syntax(&refusal, 0, &repair);
        const NLFix *chosen = NULL;
        for (size_t i = 0; i < repair.fix_count; ++i) {
            const NLFix *const fix = &repair.fixes[i];
            if (fix->kind == NL_FIX_SPELLING && fix->edit_count &&
                (fix->trust == NL_FIX_SAFE || fix->apply_if_checked)) {
                chosen = fix;
                break;
            }
        }
        Copy next = {0};
        if (repair.failed ||
            (chosen &&
             (!copy_edited(&text, chosen->edits, chosen->edit_count, &next) ||
              !record_fix(report, source, &refusal, chosen))))
            result = NL_RECHECK_FAILED;
        nl_repair_clear(&repair);
        if (result == NL_RECHECK_FAILED || !next.text) {
            copy_free(&next);
            break;
        }
        copy_free(&text);
        text = next;
    }
    if (fclose(report) != 0)
        result = NL_RECHECK_FAILED;
    if (result == NL_RECHECK_ACCEPTED &&
        (fwrite(text.text, 1, text.length, stream) != text.length ||
         fflush(stream) != 0 ||
         (applied_length &&
          (fwrite(applied, 1, applied_length, notes) != applied_length ||
           fflush(notes) != 0))))
        result = NL_RECHECK_FAILED;
    free(applied);
    copy_free(&text);
    return result;
}

void nl_diagnose_more(FILE *stream, const NLSource *source,
                      const NLRefusal *first, size_t each, NLRechecker *recheck,
                      void *context)
{
    More *const more = calloc(1, sizeof(*more));
    NLSourceView all;
    const size_t length = nl_source_length(source);
    if (!more || !nl_source_view(source, (NLSourceSpan){0, length}, &all) ||
        !copy_source(&all, &more->copy))
        goto done;
    more->stream = stream;
    more->source = source;
    more->text = (const char *)all.bytes;
    more->each = each;
    more->recheck = recheck;
    more->context = context;
    NLRefusal now = *first;
    now.text = more->copy.text;
    now.length = length;
    now.origin = more->copy.origin;
    now.source = more->text;
    Finding finding = {.at = first->diagnostic.span,
                       .code = first->diagnostic.diagnostic.code,
                       .function = INSERTED};
    for (bool shown = true;; shown = false) {
        Definition d = definition_around(more, &now);
        NLSourceSpan name = {0};
        if (d.found && original_span(&more->copy, d.name, &name))
            finding.function = name.start_byte;
        Function *const function = function_at(more, finding.function);
        if (!function || more->finding_count == MAX_FINDINGS) {
            definition_free(&d);
            break;
        }
        /* A guess can need a proof that the source does not. */
        const bool hidden =
            finding.stray || finding.again || d.doubtful ||
            (function->guess && proof_code(&now)) ||
            (more->endless && !strcmp(finding.code, "LOCAL-LOAN-PROFILE"));
        if (!finding.stray)
            more->findings[more->finding_count++] = finding;
        if (!shown && !hidden &&
            !show(more, &now, &finding, function->assumed)) {
            definition_free(&d);
            break;
        }

        NLRefusal after = {0};
        Finding next = {.function = INSERTED};
        Step step = STEP_SAME;
        bool told = hidden, counted = hidden;
        const bool was_left = function->left;
        for (size_t k = 0;
             !finding.stray && !function->left &&
             k < sizeof(repairers) / sizeof(*repairers) && step == STEP_SAME;
             ++k)
            for (unsigned attempt = 0; step == STEP_SAME; ++attempt) {
                NLRepair repair = {0};
                if (!repairers[k](&now, attempt, &repair) || repair.failed) {
                    step = repair.failed ? STEP_STOP : step;
                    nl_repair_clear(&repair);
                    break;
                }
                if (!told && repair.fix_count) {
                    told = true;
                    if (!show_fixes(more->stream, &repair))
                        step = STEP_STOP;
                }
                /* Another spelling is quickly written. The limit is for what
                 * the author has to think about. */
                if (!counted && (!repair.fix_count ||
                                 repair.fixes[0].trust == NL_FIX_PERSON))
                    ++function->shown;
                counted = true;
                const bool guess = repair.guess, leaves = repair.leaves;
                const bool full = more->each && function->shown >= more->each;
                if (step == STEP_SAME && !full)
                    step = try_edits(more, &now, &finding, repair.edits,
                                     repair.edit_count, &after, &next);
                nl_repair_clear(&repair);
                if (step == STEP_ACCEPTED || step == STEP_NEXT) {
                    function->assumed |= repairers[k] == nl_diagnose_proof;
                    function->guess |= guess;
                    function->left |= leaves;
                }
                if (full)
                    break;
            }
        if (step == STEP_SAME && !finding.stray)
            step = declare_type(more, &now, &finding, &after, &next);
        if (step == STEP_SAME && !function->left) {
            step = leave_function(more, &now, &finding, &d, &after, &next);
            function->left = step == STEP_ACCEPTED || step == STEP_NEXT;
        }
        if (function->left && !was_left && name.end_byte > name.start_byte &&
            fprintf(stream, "note: the rest of %.*s is not checked further\n",
                    (int)(name.end_byte - name.start_byte),
                    more->text + name.start_byte) < 0)
            step = STEP_STOP;
        definition_free(&d);
        if (step != STEP_NEXT)
            break;
        now = after;
        finding = next;
    }
    if (more->stopped)
        (void)fputs("note: the search for more refusals stopped here, because "
                    "there were too many checks\n",
                    stream);
done:
    if (more)
        copy_free(&more->copy);
    free(more);
}
