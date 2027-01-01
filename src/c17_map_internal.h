#ifndef NEWLANG_C17_MAP_INTERNAL_H
#define NEWLANG_C17_MAP_INTERNAL_H

#include "semantic_internal.h"

#include <ctype.h>

/* ---- Where the C of a library comes from (#2677) ----
 *
 * A proof about the C names nl_fn_12 and nl_local_3. This tells, in a file of
 * its own and with one JSON object in each line, which function, variable,
 * field or piece of the source that is. The C is the same with and without it.
 * A place in the C is a byte of OUTPUT.c, and one in the source a byte of it.
 */
typedef struct {
    FILE *out;    /* borrowed, or NULL */
    size_t start; /* of the body that is written, in the source */
} C17Map;
static C17Map c17_map;

static long c17_map_at(FILE *stream)
{
    return c17_map.out ? ftell(stream) : 0;
}

static bool c17_map_range(FILE *stream, long from, NLSourceSpan span)
{
    const long to = c17_map_at(stream);
    return !c17_map.out || to == from ||
           (from >= 0 && to >= 0 &&
            fprintf(c17_map.out, "{\"c\":[%ld,%ld],\"source\":[%zu,%zu]}\n",
                    from, to, c17_map.start + span.start_byte,
                    c17_map.start + span.end_byte) > 0);
}

static bool c17_map_function(const NLFunctionEntry *f, size_t id,
                             size_t instance)
{
    c17_map.start = f->body ? f->body->start : 0;
    return !c17_map.out ||
           (fprintf(c17_map.out, "{\"function\":\"%s\",\"c_name\":\"nl_fn_%zu",
                    f->name, id) > 0 &&
            (!instance || fprintf(c17_map.out, "_%zu", instance) > 0) &&
            fputs("\"}\n", c17_map.out) >= 0);
}

/* The next declaration in the C is that of this local. A value that the
 * compiler keeps for itself has no name in the source, and is told as null. */
static bool c17_map_name(FILE *stream, const char *name, size_t local)
{
    if (!c17_map.out)
        return true;
    size_t length = 0;
    while (isalnum((unsigned char)name[length]) || name[length] == '_')
        ++length;
    const char *const quote = length && !name[length] ? "\"" : "";
    return fprintf(c17_map.out,
                   "{\"local\":%s%s%s,\"c_name\":\"nl_local_%zu\",\"at\":"
                   "%ld}\n",
                   quote, *quote ? name : "null", quote, local,
                   c17_map_at(stream)) > 0;
}

static bool c17_map_local(FILE *stream, const NLSemanticContext *c,
                          NLSymbolId symbol, size_t local)
{
    return c17_map_name(stream, c->bindings[symbol - 1].name, local);
}

/* The C is written from the start, so the map is as well. */
static bool c17_map_types(const NLSemanticContext *c)
{
    FILE *const out = c17_map.out;
    if (!out)
        return true;
    if (fseek(out, 0, SEEK_SET) || ftruncate(fileno(out), 0))
        return false;
    for (size_t i = 0; i < c->type_count; ++i) {
        const NLTypeEntry *const t = &c->types[i];
        if (!t->name || t->foreign)
            continue;
        fprintf(out, "{\"type\":\"%s\",\"c_name\":\"nl_type_%zu\"", t->name,
                i + 1);
        if (t->variant_names) {
            fputs(",\"variants\":[", out);
            for (size_t j = 0; j < t->view.variant_count; ++j)
                fprintf(out, "%s\"%s\"", j ? "," : "", t->variant_names[j]);
        } else {
            fputs(",\"fields\":[", out);
            for (size_t j = 0; j < nl_type_label_count(t); ++j)
                fprintf(out, "%s\"%s\"", j ? "," : "", t->field_names[j]);
        }
        fputs("]}\n", out);
    }
    return !ferror(out);
}

#endif
