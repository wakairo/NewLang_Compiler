#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include "report.h"

#include "newlang/parser.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ---- JSON ---- */

/* The length of the UTF-8 character at the start of the text, or 0. */
static size_t character(const unsigned char *s, size_t length)
{
    const size_t size = s[0] < 0x80                   ? 1
                        : s[0] >= 0xc2 && s[0] < 0xe0 ? 2
                        : s[0] >= 0xe0 && s[0] < 0xf0 ? 3
                        : s[0] >= 0xf0 && s[0] < 0xf5 ? 4
                                                      : 0;
    if (!size || size > length)
        return 0;
    for (size_t i = 1; i < size; ++i)
        if ((s[i] & 0xc0) != 0x80)
            return 0;
    /* Too long a form, a surrogate, and what is above U+10FFFF. */
    if ((s[0] == 0xe0 && s[1] < 0xa0) || (s[0] == 0xed && s[1] >= 0xa0) ||
        (s[0] == 0xf0 && s[1] < 0x90) || (s[0] == 0xf4 && s[1] >= 0x90))
        return 0;
    return size;
}

static void put_bytes(FILE *f, const char *text, size_t length)
{
    fputc('"', f);
    for (size_t i = 0; i < length;) {
        const unsigned char *const s = (const unsigned char *)text + i;
        const size_t size = character(s, length - i);
        if (!size)
            fputs("\\ufffd", f);
        else if (*s == '"' || *s == '\\')
            fprintf(f, "\\%c", *s);
        else if (*s == '\n')
            fputs("\\n", f);
        else if (*s < 0x20 || *s == 0x7f)
            fprintf(f, "\\u%04x", *s);
        else
            fwrite(s, 1, size, f);
        i += size ? size : 1;
    }
    fputc('"', f);
}

static void put_text(FILE *f, const char *text)
{
    if (text)
        put_bytes(f, text, strlen(text));
    else
        fputs("null", f);
}

/* A key inside an object that has another one before it. */
static void key(FILE *f, const char *name)
{
    fprintf(f, ",\"%s\":", name);
}

static void put_position(FILE *f, const char *text, size_t at)
{
    size_t line = 1, start = 0;
    for (size_t i = 0; i < at; ++i)
        if (text[i] == '\n') {
            ++line;
            start = i + 1;
        }
    fprintf(f, "{\"line\":%zu,\"column\":%zu,\"byte\":%zu}", line,
            at - start + 1, at);
}

/* The end is exclusive. The last of them closes the object. */
static void put_place(FILE *f, const NLSource *source, NLSourceSpan at)
{
    NLSourceView all;
    if (!nl_source_span_valid(source, at) ||
        !nl_source_view(source, (NLSourceSpan){0, at.end_byte}, &all)) {
        fputs("null", f);
        return;
    }
    const char *const text = (const char *)all.bytes;
    fputs("{\"start\":", f);
    put_position(f, text, at.start_byte);
    key(f, "end");
    put_position(f, text, at.end_byte);
    key(f, "text");
    put_bytes(f, text + at.start_byte, at.end_byte - at.start_byte);
    fputc('}', f);
}

static void put_numbers(FILE *f, const size_t *numbers, size_t count)
{
    fputc('[', f);
    for (size_t i = 0; i < count; ++i)
        fprintf(f, "%s%zu", i ? "," : "", numbers[i]);
    fputc(']', f);
}

/* A record is written at once, so that a search that is stopped leaves no
 * part of one. */
typedef struct {
    FILE *f;
    char *text;
    size_t size;
} Record;

static bool begin(Record *r, const char *kind)
{
    r->f = open_memstream(&r->text, &r->size);
    if (r->f)
        fprintf(r->f, "{\"record\":\"%s\"", kind);
    return r->f != NULL;
}

static bool finish(Record *r, const NLReport *report)
{
    fputs("}\n", r->f);
    bool ok = !ferror(r->f);
    ok = fclose(r->f) == 0 && ok;
    ok = ok && fwrite(r->text, 1, r->size, report->stream) == r->size;
    free(r->text);
    return ok;
}

/* ---- records ---- */

/* The checker does not tell a form that the language leaves out from one that
 * this compiler does not have yet. Both are "unsupported". */
static const char *cause(const NLDiagnostic *d)
{
    static const char limit[] = "-LIMIT";
    const size_t length = d->code ? strlen(d->code) : 0;
    if (length >= sizeof(limit) &&
        !strcmp(d->code + length - (sizeof(limit) - 1), limit))
        return "limit";
    return d->category && !strcmp(d->category, "precision")  ? "unproved"
           : d->category && !strcmp(d->category, "semantic") ? "wrong"
                                                             : d->category;
}

bool nl_report_start(const NLReport *report, const char *version)
{
    if (!report->json)
        return true;
    Record r = {0};
    if (!begin(&r, "start"))
        return false;
    FILE *const f = r.f;
    fputs(",\"format\":0", f);
    key(f, "compiler");
    put_text(f, version);
    return finish(&r, report);
}

bool nl_report_error(const NLReport *report, const NLDiagnostic *diagnostic)
{
    if (!report->json)
        return nl_diagnostic_render(report->stream, diagnostic);
    Record r = {0};
    if (!begin(&r, "error"))
        return false;
    FILE *const f = r.f;
    key(f, "code");
    put_text(f, diagnostic->code);
    key(f, "message");
    put_text(f, diagnostic->message);
    key(f, "detail");
    put_text(f, diagnostic->note_count ? diagnostic->notes[0].message : NULL);
    return finish(&r, report);
}

bool nl_report_refusal(const NLReport *report, const NLSource *source,
                       const NLCheckDiagnostic *diagnostic,
                       const NLDiagnosticPath *path, const NLFound *found)
{
    if (!report->json)
        return nl_check_diagnostic_render_with_path(report->stream, source,
                                                    diagnostic, path) &&
               (!found->words ||
                fputs("note: found after assuming the earlier conditions of "
                      "this function\n",
                      report->stream) >= 0);
    const NLDiagnostic *const d = &diagnostic->diagnostic;
    Record r = {0};
    if (!begin(&r, "refusal"))
        return false;
    FILE *const f = r.f;
    key(f, "number");
    fprintf(f, "%zu", found->number);
    key(f, "code");
    put_text(f, d->code);
    key(f, "cause");
    put_text(f, cause(d));
    key(f, "message");
    put_text(f, d->message);
    key(f, "file");
    put_text(f, nl_source_name(source));
    key(f, "place");
    put_place(f, source, path->count ? path->spans[0] : diagnostic->span);
    key(f, "calls");
    fputc('[', f);
    for (size_t i = 1; i < path->count; ++i) {
        fputs(i > 1 ? "," : "", f);
        put_place(f, source, path->spans[i]);
    }
    fputc(']', f);
    key(f, "verdict");
    fputs(found->number == 1 ? "true" : "false", f);
    key(f, "assumes");
    put_numbers(f, found->assumed, found->assumed_count);
    key(f, "changed_elsewhere");
    put_numbers(f, found->elsewhere, found->elsewhere_count);
    return finish(&r, report);
}

static void put_fix(FILE *f, const NLSource *source, const NLFix *fix)
{
    static const char *const kinds[] = {"spelling", "branch", "promise", "type",
                                        "assert"};
    static const char *const certainty[] = {"certain", "likely", "author"};
    fputs("{\"kind\":", f);
    put_text(f, kinds[fix->kind]);
    key(f, "certainty");
    put_text(f, certainty[fix->trust]);
    key(f, "changes_meaning");
    fputs(fix->kind != NL_FIX_SPELLING ? "true"
          : fix->trust == NL_FIX_SAFE  ? "false"
                                       : "null",
          f);
    key(f, "text");
    put_text(f, fix->words);
    key(f, "edits");
    if (!fix->edit_count) {
        fputs("null}", f);
        return;
    }
    fputc('[', f);
    for (size_t i = 0; i < fix->edit_count; ++i) {
        fprintf(f, "%s{\"replace\":", i ? "," : "");
        put_place(f, source, fix->edits[i].at);
        key(f, "with");
        put_text(f, fix->edits[i].text);
        fputc('}', f);
    }
    fputs("]}", f);
}

bool nl_report_advice(const NLReport *report, const NLSource *source,
                      size_t number, const NLRepair *repair)
{
    static const char *const trust[] = {"fix: ", "likely fix: ", ""};
    if (!report->json) {
        for (size_t i = 0; i < repair->fix_count; ++i)
            fprintf(report->stream, "note: %s%s\n",
                    trust[repair->fixes[i].trust], repair->fixes[i].words);
        return !ferror(report->stream);
    }
    Record r = {0};
    if (!begin(&r, "advice"))
        return false;
    FILE *const f = r.f;
    key(f, "refusal");
    fprintf(f, "%zu", number);
    key(f, "operation");
    if (repair->needed)
        put_place(f, source, repair->operation);
    else
        fputs("null", f);
    key(f, "needed");
    put_text(f, repair->needed);
    /* The checker knows some, and does not tell them yet. */
    fputs(",\"known\":null,\"known_from\":null,\"fixes\":[", f);
    for (size_t i = 0; i < repair->fix_count; ++i) {
        fputs(i ? "," : "", f);
        put_fix(f, source, &repair->fixes[i]);
    }
    fputc(']', f);
    return finish(&r, report);
}

bool nl_report_checked(const NLReport *report, const NLSource *source,
                       size_t number, bool enough, const NLFix *instead)
{
    if (!report->json)
        return enough ||
               (instead ? fprintf(report->stream,
                                  "note: the checker needs more than that "
                                  "condition; this one is enough: %s\n",
                                  instead->edits[0].text)
                        : fprintf(report->stream,
                                  "note: that condition alone is not enough "
                                  "for the checker\n")) >= 0;
    Record r = {0};
    if (!begin(&r, "checked"))
        return false;
    FILE *const f = r.f;
    key(f, "refusal");
    fprintf(f, "%zu", number);
    key(f, "enough");
    fputs(enough ? "true" : "false", f);
    key(f, "instead");
    if (instead && !enough)
        put_fix(f, source, instead);
    else
        fputs("null", f);
    return finish(&r, report);
}

bool nl_report_left(const NLReport *report, const NLSource *source,
                    size_t number, NLSourceSpan function)
{
    NLSourceView name;
    if (!nl_source_view(source, function, &name))
        return false;
    if (!report->json)
        return fprintf(report->stream,
                       "note: the rest of %.*s is not checked further\n",
                       (int)name.length, (const char *)name.bytes) >= 0;
    Record r = {0};
    if (!begin(&r, "left"))
        return false;
    FILE *const f = r.f;
    key(f, "refusal");
    fprintf(f, "%zu", number);
    key(f, "function");
    put_place(f, source, function);
    return finish(&r, report);
}

bool nl_report_unentered(const NLReport *report, const NLSource *source,
                         const NLUnenteredArms *known)
{
    if (!report->json)
        return nl_unentered_arms_render(report->stream, source, known);
    for (size_t i = 0; i < known->count; ++i) {
        const NLDiagnostic note = nl_unentered_arm_note(known, i);
        Record r = {0};
        if (!begin(&r, "note"))
            return false;
        FILE *const f = r.f;
        key(f, "code");
        put_text(f, note.code);
        key(f, "message");
        put_text(f, note.message);
        key(f, "file");
        put_text(f, nl_source_name(source));
        key(f, "place");
        put_place(f, source, known->arms[i].condition);
        if (!finish(&r, report))
            return false;
    }
    return true;
}

bool nl_report_end(const NLReport *report, int status, const char *search)
{
    if (!report->json)
        return true;
    Record r = {0};
    if (!begin(&r, "end"))
        return false;
    FILE *const f = r.f;
    key(f, "status");
    fprintf(f, "%d", status);
    key(f, "search");
    put_text(f, search);
    return finish(&r, report);
}
