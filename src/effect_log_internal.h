#ifndef NEWLANG_EFFECT_LOG_INTERNAL_H
#define NEWLANG_EFFECT_LOG_INTERNAL_H

#include "semantic_internal.h"

#include <stdlib.h>
#include <string.h>

/* What the operations of a checked body do to storage, noted where each one
 * takes effect (section 13.5b). A world only tells what a place holds at the
 * end. The log also has an operation whose Change was undone, or whose arm or
 * world was given up. All worlds of a unit share one log.
 *
 * An entry names a place by its outermost place and by the way from there. The
 * ID of an outermost place that is newer than some world has no meaning outside
 * of it. So a reader looks for the places that it knows from before. */
#define EFFECT_ELEMENT (SIZE_MAX - 1) /* some element of an Array */
#define EFFECT_PAYLOAD SIZE_MAX       /* what the present variant holds */
enum {
    EFFECT_DEPTH = 16
};
typedef enum {
    EFFECT_CHANGE,   /* of a sum it is a Reset as well */
    EFFECT_EXCHANGE, /* of a heap array: the old one can be released at once */
    EFFECT_END
} EffectKind;
typedef struct {
    size_t steps[EFFECT_DEPTH]; /* a field, or one of the above */
    size_t depth;
} EffectPath;
typedef struct Effect {
    struct Effect *newer, *older; /* by the last time that it was noted */
    NLPlaceId root;
    size_t name; /* what the entry of the definition calls the root, or zero */
    EffectPath path;
    EffectKind kind;
    size_t last;
} Effect;
typedef struct {
    Effect *newest;
    size_t clock;
    /* The last time that an effect could not be named. */
    size_t unknown;
    bool failed; /* no memory */
} EffectLog;

/* An effect of a call, by the parameter that lends the storage, or by the name
 * of a pointer that leads to it. */
typedef struct {
    size_t parameter;
    size_t name;     /* or zero. Then the parameter says nothing */
    EffectPath path; /* from what the ref names, or from the Array of a span */
    EffectKind kind;
} SummaryEffect;
typedef struct {
    SummaryEffect *effects;
    size_t count;
    bool unknown; /* there can be others */
} EffectSet;

static inline bool effect_same_path(const EffectPath *a, const EffectPath *b)
{
    return a->depth == b->depth &&
           !memcmp(a->steps, b->steps, a->depth * sizeof(*a->steps));
}

/* The outermost place around this one, and the way back to it. */
static bool effect_locate(const NLSemanticContext *c, NLPlaceId place,
                          NLPlaceId *root, EffectPath *path)
{
    size_t up[EFFECT_DEPTH], depth = 0;
    for (;;) {
        const NLSemanticPlaceView *const p = &c->places[place - 1];
        const NLPlaceId around =
            p->parent_aggregate ? p->parent_aggregate : p->parent_sum;
        if (!around)
            break;
        if (depth == EFFECT_DEPTH)
            return false;
        up[depth++] = !p->parent_aggregate ? EFFECT_PAYLOAD
                      : c->types[c->places[around - 1].type - 1].view.kind ==
                              NL_TYPE_ARRAY
                          ? EFFECT_ELEMENT
                          : p->parent_field_index;
        place = around;
    }
    *root = place;
    *path = (EffectPath){.depth = depth};
    for (size_t i = 0; i < depth; ++i)
        path->steps[i] = up[depth - 1 - i];
    return true;
}

static void effect_note_path(EffectLog *log, NLPlaceId root, size_t name,
                             const EffectPath *path, EffectKind kind)
{
    ++log->clock;
    Effect *e = log->newest;
    while (e && (e->root != root || e->name != name || e->kind != kind ||
                 !effect_same_path(&e->path, path)))
        e = e->older;
    if (e && e->newer) {
        e->newer->older = e->older;
        if (e->older)
            e->older->newer = e->newer;
    } else if (!e) {
        e = calloc(1, sizeof(*e));
        if (!e) {
            log->failed = true;
            log->unknown = log->clock;
            return;
        }
        e->root = root;
        e->name = name;
        e->path = *path;
        e->kind = kind;
    }
    if (e != log->newest) {
        e->newer = NULL;
        e->older = log->newest;
        if (log->newest)
            log->newest->newer = e;
        log->newest = e;
    }
    e->last = log->clock;
}

static void effect_note(EffectLog *log, const NLSemanticContext *c,
                        NLPlaceId place, EffectKind kind)
{
    NLPlaceId root;
    EffectPath path;
    if (effect_locate(c, place, &root, &path))
        effect_note_path(log, root, c->places[root - 1].named, &path, kind);
    else
        log->unknown = ++log->clock;
}

static void effect_log_free(EffectLog *log)
{
    while (log->newest) {
        Effect *const next = log->newest->older;
        free(log->newest);
        log->newest = next;
    }
}

#endif
