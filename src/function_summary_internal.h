#ifndef NEWLANG_FUNCTION_SUMMARY_INTERNAL_H
#define NEWLANG_FUNCTION_SUMMARY_INTERNAL_H

/* ---- What a definition tells of every call of it (#2596) ----
 *
 * A summary has three parts. The premises are what a caller has to show. The
 * effects are what the call can do to the storage that it lends. The relations
 * hold when the call returns. A premise that is missing would be a wrong
 * promise, so a function has no summary unless its signature tells all of
 * them: its refs are alive and can be used, and no two of them, of which one
 * is written, name the same storage. Nothing is known of an effect before the
 * whole body and all that it calls are checked. A relation that is missing is
 * only not known.
 *
 * Every definition is checked after those that it calls, so that a call can go
 * by a summary (told_call_internal.h). Where a unit is audited, no call does.
 * The definitions are only checked to collect their summaries. Then the
 * ordinary check decides, and each call compares the summary with what the
 * check of the body finds. */

/* What is known of one part of the result. */
typedef struct {
    EffectPath path; /* fields, elements and one-based variants */
    NLIntegerRange range;
    bool ranged;
    size_t same; /* the one-based parameter that it is a Copy of, or zero */
    /* The parameters that it is not above, and not below: one bit for each. */
    uint32_t at_most, at_least;
    /* The spans among the parameters that it is not longer than, and those that
     * it is an index of. */
    uint32_t in_length, below_length;
    /* The integers of the arguments that it is a Copy of one of, or none if
     * that is not known, and the same for the length of a heap array. */
    uint32_t from, length_from;
    size_t variant;  /* the one that the part has, or zero */
    uint64_t absent; /* those that it never has */
} Relation;
typedef struct {
    Relation *parts;
    size_t count;
} Relations;

/* A name for a value at the entry of a definition: the way to it from a
 * parameter. */
typedef enum {
    NAMED_PARAMETER,
    NAMED_FIELD,
    NAMED_TARGET,
    NAMED_VARIANT
} How;
typedef struct {
    How how;
    size_t parent, step;
    NLTypeId type;
    NLValueId value;
} Named;
/* What the check of a definition took for granted
 * (entry_premise_internal.h). */
typedef enum {
    PREMISE_LIVE,
    PREMISE_BACKS,
    PREMISE_SIZE,
    PREMISE_ALONE,   /* the Domain governs nothing that is not ended here */
    PREMISE_QUIET,   /* no ref to what the Domain governs is in use */
    PREMISE_PROMISE, /* an author vouches for it, and a call can deny it */
    PREMISE_ASSERT,  /* an author vouches for it */
    PREMISE_UNNAMED  /* there is no word for it */
} PremiseKind;
typedef struct {
    PremiseKind kind;
    size_t a, b; /* names; zero where the entry has no name for it */
    bool write, ends;
    size_t size, alignment;
    bool unreached; /* only an arm that no execution enters asks for it */
    /* Of the caller itself, asked while a body is walked. */
    bool own;
    uint64_t ended;   /* of ALONE: one bit for the name of each ended root */
    const char *what; /* of the last three kinds */
} Premise;

typedef struct {
    Named *names;
    size_t name_count;
    Premise *premises;
    size_t premise_count;
    bool *relies_on; /* by function: its definition has to hold as well */
    bool walked;     /* by the check whose premises are written down */
    /* The premises do not tell all that the definition needs, or NULL. */
    const char *more;
    const char *unused; /* why no call can use it, or NULL */
    bool shown;         /* a call that shows every premise can, all the same */
    bool collected;     /* the definition and all that it calls are checked */
    bool returns;
    EffectSet effects;
    Relations relations;
    /* Does what the summary tells, for the calls that go by it. */
    NLFunctionBody *body;
    bool by_bodies; /* the summaries of its callees do not prove it */
    bool told_wide; /* they do, but only with the wide search */
} FunctionSummary;

enum {
    SUMMARY_RELATIONS = 256, /* parts of one result */
    SUMMARY_ORIGINS = 32,    /* integers of the arguments of one call */
    SUMMARY_REASONS = 64
};
typedef struct {
    const char *reason;
    size_t count;
} SummaryReason;
typedef struct {
    SummaryReason of[SUMMARY_REASONS];
    size_t count;
} SummaryReasons;

/* What the check of a definition asks that no summary of its calls tells. */
typedef struct {
    const char *what; /* or NULL: the summaries prove it */
    size_t at;        /* in the body */
} SummaryAsked;

/* One place that an argument can name. */
typedef struct {
    size_t parameter;
    NLPlaceId place, root;
    size_t name; /* of the root */
    EffectPath path;
    /* The elements that a span can have, if it is one. */
    bool span;
    size_t start, end;
    NLValueId value; /* the ref or span */
    bool writable;
} LentPlace;
typedef struct {
    LentPlace *places;
    size_t count;
    bool failed;
} Lent;

/* One way through a definition. */
typedef struct {
    Lent lent;
    size_t since, places;
    size_t room;             /* for the questions about its results */
    size_t function;         /* a loop can put another context in place */
    const NLValueId *values; /* of the parameters, at the entry */
    /* What holds of the result at every exit so far. */
    Relations exits;
    bool leaves;
    /* What holds at every Break out of the loop that is the whole result. */
    Relations breaks;
    bool breaks_out;
} SummaryDraft;

struct NLSummaries {
    /* Where a definition is checked again with no more than these premises. */
    const FunctionSummary *weakened;
    EffectLog log;
    bool collecting;     /* no call is compared yet */
    bool unreached;      /* in an arm that no execution enters */
    bool specialized;    /* a loop took its own route */
    bool telling;        /* a call goes by the summary, if there is one */
    SummaryDraft *draft; /* of the definition that is checked, or NULL */
    FunctionSummary *functions;
    size_t function_count;
    bool failed; /* no memory, or no output */
    /* Each call is compared, or counted for the reason why it is not. */
    size_t calls, compared;
    size_t reused; /* by the answer of an earlier call, in the audit only */
    /* Why the check that decides opens the bodies, where nothing is audited. */
    SummaryReasons opened;
    SummaryReasons decided;     /* the definitions: by what */
    SummaryReasons definitions; /* decided by the bodies: why */
    const NLSource *source;     /* of the definitions, borrowed for the check */
    SummaryAsked *asked;        /* by each definition; NULL without an audit */
    const char *opened_all;     /* for every call of the unit, or NULL */
    SummaryReasons unused;      /* the function has no summary */
    SummaryReasons refused;     /* a premise is not shown */
    SummaryReasons stopped;     /* the check of the body did not decide */
    /* The check of the body refused. That is wrong only if the unit is refused
     * in the end: a definition is also tried in ways that give up more. */
    SummaryReasons denied;
    /* Of the compared calls. */
    size_t told_wide; /* of a function that the summaries prove only so */
    size_t confirmed;
    SummaryReasons wrong;   /* the check of the body says something else */
    SummaryReasons open;    /* the check of the body does not know */
    size_t spans_untouched; /* the summary keeps no fact of them (25.11) */
    FILE *lines;            /* of an audit: one JSON object in each */
};

static void summary_forget(FunctionSummary *);
static bool summary_body(const NLSemanticContext *, const NLFunctionEntry *,
                         FunctionSummary *);

static void summary_count(SummaryReasons *reasons, const char *reason)
{
    size_t i = 0;
    while (i < reasons->count && strcmp(reasons->of[i].reason, reason) != 0)
        ++i;
    if (i == SUMMARY_REASONS)
        --i;
    else if (i == reasons->count)
        reasons->of[reasons->count++] = (SummaryReason){.reason = reason};
    ++reasons->of[i].count;
}

static size_t summary_total(const SummaryReasons *reasons)
{
    size_t total = 0;
    for (size_t i = 0; i < reasons->count; ++i)
        total += reasons->of[i].count;
    return total;
}

static FunctionSummary *summary_of(NLSummaries *all, size_t function)
{
    if (function > all->function_count) {
        FunctionSummary *const more =
            realloc(all->functions, function * sizeof(*more));
        if (!more) {
            all->failed = true;
            return NULL;
        }
        memset(more + all->function_count, 0,
               (function - all->function_count) * sizeof(*more));
        all->functions = more;
        all->function_count = function;
    }
    return &all->functions[function - 1];
}

NLSummaries *nl_summaries_create(bool audited)
{
    NLSummaries *const all = calloc(1, sizeof(*all));
    if (all && audited && !(all->lines = tmpfile())) {
        free(all);
        return NULL;
    }
    return all;
}

void nl_summaries_destroy(NLSummaries *all)
{
    if (!all)
        return;
    effect_log_free(&all->log);
    for (size_t i = 0; i < all->function_count; ++i)
        summary_forget(&all->functions[i]);
    free(all->functions);
    free(all->asked);
    if (all->lines)
        fclose(all->lines);
    free(all);
}

static void note_effect(Check *check, NLPlaceId place, EffectKind kind)
{
    if (check->context->summaries)
        effect_note(&check->context->summaries->log, check->context, place,
                    kind);
}

/* What a summary has no name for, so that the function has no summary. */
static void note_unnamed_effect(Check *check)
{
    EffectLog *const log =
        check->context->summaries ? &check->context->summaries->log : NULL;
    if (log)
        log->unknown = ++log->clock;
}

/* ---- The storage that a call lends ---- */

/* A ref or a span, also in an Option, or zero. */
static NLValueId lent_value(const NLSemanticContext *c, NLValueId id)
{
    if (id && nl_span_option_type(c, c->values[id - 1].type))
        id = nl_span_option_payload(c->values[id - 1]);
    if (!id)
        return 0;
    const NLSemanticTypeKind kind =
        c->types[c->values[id - 1].type - 1].view.kind;
    return kind == NL_TYPE_REF || kind == NL_TYPE_SPAN ? id : 0;
}

static Lent lent_places(const NLSemanticContext *c, const NLTypeId *parameters,
                        const NLValueId *values, size_t count)
{
    Lent lent = {0};
    for (size_t i = 0; i < count; ++i) {
        const NLValueId id = lent_value(c, values[i]);
        if (!id)
            continue;
        const NLSemanticValueView v = c->values[id - 1];
        const NLTypeEntry *const type = &c->types[parameters[i] - 1];
        const NLSemanticTypeView t =
            type->view.kind == NL_TYPE_SUM
                ? c->types[type->option_target - 1].view
                : type->view;
        for (size_t k = 0; k < nl_sem_ref_count(v); ++k) {
            const NLPlaceId place = nl_sem_ref_fact(v, k).place;
            LentPlace at = {.parameter = i,
                            .place = place,
                            .span = t.kind == NL_TYPE_SPAN,
                            .end = SIZE_MAX,
                            .value = id,
                            .writable = t.access == NL_ACCESS_WRITE};
            if (!place || !effect_locate(c, place, &at.root, &at.path) ||
                !grow(&lent.places, &lent.count, sizeof(at),
                      &c->summaries->failed)) {
                lent.failed = true;
                return lent;
            }
            at.name = c->places[at.root - 1].named;
            if (at.span && !v.span_open && !v.span_formal &&
                !c->types[c->places[place - 1].type - 1].view.unknown_extent) {
                at.start = v.span_start;
                at.end = v.span_start + v.span_length;
            }
            lent.places[lent.count - 1] = at;
        }
    }
    return lent;
}

/* Whether one path begins with the other. */
static bool path_begins(const EffectPath *path, const EffectPath *with)
{
    return with->depth <= path->depth &&
           !memcmp(path->steps, with->steps,
                   with->depth * sizeof(*with->steps));
}

/* The way from a lent place to what an effect touches. An effect around the
 * lent place touches all of it. */
static bool path_from(const LentPlace *lent, NLPlaceId root,
                      const EffectPath *path, EffectPath *out)
{
    *out = (EffectPath){0};
    if (lent->root != root)
        return false;
    if (path_begins(&lent->path, path))
        return true;
    if (!path_begins(path, &lent->path))
        return false;
    out->depth = path->depth - lent->path.depth;
    memcpy(out->steps, path->steps + lent->path.depth,
           out->depth * sizeof(*out->steps));
    return true;
}

static void effect_add(EffectSet *set, const SummaryEffect *effect,
                       EffectLog *log)
{
    for (size_t i = 0; i < set->count; ++i)
        if (set->effects[i].parameter == effect->parameter &&
            set->effects[i].name == effect->name &&
            set->effects[i].kind == effect->kind &&
            effect_same_path(&set->effects[i].path, &effect->path))
            return;
    if (grow(&set->effects, &set->count, sizeof(*effect), &log->failed))
        set->effects[set->count - 1] = *effect;
}

/* Adds what was noted after `since` to what is known of the lent places. The
 * first `places` ones existed then. */
static void effects_add(EffectSet *set, EffectLog *log, size_t since,
                        const Lent *lent, size_t places)
{
    set->unknown |= lent->failed || log->unknown > since;
    for (const Effect *e = log->newest; e && e->last > since; e = e->older) {
        bool found = e->root > places && !e->name, lends = false;
        /* What a ref to read names can only change through another one. */
        for (size_t i = 0; i < lent->count; ++i) {
            SummaryEffect effect = {.parameter = lent->places[i].parameter,
                                    .kind = e->kind};
            lends |= lent->places[i].root == e->root;
            if (lent->places[i].writable &&
                path_from(&lent->places[i], e->root, &e->path, &effect.path)) {
                effect_add(set, &effect, log);
                found = true;
            }
        }
        /* A pointer leads there, and no ref that the call receives. */
        if (!found && !lends && e->name) {
            effect_add(set,
                       &(SummaryEffect){.parameter = SIZE_MAX,
                                        .name = e->name,
                                        .path = e->path,
                                        .kind = e->kind},
                       log);
            found = true;
        }
        set->unknown |= !found;
    }
}

/* Notes effects that a call has without a walk of its body. */
static void effects_note(EffectLog *log, const EffectSet *set, const Lent *lent)
{
    if (set->unknown || lent->failed)
        log->unknown = ++log->clock;
    for (size_t i = 0; i < set->count; ++i) {
        if (set->effects[i].name)
            effect_note_path(log, 0, set->effects[i].name,
                             &set->effects[i].path, set->effects[i].kind);
        for (size_t j = 0; !set->effects[i].name && j < lent->count; ++j) {
            const LentPlace *const at = &lent->places[j];
            const EffectPath *const more = &set->effects[i].path;
            if (at->parameter != set->effects[i].parameter)
                continue;
            EffectPath path = at->path;
            if (path.depth + more->depth > EFFECT_DEPTH) {
                log->unknown = ++log->clock;
                continue;
            }
            memcpy(path.steps + path.depth, more->steps,
                   more->depth * sizeof(*more->steps));
            path.depth += more->depth;
            effect_note_path(log, at->root, at->name, &path,
                             set->effects[i].kind);
        }
    }
}

/* What a body did to a stand-in, it did to one of the places that the argument
 * can name. */
static void effects_from_stand_in(const Check *check, NLTypeId parameter,
                                  NLValueId stand_in, NLValueId given,
                                  size_t since)
{
    const NLSemanticContext *const c = check->context;
    if (!c->summaries)
        return;
    EffectLog *const log = &c->summaries->log;
    EffectSet set = {0};
    Lent from = lent_places(c, &parameter, &stand_in, 1);
    Lent to = lent_places(c, &parameter, &given, 1);
    effects_add(&set, log, since, &from, 0);
    effects_note(log, &set, &to);
    free(set.effects);
    free(from.places);
    free(to.places);
}

/* The effects of a call whose answer can stand for others. */
typedef struct {
    Lent lent;
    size_t since, places;
} CallEffects;

static Lent call_lends(Check *caller, const NLFunctionEntry *f,
                       const NLCheckedNodeId *arguments)
{
    NLValueId values[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *const a = view(caller, arguments[i]);
        values[i] = a->result_count == 1 ? a->results[0].value : 0;
    }
    return lent_places(caller->context, f->parameters, values, f->count);
}

static CallEffects call_effects_begin(Check *caller, const NLFunctionEntry *f,
                                      const NLCheckedNodeId *arguments)
{
    const NLSemanticContext *const c = caller->context;
    return c->summaries ? (CallEffects){call_lends(caller, f, arguments),
                                        c->summaries->log.clock, c->place_count}
                        : (CallEffects){0};
}

static void call_effects_end(const Check *caller, CallEffects *call,
                             EffectSet *out)
{
    if (caller->context->summaries)
        effects_add(out, &caller->context->summaries->log, call->since,
                    &call->lent, call->places);
    free(call->lent.places);
}

static void call_effects_again(Check *caller, const NLFunctionEntry *f,
                               const NLCheckedNodeId *arguments,
                               const EffectSet *effects)
{
    if (!caller->context->summaries)
        return;
    Lent lent = call_lends(caller, f, arguments);
    effects_note(&caller->context->summaries->log, effects, &lent);
    free(lent.places);
}

/* ---- The parts of a summary ---- */

/* An argument or result is moved as a whole. Each variant can hold what an
 * ordinary value can already hold. A caller that needs an owner's identity
 * or length can still check the actual body. */
static bool summarized_value_type(const NLSemanticContext *c, NLTypeId type)
{
    if (lent_data(c, type, 0) || c->types[type - 1].view.kind == NL_TYPE_BYTE)
        return true;
    if (!nl_ordinary_sum_type(c, type))
        return false;
    const NLTypeEntry *const entry = &c->types[type - 1];
    if (!entry->view.owns_heap)
        return false;
    for (size_t i = 0; i < entry->view.variant_count; ++i) {
        const NLTypeId payload = entry->variant_types[i];
        if (payload && !lent_data(c, payload, 0))
            return false;
    }
    return true;
}

/* Why the signature does not tell all premises, or NULL. */
static const char *summary_unused(const NLSemanticContext *c,
                                  const NLFunctionEntry *f)
{
    if (f->summary)
        return "in a cycle of calls";
    if (f->body->foreign)
        return "a function of C";
    for (size_t i = 0; i < f->count; ++i) {
        const NLTypeId type = f->parameters[i];
        const NLTypeId carrier = nl_span_option_type(c, type)
                                     ? c->types[type - 1].option_target
                                     : type;
        const NLSemanticTypeView t = c->types[carrier - 1].view;
        if (summarized_value_type(c, type))
            continue;
        if (t.kind != NL_TYPE_REF && t.kind != NL_TYPE_SPAN)
            return t.kind == NL_TYPE_PTR ? "takes a ptr"
                   : type == nl_semantic_domain_type(c)
                       ? "takes a LifetimeDomain"
                   : t.owns_heap ? "takes a heap array"
                                 : "takes another owner or link";
        if (t.is_exclusive)
            return "takes an exclusive ref";
        if (!lent_data(c, t.target, 0) && !c->types[t.target - 1].foreign)
            return c->types[t.target - 1].view.owns_heap ? "lends another owner"
                                                         : "lends a link";
    }
    if (!summarized_value_type(c, f->result)) {
        const NLSemanticTypeView t = c->types[f->result - 1].view;
        return t.owns_heap             ? "returns a heap array"
               : t.kind == NL_TYPE_PTR ? "returns a ptr"
               : t.kind == NL_TYPE_REF || t.kind == NL_TYPE_SPAN ||
                       nl_span_option_type(c, f->result)
                   ? "returns a ref or a span"
                   : "returns another owner or link";
    }
    return NULL;
}

static bool premises_suffice(const NLSemanticContext *, const NLFunctionEntry *,
                             const FunctionSummary *);

static bool relation_told(const Relation *r)
{
    return r->ranged || r->same || r->variant || r->absent || r->at_most ||
           r->at_least || r->in_length || r->below_length || r->from ||
           r->length_from;
}

/* Lists what is known of the parts of a result. */
static void relations_of(const Check *check, NLValueId id,
                         const NLTypeId *parameters, const NLValueId *values,
                         size_t count, EffectPath *path, Relations *out,
                         bool *failed)
{
    const NLSemanticContext *const c = check->context;
    if (!id || out->count >= SUMMARY_RELATIONS)
        return;
    const NLSemanticValueView v = c->values[id - 1];
    const NLSemanticTypeKind kind = c->types[v.type - 1].view.kind;
    const NLIntegerType *const integer = nl_integer_kind(kind);
    if (nl_integer_unentered(v))
        return;
    Relation r = {.path = *path};
    /* An owner that the function only hands on is the argument itself. What the
     * check took its variant and its parts to be is no fact about it. */
    for (size_t i = 0; !path->depth && !integer && i < count; ++i)
        if (id == values[i] && !summarized_value_type(c, v.type))
            r.same = i + 1;
    if (r.same) {
        if (grow(&out->parts, &out->count, sizeof(r), failed))
            out->parts[out->count - 1] = r;
        return;
    }
    if (integer) {
        const NLIntegerRange all = nl_integer_type_range(integer);
        r.range = nl_integer_value_range(integer, v,
                                         nl_integer_carried_range(v, all));
        r.ranged = r.range.lower != all.lower || r.range.upper != all.upper;
    } else if (kind == NL_TYPE_BOOL && v.scalar_known) {
        r.range = (NLIntegerRange){v.scalar_value, v.scalar_value};
        r.ranged = true;
    }
    for (size_t i = 0; (integer || kind == NL_TYPE_BOOL) && i < count; ++i)
        if (!r.same && parameters[i] == v.type && values[i] &&
            nl_integer_same_copy(check->artifact, c, id, values[i]))
            r.same = i + 1;
    r.from = integer ? v.scalar_bounds.from : 0;
    if (nl_heap_array_type(c, v.type) && v.length_value)
        r.length_from = c->values[v.length_value - 1].scalar_bounds.from;
    if (kind == NL_TYPE_SUM) {
        r.variant = v.variant;
        r.absent = v.variant ? 0 : v.absent_variants;
    }
    if (relation_told(&r)) {
        if (!grow(&out->parts, &out->count, sizeof(r), failed))
            return;
        out->parts[out->count - 1] = r;
    }
    if (path->depth == EFFECT_DEPTH)
        return;
    const size_t parts = kind == NL_TYPE_SUM
                             ? c->types[v.type - 1].view.variant_count
                             : v.field_count;
    for (size_t i = 0; i < parts; ++i) {
        const NLValueId part = kind != NL_TYPE_SUM ? v.fields[i]
                               : v.variant
                                   ? (v.variant == i + 1 ? v.sum_payload : 0)
                                   : nl_sem_payload_bounds(&v, i + 1);
        path->steps[path->depth++] = i;
        relations_of(check, part, parameters, values, count, path, out, failed);
        --path->depth;
    }
}

static const Relation *relation_at(const Relations *all, const EffectPath *path)
{
    for (size_t i = 0; i < all->count; ++i)
        if (effect_same_path(&all->parts[i].path, path))
            return &all->parts[i];
    return NULL;
}

static uint64_t variants_absent(size_t variant, uint64_t absent)
{
    return variant ? ~nl_sem_variant_bit(variant) : absent;
}

/* Whether the part belongs to a variant that the result never has here. */
static bool part_absent(const Relations *all, const EffectPath *path)
{
    EffectPath around = *path;
    while (around.depth) {
        const size_t step = around.steps[--around.depth];
        const Relation *const r = relation_at(all, &around);
        if (r && step < NL_SEMANTIC_MAX_VARIANTS &&
            variants_absent(r->variant, r->absent) &
                nl_sem_variant_bit(step + 1))
            return true;
    }
    return false;
}

/* What both tell of one part. The second can be missing. */
static Relation relation_meet(Relation r, const Relation *o)
{
    if (!o)
        return (Relation){.path = r.path};
    r.ranged &= o->ranged;
    r.range = nl_integer_range_hull(r.range, o->range);
    if (r.same != o->same)
        r.same = 0;
    r.from = r.from && o->from ? r.from | o->from : 0;
    r.length_from =
        r.length_from && o->length_from ? r.length_from | o->length_from : 0;
    r.at_most &= o->at_most;
    r.at_least &= o->at_least;
    r.in_length &= o->in_length;
    r.below_length &= o->below_length;
    r.absent = variants_absent(r.variant, r.absent) &
               variants_absent(o->variant, o->absent);
    r.variant = r.variant == o->variant ? r.variant : 0;
    if (r.variant)
        r.absent = 0;
    return r;
}

/* Keeps only what both ways through the body tell. */
static void relations_meet(Relations *all, const Relations *other, bool *failed)
{
    Relations met = {0};
    for (size_t side = 0; side < 2; ++side) {
        const Relations *const from = side ? other : all, *const to =
                                                              side ? all
                                                                   : other;
        for (size_t i = 0; i < from->count; ++i) {
            Relation r = from->parts[i];
            const Relation *const o = relation_at(to, &r.path);
            if (o && side)
                continue;
            if (!part_absent(to, &r.path))
                r = relation_meet(r, o);
            if (relation_told(&r) &&
                grow(&met.parts, &met.count, sizeof(r), failed))
                met.parts[met.count - 1] = r;
        }
    }
    free(all->parts);
    *all = met;
}

/* The definition is checked from the start. What it told in a check that was
 * refused is no part of its summary. */
static void summary_restart(const NLSemanticContext *c, size_t function)
{
    FunctionSummary *const s = c->summaries && c->summaries->collecting
                                   ? summary_of(c->summaries, function)
                                   : NULL;
    if (!s)
        return;
    free(s->names);
    free(s->premises);
    free(s->relies_on);
    free(s->effects.effects);
    free(s->relations.parts);
    *s = (FunctionSummary){0};
}

/* An integer of an argument, or the length of a heap array in it. */
typedef struct {
    NLValueId value; /* zero if this package does not tell it */
    size_t parameter;
    EffectPath path;
} ArgumentInteger;

/* What is known of this variant, or zero. */
static NLValueId known_payload(const NLSemanticValueView *sum, size_t variant)
{
    return !sum->variant             ? nl_sem_payload_bounds(sum, variant)
           : sum->variant == variant ? sum->sum_payload
                                     : 0;
}

/* The part of an unknown package. A payload that nothing is known of gets a
 * package for what will be. Zero if there is no such part, or on failure. */
static NLValueId symbolic_part(Check *check, NLValueId id,
                               const EffectPath *path, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    for (size_t i = 0; id && i < path->depth; ++i) {
        const NLSemanticValueView v = c->values[id - 1];
        const size_t step = path->steps[i];
        if (c->types[v.type - 1].view.kind != NL_TYPE_SUM) {
            id = step < v.field_count ? v.fields[step] : 0;
            continue;
        }
        const NLTypeEntry *const t = &c->types[v.type - 1];
        NLValueId part = known_payload(&v, step + 1);
        if (!part && !v.variant && nl_ordinary_copy_sum_type(c, v.type) &&
            !nl_sem_absent_variant(&v, step + 1) && t->variant_types[step]) {
            NLValueId bounds[NL_SEMANTIC_MAX_VARIANTS] = {0};
            for (size_t k = 0; k < nl_sem_payload_count(&v); ++k)
                bounds[k] = v.payload_bounds[k];
            part = bounds[step] =
                unknown_product_member(check, t->variant_types[step], span, 0);
            if (!part)
                return 0;
            nl_sem_end_value(c, part);
            if (!host(check,
                      nl_sem_set_payload_bounds(c, &c->values[id - 1], bounds),
                      span))
                return 0;
        }
        id = part;
    }
    return id;
}

/* The type alone gives their order. */
static size_t package_integers(const NLSemanticContext *c, NLTypeId type,
                               NLValueId id, ArgumentInteger *at,
                               ArgumentInteger *out, size_t count)
{
    const NLTypeEntry *const t = &c->types[type - 1];
    const NLSemanticValueView none = {0}, *const v =
                                              id ? &c->values[id - 1] : &none;
    const bool heap = nl_heap_array_type(c, type);
    if (count < SUMMARY_ORIGINS && (heap || nl_integer_kind(t->view.kind))) {
        out[count] = *at;
        out[count++].value = heap ? v->length_value : id;
    }
    const bool array = heap || nl_fixed_array_type(c, type);
    const bool sum = nl_ordinary_copy_sum_type(c, type);
    const size_t parts = heap    ? 1
                         : array ? t->view.element_count
                         : sum   ? t->view.variant_count
                         : nl_ordinary_copy_product_type(c, type)
                             ? t->view.field_count
                             : 0;
    for (size_t i = 0;
         i < parts && count < SUMMARY_ORIGINS && at->path.depth < EFFECT_DEPTH;
         ++i) {
        const NLTypeId part = array ? t->view.target
                              : sum ? t->variant_types[i]
                                    : t->field_types[i];
        if (!part)
            continue;
        at->path.steps[at->path.depth++] = heap ? EFFECT_ELEMENT : i;
        count = package_integers(c, part,
                                 sum && id ? known_payload(v, i + 1)
                                 : v->field_count == parts ? v->fields[i]
                                                           : 0,
                                 at, out, count);
        --at->path.depth;
    }
    return count;
}

static size_t argument_integers(const NLSemanticContext *c,
                                const NLFunctionEntry *f,
                                const NLValueId *values, ArgumentInteger *out)
{
    size_t count = 0;
    for (size_t i = 0; i < f->count; ++i) {
        ArgumentInteger at = {.parameter = i};
        count =
            package_integers(c, f->parameters[i], values[i], &at, out, count);
    }
    return count;
}

#include "entry_premise_internal.h"

static void summary_begin(Check *definition, size_t function,
                          const NLValueId *values, size_t places,
                          NLSourceSpan span, SummaryDraft *draft)
{
    const NLSemanticContext *const c = definition->context;
    if (!c->summaries || !c->summaries->collecting)
        return;
    const NLFunctionEntry *const f = &c->functions[function - 1];
    draft->lent = lent_places(c, f->parameters, values, f->count);
    draft->since = c->summaries->log.clock;
    draft->places = places;
    draft->function = function;
    draft->values = values;
    /* No definition is refused for want of an answer, and none takes much
     * longer for one. */
    draft->room = 100000;
    ArgumentInteger origins[SUMMARY_ORIGINS];
    const size_t count = argument_integers(c, f, values, origins);
    for (size_t i = 0; i < count; ++i) {
        NLValueId id = symbolic_part(definition, values[origins[i].parameter],
                                     &origins[i].path, span);
        if (id && nl_heap_array_type(c, c->values[id - 1].type))
            id = c->values[id - 1].length_value;
        if (id)
            c->values[id - 1].scalar_bounds.from = UINT32_C(1) << i;
    }
    c->summaries->draft = draft;
}

static void summary_end(const NLSemanticContext *c, SummaryDraft *draft)
{
    if (c && c->summaries)
        c->summaries->draft = NULL;
    free(draft->lent.places);
    free(draft->exits.parts);
    free(draft->breaks.parts);
}

/* Whether the first of two unsigned numbers is not above the second. */
static bool number_at_most(const Check *check, NLCheckedNodeId low,
                           NLCheckedNodeId high, bool ends)
{
    Check probe = *check;
    /* What a loop keeps is for the program to ask first. Before the end of the
     * body, more of it would take the place of what the check still needs. */
    probe.reads_only = !ends;
    const NLSemanticContext *const c = check->context;
    const NLSemanticValueView
        a = c->values[view(&probe, high)->results[0].value - 1],
        b = c->values[view(&probe, low)->results[0].value - 1];
    const NLIntegerType *const type =
        nl_integer_kind(c->types[a.type - 1].view.kind);
    bool known;
    size_t bits;
    if (!type || type->family != NL_INTEGER_UNSIGNED)
        return false;
    const NLIntegerEvaluation told =
        nl_integer_eval(type, NL_INTEGER_SUB, a, b, &known, &bits);
    if (told == NL_INTEGER_PROVEN)
        return true;
    const bool holds = integer_precondition_on_path(
        &probe, type, NL_INTEGER_SUB, told, high, low, a, b, NULL);
    c->summaries->failed |= probe.status == NL_CHECK_OUT_OF_MEMORY;
    return holds;
}

/* Whether a number is not above the length of a span, or is below it. */
static bool number_in_length(const Check *check, NLCheckedNodeId number,
                             NLCheckedNodeId span, bool below, bool ends)
{
    Check probe = *check;
    probe.reads_only = !ends;
    bool holds = false;
    if (!nl_integer_in_length(probe.artifact, probe.context, number, span,
                              below, ends, checked_path(&probe), &holds))
        check->context->summaries->failed = true;
    return holds;
}

/* The parameters that a number is not above, and not below. */
static void number_order(const Check *check, SummaryDraft *draft,
                         NLCheckedResult number, bool ends, Relation *out)
{
    const NLFunctionEntry *const f =
        &check->context->functions[draft->function - 1];
    const size_t count = check->artifact->count;
    bool *const failed = &check->context->summaries->failed;
    /* The question needs an operand that names each number. */
    NLCheckedNodeView operand = {.kind = NL_CHECKED_IDENTIFIER,
                                 .type = number.type,
                                 .result_count = 1,
                                 .results = {number}};
    NLCheckedNodeId id, other;
    if (!nl_integer_kind(check->context->types[number.type - 1].view.kind))
        return;
    /* The work does not count as the program's. The fragment that the check
     * began with counts it, also where this exit is in an arm or a loop. */
    NLCheckedFragment *const first = nl_checked_first_fragment(check->artifact);
    const size_t work = first->proof_work, limit = first->proof_limit;
    size_t *const room = first->proof_room;
    NLCheckStatus status = nl_checked_add(check->artifact, operand, &id);
    *failed |= status == NL_CHECK_OUT_OF_MEMORY;
    if (status != NL_CHECK_OK)
        return;
    first->proof_limit = 0;
    first->proof_room = &draft->room;
    for (size_t i = 0; i < f->count && i < 32 && draft->room; ++i) {
        operand.results[0].value = draft->values[i];
        operand.type = operand.results[0].type = f->parameters[i];
        const bool span =
            check->context->types[f->parameters[i] - 1].view.kind ==
                NL_TYPE_SPAN &&
            check->context->types[number.type - 1].view.kind == NL_TYPE_USIZE;
        if (!draft->values[i] || !(span || f->parameters[i] == number.type))
            continue;
        status = nl_checked_add(check->artifact, operand, &other);
        *failed |= status == NL_CHECK_OUT_OF_MEMORY;
        if (status != NL_CHECK_OK)
            break;
        if (span) {
            const bool in = number_in_length(check, id, other, false, ends);
            out->in_length |= (uint32_t)in << i;
            if (in && number_in_length(check, id, other, true, ends))
                out->below_length |= UINT32_C(1) << i;
            continue;
        }
        const bool same = nl_integer_same_copy(check->artifact, check->context,
                                               number.value, draft->values[i]);
        if (same || number_at_most(check, id, other, ends))
            out->at_most |= UINT32_C(1) << i;
        if (same || number_at_most(check, other, id, ends))
            out->at_least |= UINT32_C(1) << i;
    }
    first->proof_work = work;
    first->proof_limit = limit;
    first->proof_room = room;
    nl_checked_drop(check->artifact, count);
}

/* The order of each number in a result, as far as one is there. */
static void parts_order(const Check *check, SummaryDraft *draft, NLValueId id,
                        bool ends, EffectPath *path, Relations *out)
{
    const NLSemanticContext *const c = check->context;
    bool *const failed = &c->summaries->failed;
    if (!id || nl_integer_unentered(c->values[id - 1]))
        return;
    const NLSemanticValueView v = c->values[id - 1];
    const NLSemanticTypeKind kind = c->types[v.type - 1].view.kind;
    if (nl_integer_kind(kind)) {
        Relation found = {.path = *path};
        number_order(check, draft, (NLCheckedResult){v.type, id}, ends, &found);
        if (!relation_told(&found))
            return;
        Relation *known = (Relation *)relation_at(out, path);
        if (!known) {
            if (!grow(&out->parts, &out->count, sizeof(found), failed))
                return;
            known = &out->parts[out->count - 1];
            *known = (Relation){.path = *path};
        }
        known->at_most = found.at_most;
        known->at_least = found.at_least;
        known->in_length = found.in_length;
        known->below_length = found.below_length;
        return;
    }
    const bool sum = kind == NL_TYPE_SUM;
    if (path->depth || (!sum && !v.field_count))
        return;
    const size_t parts =
        sum ? c->types[v.type - 1].view.variant_count : v.field_count;
    for (size_t i = 0; i < parts; ++i) {
        path->steps[path->depth++] = i;
        parts_order(check, draft,
                    !sum        ? v.fields[i]
                    : v.variant ? (v.variant == i + 1 ? v.sum_payload : 0)
                                : nl_sem_payload_bounds(&v, i + 1),
                    ends, path, out);
        --path->depth;
    }
}

/* Two ways to look at one result: what either of them tells holds. */
static void relations_also(Relations *known, const Relations *more,
                           bool *failed)
{
    for (size_t i = 0; i < more->count; ++i) {
        const Relation *const at = &more->parts[i];
        Relation *r = (Relation *)relation_at(known, &at->path);
        if (!r && grow(&known->parts, &known->count, sizeof(*r), failed)) {
            r = &known->parts[known->count - 1];
            *r = (Relation){.path = at->path};
        }
        if (!r)
            continue;
        r->same = r->same ? r->same : at->same;
        r->at_most |= at->at_most;
        r->at_least |= at->at_least;
        r->in_length |= at->in_length;
        r->below_length |= at->below_length;
        if (!relation_told(r)) /* it is the last one */
            --known->count;
    }
}

/* Every Return and the end of the body tell what they give back. The order of
 * two numbers can be known at an exit and not at the join behind it. */
static void summary_exit(Check *check, NLCheckedNodeId expression, bool ends,
                         bool breaks)
{
    const NLSemanticContext *const c = check->context;
    SummaryDraft *const draft =
        c->summaries && !check->caller ? c->summaries->draft : NULL;
    if (!draft)
        return;
    /* What an exit would tell that no execution takes is not known. No program
     * is known to come here, so its function just has no summary. */
    if (check->paths && check->paths->impossible) {
        note_unnamed_effect(check);
        return;
    }
    const NLCheckedNodeView *const n = view(check, expression);
    const NLCheckedResult given =
        n->result_count == 1 ? n->results[0] : (NLCheckedResult){0};
    if (given.value && nl_integer_unentered(c->values[given.value - 1])) {
        note_unnamed_effect(check);
        return;
    }
    bool *const failed = &c->summaries->failed;
    /* These questions are not the program's. An arm that one of them finds to
     * be never entered is not told about. */
    NLUnenteredArms *const unentered = c->unentered;
    check->context->unentered = NULL;
    Relations found = {0};
    EffectPath path = {0};
    const NLFunctionEntry *const f = &c->functions[draft->function - 1];
    relations_of(check, given.value, f->parameters, draft->values, f->count,
                 &path, &found, failed);
    parts_order(check, draft, given.value, ends, &path, &found);
    check->context->unentered = unentered;
    if (ends && draft->breaks_out)
        relations_also(&found, &draft->breaks, failed);
    Relations *const exits = breaks ? &draft->breaks : &draft->exits;
    bool *const leaves = breaks ? &draft->breaks_out : &draft->leaves;
    if (*leaves) {
        relations_meet(exits, &found, failed);
        free(found.parts);
    } else {
        *exits = found;
    }
    *leaves = true;
}

/* The one value that a body returns, or zero. */
static NLValueId body_value(Check *body)
{
    if (body->terminated)
        return body->returned.value;
    const NLCheckedNodeView *const root = view(body, body->artifact->root);
    return root->result_count ? root->results[0].value : 0;
}

static void summary_add(Check *definition, size_t function,
                        const NLValueId *values, SummaryDraft *draft)
{
    const NLSemanticContext *const c = definition->context;
    NLSummaries *const all = c->summaries;
    FunctionSummary *const s =
        all && all->collecting ? summary_of(all, function) : NULL;
    if (!s)
        return;
    const NLFunctionEntry *const f = &c->functions[function - 1];
    effects_add(&s->effects, &all->log, draft->since, &draft->lent,
                draft->places);
    if (definition->terminated &&
        !nl_control_exits_count(definition->artifact->exits))
        return;
    Relations found = {0};
    EffectPath path = {0};
    relations_of(definition, body_value(definition), f->parameters, values,
                 f->count, &path, &found, &all->failed);
    if (draft->leaves)
        relations_also(&found, &draft->exits, &all->failed);
    if (s->returns) {
        relations_meet(&s->relations, &found, &all->failed);
        free(found.parts);
    } else {
        s->relations = found;
    }
    s->returns = true;
}

/* The definition took every two arguments for different places, except spans of
 * one element type, which share one Array there. */
static bool needs_apart(const NLSemanticContext *c, const NLFunctionEntry *f,
                        size_t a, size_t b)
{
    const NLSemanticTypeView
        x = c->types[foreign_carrier(c, f->parameters[a]) - 1].view,
        y = c->types[foreign_carrier(c, f->parameters[b]) - 1].view;
    const bool spans = x.kind == NL_TYPE_SPAN && y.kind == NL_TYPE_SPAN;
    return a != b && (x.kind == NL_TYPE_REF || x.kind == NL_TYPE_SPAN) &&
           (y.kind == NL_TYPE_REF || y.kind == NL_TYPE_SPAN) &&
           (x.access == NL_ACCESS_WRITE || y.access == NL_ACCESS_WRITE) &&
           !(spans && x.target == y.target);
}

/* Writes the way from a value of this type, such as data[] or left.used. What
 * the present variant holds is a question mark. */
static void place_write(FILE *out, const NLSemanticContext *c, NLTypeId type,
                        const EffectPath *path)
{
    fputs("\"place\":\"", out);
    if (!path->depth)
        fputc('.', out);
    for (size_t i = 0; i < path->depth; ++i) {
        const NLTypeEntry *const t = type ? &c->types[type - 1] : NULL;
        const size_t step = path->steps[i];
        type = 0;
        if (step == EFFECT_PAYLOAD) {
            fputc('?', out);
            for (size_t v = 0, held = 0; t && v < t->view.variant_count; ++v)
                if (t->variant_types[v])
                    type = held++ ? 0 : t->variant_types[v];
        } else if (step == EFFECT_ELEMENT) {
            fputs("[]", out);
            type = t ? t->view.target : 0;
        } else if (t && t->view.kind == NL_TYPE_ARRAY) {
            fprintf(out, "[%zu]", step);
            type = t->view.target;
        } else if (t && t->view.kind == NL_TYPE_SUM) {
            fprintf(out, "?%s", t->variant_names[step]);
            type = t->variant_types[step];
        } else if (t && step < t->view.field_count) {
            fprintf(out, "%s%s", i ? "." : "", t->field_names[step]);
            type = t->field_types[step];
        } else {
            fprintf(out, ".%zu", step);
        }
    }
    fputc('"', out);
}

static void effect_write(FILE *out, const NLSemanticContext *c,
                         const NLFunctionEntry *f, const SummaryEffect *e)
{
    static const char *const kinds[] = {[EFFECT_CHANGE] = "Change",
                                        [EFFECT_EXCHANGE] = "Exchange",
                                        [EFFECT_END] = "End"};
    const NLTypeId lender = foreign_carrier(c, f->parameters[e->parameter]);
    const NLSemanticTypeView t = c->types[lender - 1].view;
    fprintf(out, "{\"kind\":\"%s\",\"parameter\":\"%s\",", kinds[e->kind],
            f->body->parameter_names[e->parameter]);
    place_write(out, c, t.kind == NL_TYPE_SPAN ? lender : t.target, &e->path);
    fputc('}', out);
}

static void reason_write(FILE *out, const char *name, const char *reason)
{
    if (reason)
        fprintf(out, ",\"%s\":\"%s\"", name, reason);
    else
        fprintf(out, ",\"%s\":null", name);
}

static void origins_write(FILE *out, const NLSemanticContext *c,
                          const NLFunctionEntry *f, const char *name,
                          uint32_t from)
{
    const NLValueId values[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    ArgumentInteger origins[SUMMARY_ORIGINS];
    const size_t count = argument_integers(c, f, values, origins);
    if (!from)
        return;
    fprintf(out, ",\"%s\":[", name);
    const char *next = "";
    for (size_t i = 0; i < count; ++i) {
        const ArgumentInteger *const o = &origins[i];
        if (!(from >> i & 1))
            continue;
        fprintf(out, "%s{\"parameter\":\"%s\",", next,
                f->body->parameter_names[o->parameter]);
        place_write(out, c, f->parameters[o->parameter], &o->path);
        fputc('}', out);
        next = ",";
    }
    fputc(']', out);
}

/* The parameters that bound a number, except the one that it is. */
static void order_write(FILE *out, const char *name, char *const *names,
                        uint32_t parameters, size_t same)
{
    if (same)
        parameters &= ~(UINT32_C(1) << (same - 1));
    const char *next = "";
    if (parameters)
        fprintf(out, ",\"%s\":[", name);
    for (size_t i = 0; parameters >> i; ++i)
        if (parameters >> i & 1) {
            fprintf(out, "%s\"%s\"", next, names[i]);
            next = ",";
        }
    if (parameters)
        fputc(']', out);
}

/* Where no caller can go by the summary, it says that the effects, the
 * relations and whether the function returns are unknown, and not that there
 * are none. */
static void summary_write(FILE *out, const NLSemanticContext *c,
                          const NLFunctionEntry *f, const FunctionSummary *s)
{
    char *const *const names = f->body->parameter_names;
    const bool known = s->collected && !s->unused;
    fprintf(out, "{\"function\":\"%s\",\"collected\":%s", f->name,
            s->collected ? "true" : "false");
    reason_write(out, "unused", s->unused);
    fprintf(out, ",\"shown\":%s",
            s->unused && premises_suffice(c, f, s) ? "true" : "false");
    fputs(",\"premises\":[", out);
    const char *next = "";
    /* The effects and the relations are those of one case: the arguments share
     * storage in no way that can matter. Another case is another summary. */
    bool apart = false;
    for (size_t i = 0; known && i < f->count; ++i) {
        const NLSemanticTypeView t =
            c->types[foreign_carrier(c, f->parameters[i]) - 1].view;
        if (t.kind != NL_TYPE_REF && t.kind != NL_TYPE_SPAN)
            continue;
        fprintf(out, "%s{\"%s\":\"%s\"}", next,
                t.access == NL_ACCESS_WRITE ? "live to write" : "live to read",
                names[i]);
        next = ",";
        for (size_t j = 0; j < i; ++j)
            if (needs_apart(c, f, i, j)) {
                fprintf(out, ",{\"apart\":[\"%s\",\"%s\"]}", names[j],
                        names[i]);
                apart = true;
            }
    }
    fputs("],\"assumed\":[", out);
    premises_write(out, c, f, s);
    fprintf(out, "],\"holds\":\"%s\",\"effects_known\":%s,\"effects\":[",
            !known  ? "unknown"
            : apart ? "apart"
                    : "always",
            known ? "true" : "false");
    for (size_t i = 0; known && i < s->effects.count; ++i) {
        fputs(i ? "," : "", out);
        effect_write(out, c, f, &s->effects.effects[i]);
    }
    fprintf(out, "],\"returns\":%s,\"relations_known\":%s,\"relations\":[",
            !known       ? "null"
            : s->returns ? "true"
                         : "false",
            known ? "true" : "false");
    for (size_t i = 0; known && i < s->relations.count; ++i) {
        const Relation *const r = &s->relations.parts[i];
        fputs(i ? ",{" : "{", out);
        place_write(out, c, f->result, &r->path);
        if (r->ranged) /* in the order of the type: 0 is its least value */
            fprintf(out, ",\"from\":%llu,\"to\":%llu",
                    (unsigned long long)r->range.lower,
                    (unsigned long long)r->range.upper);
        if (!r->same)
            origins_write(out, c, f, "one_of", r->from);
        origins_write(out, c, f, "length_one_of", r->length_from);
        if (r->same)
            fprintf(out, ",\"entry_value_of\":\"%s\"", names[r->same - 1]);
        if (r->variant)
            fprintf(out, ",\"variant\":%zu", r->variant);
        if (r->absent)
            fprintf(out, ",\"absent_variants\":%" PRIu64, r->absent);
        order_write(out, "at_most", names, r->at_most, r->same);
        order_write(out, "at_least", names, r->at_least, r->same);
        order_write(out, "at_most_length", names,
                    r->in_length & ~r->below_length, 0);
        order_write(out, "below_length", names, r->below_length, 0);
        fputc('}', out);
    }
    fputs("]}\n", out);
}

/* The definition is checked in every way. Before this, nothing is known. */
static void summary_complete(const NLSemanticContext *c, size_t function)
{
    FunctionSummary *const s = c->summaries && c->summaries->collecting
                                   ? summary_of(c->summaries, function)
                                   : NULL;
    const NLFunctionEntry *const f = &c->functions[function - 1];
    if (!s)
        return;
    s->unused = summary_unused(c, f);
    if (!s->unused && s->effects.unknown)
        s->unused = "an effect has no name";
    s->collected = true;
    premises_end(c, s);
    /* An audit opens the bodies all the same, and compares. */
    s->shown = !c->summaries->lines && s->unused && premises_suffice(c, f, s);
    if (c->summaries->lines && !c->summaries->weakened)
        summary_write(c->summaries->lines, c, f, s);
    if (!summary_body(c, f, s))
        c->summaries->failed = true;
}

/* ---- A call, by its summary and by its body ---- */

typedef struct {
    size_t function;     /* whose summary is compared, or zero */
    const char *skipped; /* why it is not */
    const char *denied;  /* how the check of the body refuses the call */
    Lent lent;
    NLValueId values[NL_SEMANTIC_MAX_PARAMETERS];
    NLValueId *before; /* what each place held */
    FILE *premises;    /* written before the call */
    /* Of a call inside of a definition (carried_premise_internal.h). */
    bool inside, unreached;
    Premise *carried, *earlier;
    size_t carried_count, earlier_count;
    const char *carries; /* why not, or NULL */
    bool *touched, *lived;
    bool opens; /* they do not all hold */
    size_t places, since;
    size_t confirmed;
    SummaryReasons wrong; /* the check of the body says something else */
    SummaryReasons open;  /* the check of the body does not know */
} SummaryCall;

/* Whether two arguments can name the same storage. */
static bool lent_meet(const NLSemanticContext *c, const LentPlace *a,
                      const LentPlace *b)
{
    const NLSemanticPlaceView p = c->places[a->place - 1],
                              q = c->places[b->place - 1];
    /* The root that an author vouches for can be any other one. */
    if (c->places[outermost_place(c, a->place) - 1].unreached ||
        c->places[outermost_place(c, b->place) - 1].unreached)
        return true;
    const bool parts = a->span && a->end <= p.fixed_field_count,
               others = b->span && b->end <= q.fixed_field_count;
    for (size_t i = parts ? a->start : 0; i < (parts ? a->end : 1); ++i)
        for (size_t j = others ? b->start : 0; j < (others ? b->end : 1); ++j)
            if (nl_fixed_overlap(c, parts ? p.fixed_fields[i] : a->place,
                                 others ? q.fixed_fields[j] : b->place))
                return true;
    return false;
}

static bool arguments_apart(const NLSemanticContext *c,
                            const NLFunctionEntry *f, const Lent *lent)
{
    for (size_t i = 0; i < lent->count; ++i)
        for (size_t j = 0; j < i; ++j)
            if (needs_apart(c, f, lent->places[i].parameter,
                            lent->places[j].parameter) &&
                lent_meet(c, &lent->places[i], &lent->places[j]))
                return false;
    return true;
}

/* Exchange names the owner slot, never its elements. Only an exact path of
 * fixed fields from the actual write ref can name such a slot here. */
static NLPlaceId exchange_place(const NLSemanticContext *c,
                                const LentPlace *lent, const EffectPath *path)
{
    if (lent->span || !lent->writable)
        return 0;
    NLPlaceId place = lent->place;
    for (size_t depth = 0; depth < path->depth; ++depth) {
        const NLSemanticPlaceView *const parent = &c->places[place - 1];
        const size_t field = path->steps[depth];
        if (field >= parent->fixed_field_count)
            return 0;
        place = parent->fixed_fields[field];
    }
    const NLSemanticPlaceView *const owner = &c->places[place - 1];
    return heap_field_place(c, *owner) && nl_fixed_live(c, place) ? place : 0;
}

/* Whether the caller, and every body that is open around it, can take this
 * effect on a place. */
static bool effect_allowed(Check *probe, NLPlaceId place, const LentPlace *lent,
                           const EffectPath *path, size_t depth,
                           NLSourceSpan span)
{
    const NLSemanticContext *const c = probe->context;
    const NLSemanticPlaceView p = c->places[place - 1];
    if (depth == path->depth ||
        (path->steps[depth] == EFFECT_PAYLOAD && !p.payload_occurrence) ||
        (path->steps[depth] != EFFECT_PAYLOAD && !p.fixed_field_count)) {
        /* Elements that the Array does not have are no place at all. */
        if (depth < path->depth && path->steps[depth] == EFFECT_ELEMENT)
            return true;
        return element_change_allowed(probe, place, lent->value, span) &&
               (!nl_heap_array_type(c, p.type) || !heap_array_user(c, place));
    }
    const size_t step = path->steps[depth];
    if (step == EFFECT_PAYLOAD)
        return effect_allowed(
            probe, c->occurrences[p.payload_occurrence - 1].payload_place, lent,
            path, depth + 1, span);
    for (size_t i = 0; i < p.fixed_field_count; ++i) {
        if (step != EFFECT_ELEMENT
                ? i != step
                : !depth && lent->span && (i < lent->start || i >= lent->end))
            continue;
        if (!effect_allowed(probe, p.fixed_fields[i], lent, path, depth + 1,
                            span))
            return false;
    }
    return true;
}

static bool summary_effect_allowed(Check *probe, const LentPlace *lent,
                                   const SummaryEffect *effect,
                                   NLSourceSpan span)
{
    if (effect->kind != EFFECT_EXCHANGE)
        return effect_allowed(probe, lent->place, lent, &effect->path, 0, span);
    const NLSemanticContext *const c = probe->context;
    const NLPlaceId place = exchange_place(c, lent, &effect->path);
    return place && element_change_allowed(probe, place, lent->value, span) &&
           !heap_array_user(c, place);
}

/* Why the summary alone refuses the call, or NULL. */
static const char *summary_refuses(const Check *check, const NLFunctionEntry *f,
                                   const FunctionSummary *s, const Lent *lent,
                                   NLSourceSpan span)
{
    if (lent->failed)
        return "an argument names no single place";
    if (!arguments_apart(check->context, f, lent))
        return "two arguments can name the same storage";
    /* The questions below tell their answer as a diagnostic. */
    Check probe = *check;
    const char *refused = NULL;
    for (size_t i = 0; !refused && i < lent->count; ++i)
        if (!reference_live(&probe, lent->places[i].value, span) ||
            conflicts(&probe, lent->places[i].place, PLACE_ACCESS,
                      lent->places[i].value, span))
            refused = "an argument is not live";
    for (size_t i = 0; !refused && i < s->effects.count; ++i)
        for (size_t j = 0; !refused && j < lent->count; ++j)
            if (lent->places[j].parameter == s->effects.effects[i].parameter &&
                !summary_effect_allowed(&probe, &lent->places[j],
                                        &s->effects.effects[i], span))
                refused = "an effect meets what the caller still uses";
    check->context->summaries->failed |= probe.status == NL_CHECK_OUT_OF_MEMORY;
    return refused;
}

/* The line and the column in the input of a byte of a body. */
static void position_write(const NLSummaries *all, const char *name,
                           const NLFunctionBody *body, size_t byte)
{
    size_t line, column;
    if (nl_source_position(all->source, body->start + byte, &line, &column))
        fprintf(all->lines, ",\"%s\":\"%zu:%zu\"", name, line, column);
}

#include "carried_premise_internal.h"

static void summary_call_begin(Check *check, NLCheckedNodeId id,
                               const NLFunctionEntry *f,
                               const NLCheckedNodeId *arguments,
                               SummaryCall *call)
{
    const size_t function = view(check, id)->function;
    const NLSourceSpan span = view(check, id)->span;
    const NLSemanticContext *const c = check->context;
    NLSummaries *const all = c->summaries;
    ++all->calls;
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *const a = view(check, arguments[i]);
        call->values[i] = a->result_count == 1 ? a->results[0].value : 0;
    }
    call->lent = lent_places(c, f->parameters, call->values, f->count);
    call->places = c->place_count;
    call->since = all->log.clock;
    call->before = malloc((c->place_count + 1) * sizeof(*call->before));
    if (!call->before) {
        all->failed = true;
        return;
    }
    for (size_t i = 0; i < c->place_count; ++i)
        call->before[i] = c->places[i].current_value;
    FunctionSummary *const s = summary_of(all, function);
    if (!s)
        return;
    call_premises(check, f, s, call, span);
    const char *const unused = s->unused      ? s->unused
                               : s->collected ? NULL
                                              : summary_unused(c, f);
    if (unused || !s->collected) {
        call->skipped = unused ? unused : "its own check is refused";
        summary_count(&all->unused, call->skipped);
        return;
    }
    call->skipped = summary_refuses(check, f, s, &call->lent, span);
    if (call->skipped)
        summary_count(&all->refused, call->skipped);
    else
        call->function = function;
}

/* One thing that the summary says and the check of the body does not. */
static void summary_wrong(const NLSemanticContext *c, SummaryCall *call,
                          const NLFunctionEntry *f, const char *what,
                          NLTypeId type, const EffectPath *path)
{
    FILE *const out = c->summaries->lines;
    summary_count(&call->wrong, what);
    fprintf(out, "{\"SUMMARY-WRONG\":\"%s\",\"function\":\"%s\",", what,
            f->name);
    place_write(out, c, type, path);
    fputs("}\n", out);
}

/* Whether an effect here explains that a place holds something else. A world
 * also gives a new package to a sum of which only the payload changed. */
static bool explains(const EffectPath *effect, const EffectPath *changed)
{
    return path_begins(changed, effect) ||
           (path_begins(effect, changed) &&
            effect->steps[changed->depth] == EFFECT_PAYLOAD);
}

/* Whether the place is one of the elements that the span can have, or a part
 * of one. Every other lent place has all of its parts. */
static bool lent_part(const NLSemanticContext *c, const LentPlace *lent,
                      NLPlaceId place)
{
    if (!lent->span || lent->end == SIZE_MAX)
        return true;
    for (NLPlaceId p = place; p;) {
        const NLSemanticPlaceView *const at = &c->places[p - 1];
        if (at->parent_aggregate == lent->place)
            return at->parent_field_index >= lent->start &&
                   at->parent_field_index < lent->end;
        p = at->parent_aggregate ? at->parent_aggregate : at->parent_sum;
    }
    return true;
}

/* The values that one number can have, in the order of its type. */
static NLIntegerRange known_range(const NLSemanticContext *c, NLValueId id)
{
    const NLSemanticValueView v = c->values[id - 1];
    const NLIntegerType *const type =
        nl_integer_kind(c->types[v.type - 1].view.kind);
    if (!type)
        return v.scalar_known ? (NLIntegerRange){v.scalar_value, v.scalar_value}
                              : (NLIntegerRange){0, 1};
    return nl_integer_value_range(
        type, v, nl_integer_carried_range(v, nl_integer_type_range(type)));
}

/* Whether no value of the first package is one of the second. */
static bool differs(const NLSemanticContext *c, NLValueId a, NLValueId b)
{
    if (!a || !b || nl_integer_unentered(c->values[a - 1]) ||
        nl_integer_unentered(c->values[b - 1]))
        return false;
    const NLSemanticValueView v = c->values[a - 1], w = c->values[b - 1];
    const NLSemanticTypeKind kind = c->types[v.type - 1].view.kind;
    if (kind == NL_TYPE_BOOL || nl_integer_kind(kind))
        return nl_integer_range_empty(
            nl_integer_range_intersect(known_range(c, a), known_range(c, b)));
    if (v.variant && w.variant)
        return v.variant != w.variant ||
               differs(c, v.sum_payload, w.sum_payload);
    for (size_t i = 0; i < v.field_count && i < w.field_count; ++i)
        if (differs(c, v.fields[i], w.fields[i]))
            return true;
    return false;
}

/* The places that hold something else now. A package around them is new as
 * well, and tells nothing. */
static void compare_storage(const Check *check, const NLFunctionEntry *f,
                            SummaryCall *call, const EffectSet *effects)
{
    const NLSemanticContext *const c = check->context;
    NLSummaries *const all = c->summaries;
    for (size_t i = 0; i < call->places; ++i) {
        const NLSemanticPlaceView *const p = &c->places[i];
        NLPlaceId root;
        EffectPath path, from;
        if (p->current_value == call->before[i] ||
            (p->fixed_field_count && p->current_value) ||
            !effect_locate(c, i + 1, &root, &path))
            continue;
        bool noted = all->log.unknown > call->since;
        for (const Effect *e = all->log.newest;
             !noted && e && e->last > call->since; e = e->older)
            noted = e->root == root && explains(&e->path, &path);
        if (!noted)
            summary_wrong(c, call, f, "a place changed and no effect was noted",
                          c->places[root - 1].type, &path);
        bool told = !effects, beside = false;
        for (size_t k = 0; !told && k < call->lent.count; ++k) {
            const LentPlace *const lent = &call->lent.places[k];
            if (!path_from(lent, root, &path, &from))
                continue;
            bool changes = false;
            for (size_t j = 0; !changes && j < effects->count; ++j)
                changes = effects->effects[j].parameter == lent->parameter &&
                          explains(&effects->effects[j].path, &from);
            told = changes && lent_part(c, lent, i + 1);
            beside |= changes && !told;
        }
        /* The body does not know which elements its span has. */
        if (!told && beside && !differs(c, call->before[i], p->current_value))
            summary_count(&call->open, "an element beside a lent span");
        else if (!told)
            summary_wrong(c, call, f, "a place changed that the summary keeps",
                          c->places[root - 1].type, &path);
    }
}

/* The type of what a path of an effect leads to, or zero. */
static NLTypeId type_along(const NLSemanticContext *c, NLTypeId type,
                           const EffectPath *path)
{
    for (size_t i = 0; type && i < path->depth; ++i) {
        const NLTypeEntry *const t = &c->types[type - 1];
        const size_t step = path->steps[i];
        type = step == EFFECT_ELEMENT            ? t->view.target
               : step == EFFECT_PAYLOAD          ? 0
               : t->view.kind == NL_TYPE_SUM     ? t->variant_types[step]
               : t->view.kind != NL_TYPE_NOMINAL ? 0
               : step < t->view.field_count      ? t->field_types[step]
                                                 : 0;
    }
    return type;
}

/* Whether the summary has an effect around this place, or on every part of it.
 * A definition that was proved by the summaries of what it calls can name the
 * fields where its body writes the whole. */
static bool effect_told(const NLSemanticContext *c, const EffectSet *effects,
                        size_t parameter, EffectKind kind,
                        const EffectPath *path, NLTypeId type)
{
    for (size_t i = 0; i < effects->count; ++i)
        if (effects->effects[i].parameter == parameter &&
            effects->effects[i].kind == kind &&
            path_begins(path, &effects->effects[i].path))
            return true;
    const NLSemanticTypeView t =
        type ? c->types[type - 1].view : (NLSemanticTypeView){0};
    const size_t parts = t.kind == NL_TYPE_NOMINAL ? t.field_count
                         : t.kind == NL_TYPE_ARRAY ? 1
                                                   : 0;
    if (!parts || path->depth == EFFECT_DEPTH)
        return false;
    for (size_t i = 0; i < parts; ++i) {
        EffectPath part = *path;
        const bool element = t.kind == NL_TYPE_ARRAY;
        part.steps[part.depth++] = element ? EFFECT_ELEMENT : i;
        if (!effect_told(c, effects, parameter, kind, &part,
                         element ? t.target
                                 : c->types[type - 1].field_types[i]))
            return false;
    }
    return true;
}

/* The effects of this call, noted on the way. */
static void compare_effects(const Check *check, const NLFunctionEntry *f,
                            SummaryCall *call, const EffectSet *effects)
{
    const NLSemanticContext *const c = check->context;
    const EffectLog *const log = &c->summaries->log;
    if (log->unknown > call->since)
        summary_count(&call->open, "an effect of the body has no name");
    for (const Effect *e = log->newest; e && e->last > call->since;
         e = e->older) {
        bool told = e->root > call->places;
        for (size_t k = 0; !told && k < call->lent.count; ++k) {
            const LentPlace *const lent = &call->lent.places[k];
            EffectPath from;
            if (!path_from(lent, e->root, &e->path, &from))
                continue;
            told = effect_told(c, effects, lent->parameter, e->kind, &from,
                               type_along(c, c->places[e->root - 1].type,
                                          from.depth ? &e->path : &lent->path));
        }
        if (!told)
            summary_wrong(c, call, f,
                          "an effect that the summary does not have",
                          c->places[e->root - 1].type, &e->path);
    }
}

/* Whether facts of the caller, or of one around it, contradict each other. No
 * execution gets to the call then, and it tells nothing. */
static bool never_reached(const Check *check, const SummaryCall *call,
                          size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (call->values[i] &&
            nl_integer_unentered(check->context->values[call->values[i] - 1]))
            return true;
    for (const Check *open = check; open; open = open->caller) {
        Check probe = *open;
        NLIntegerPath path = checked_path(&probe);
        path.finds = false;
        path.unentered = NULL;
        bool unentered = false;
        if (!nl_integer_linear_unentered(open->artifact, open->context, path,
                                         &unentered))
            check->context->summaries->failed = true;
        if (unentered)
            return true;
    }
    return false;
}

/* One relation is denied, held or left open by the check of the body. */
static void relation_count(const Check *check, SummaryCall *call,
                           const NLFunctionEntry *f, const Relation *r,
                           bool denied, bool held, const char *what)
{
    if (denied && never_reached(check, call, f->count))
        summary_count(&call->open, "a call that nothing gets to");
    else if (denied)
        summary_wrong(check->context, call, f, what, f->result, &r->path);
    else if (held)
        ++call->confirmed;
    else
        summary_count(&call->open, what);
}

/* The result has to be able to be one of the integers that it is a Copy of. */
static void compare_origins(const Check *check, const NLFunctionEntry *f,
                            SummaryCall *call, const Relation *r, NLValueId id,
                            uint32_t from)
{
    const NLSemanticContext *const c = check->context;
    ArgumentInteger origins[SUMMARY_ORIGINS];
    const size_t count = argument_integers(c, f, call->values, origins);
    if (!id || !from)
        return;
    const NLIntegerRange now = known_range(c, id);
    bool meets = false, inside = false;
    for (size_t i = 0; i < count; ++i) {
        if (!(from >> i & 1))
            continue;
        if (!origins[i].value)
            return; /* this call does not tell it */
        const NLIntegerRange one = known_range(c, origins[i].value);
        meets |= !nl_integer_range_empty(nl_integer_range_intersect(now, one));
        inside |= now.lower >= one.lower && now.upper <= one.upper;
    }
    relation_count(check, call, f, r, !meets, inside,
                   "an integer of a result that is one of the arguments");
}

static void compare_relations(const Check *check, const NLFunctionEntry *f,
                              SummaryCall *call, const Relations *known,
                              NLValueId result)
{
    const NLSemanticContext *const c = check->context;
    for (size_t i = 0; i < known->count; ++i) {
        const Relation *const r = &known->parts[i];
        NLValueId id = result;
        /* A part of a variant that the result may not have. An order that the
         * values deny then says that it does not have it. */
        bool perhaps = false;
        for (size_t k = 0; id && k < r->path.depth; ++k) {
            const NLSemanticValueView *const v = &c->values[id - 1];
            const size_t step = r->path.steps[k];
            perhaps |=
                c->types[v->type - 1].view.kind == NL_TYPE_SUM && !v->variant;
            id = c->types[v->type - 1].view.kind != NL_TYPE_SUM
                     ? (step < v->field_count ? v->fields[step] : 0)
                 : v->variant ? (v->variant == step + 1 ? v->sum_payload : 0)
                              : nl_sem_payload_bounds(v, step + 1);
        }
        /* The part belongs to a variant that this call does not return. */
        if (!id || nl_integer_unentered(c->values[id - 1]))
            continue;
        if (r->ranged) {
            const NLIntegerRange now = known_range(c, id);
            relation_count(check, call, f, r,
                           nl_integer_range_empty(
                               nl_integer_range_intersect(now, r->range)),
                           now.lower >= r->range.lower &&
                               now.upper <= r->range.upper,
                           "the range of a result");
        }
        compare_origins(check, f, call, r, id, r->from);
        if (r->length_from)
            compare_origins(check, f, call, r, c->values[id - 1].length_value,
                            r->length_from);
        const NLValueId given = r->same ? call->values[r->same - 1] : 0;
        if (given && !summarized_value_type(c, c->values[id - 1].type)) {
            relation_count(check, call, f, r, differs(c, id, given),
                           id == given, "a result that is an argument");
        } else if (given) {
            const NLIntegerRange now = known_range(c, id),
                                 entry = known_range(c, given);
            relation_count(
                check, call, f, r,
                nl_integer_range_empty(nl_integer_range_intersect(now, entry)),
                (now.lower == now.upper && now.lower == entry.lower &&
                 now.upper == entry.upper) ||
                    nl_integer_same_copy(check->artifact, c, id, given),
                "a result that is an argument");
        }
        for (size_t k = 0; k < f->count && k < 32; ++k) {
            const NLValueId bound = call->values[k];
            const bool most = r->at_most >> k & 1, least = r->at_least >> k & 1;
            if (!bound || r->same == k + 1 || !(most || least))
                continue;
            const NLIntegerRange now = known_range(c, id),
                                 entry = known_range(c, bound);
            const bool copy =
                nl_integer_same_copy(check->artifact, c, id, bound);
            if (most)
                relation_count(check, call, f, r,
                               !perhaps && now.lower > entry.upper,
                               copy || now.upper <= entry.lower,
                               "the order of a result and an argument");
            if (least)
                relation_count(check, call, f, r,
                               !perhaps && now.upper < entry.lower,
                               copy || now.lower >= entry.upper,
                               "the order of a result and an argument");
        }
        for (size_t k = 0; k < f->count && k < 32; ++k) {
            const NLValueId lent = call->values[k];
            const bool below = r->below_length >> k & 1;
            if (!lent || !(below || r->in_length >> k & 1))
                continue;
            const NLSemanticValueView span = c->values[lent - 1];
            const NLIntegerRange now = known_range(c, id);
            const size_t length = span.span_length;
            relation_count(
                check, call, f, r,
                !perhaps && !span.span_open && now.lower + below > length,
                !span.span_open && now.upper <= length &&
                    now.upper + below <= length,
                "the order of a result and the length of an argument");
        }
        if (r->variant || r->absent) {
            const NLSemanticValueView v = c->values[id - 1];
            const size_t count = c->types[v.type - 1].view.variant_count;
            /* Bits past the last variant say nothing. */
            const uint64_t all_variants = UINT64_MAX >> (64 - count);
            const uint64_t can = all_variants &
                                 ~variants_absent(r->variant, r->absent),
                           now = all_variants &
                                 ~variants_absent(v.variant, v.absent_variants);
            relation_count(check, call, f, r, !(can & now), !(now & ~can),
                           "the variant of a result");
        }
    }
}

static void reasons_write(FILE *out, const char *name,
                          const SummaryReasons *reasons)
{
    fprintf(out, ",\"%s\":{", name);
    for (size_t i = 0; i < reasons->count; ++i)
        fprintf(out, "%s\"%s\":%zu", i ? "," : "", reasons->of[i].reason,
                reasons->of[i].count);
    fputc('}', out);
}

static void reasons_add(SummaryReasons *to, const SummaryReasons *from)
{
    for (size_t i = 0; i < from->count; ++i)
        for (size_t n = 0; n < from->of[i].count; ++n)
            summary_count(to, from->of[i].reason);
}

/* What the summary says of a call that the check of the body has decided. */
static void compare_call(Check *check, const NLCheckedNodeView *n,
                         const NLFunctionEntry *f, const FunctionSummary *s,
                         SummaryCall *call)
{
    const NLSemanticContext *const c = check->context;
    compare_effects(check, f, call, &s->effects);
    if (n->result_count == 1)
        compare_relations(check, f, call, &s->relations, n->results[0].value);
    if (!n->terminates && !s->returns)
        summary_wrong(c, call, f, "a call that returns", 0, &(EffectPath){0});
    for (size_t i = 0; i < f->count; ++i) {
        const NLSemanticTypeView t =
            c->types[foreign_carrier(c, f->parameters[i]) - 1].view;
        bool changed = t.kind != NL_TYPE_SPAN || t.access != NL_ACCESS_WRITE;
        for (size_t j = 0; j < s->effects.count; ++j)
            changed |= s->effects.effects[j].parameter == i;
        c->summaries->spans_untouched += !changed;
    }
}

/* Why no caller can go by the summary of a function, or NULL. */
static const char *never_told(const NLSummaries *all, size_t function)
{
    const FunctionSummary none = {0};
    const FunctionSummary *const s =
        function <= all->function_count ? &all->functions[function - 1] : &none;
    return s->unused       ? s->unused
           : !s->collected ? "its own check is refused"
           : !s->returns   ? "never returns"
                           : NULL;
}

/* Why the check that decides looks at the body for a call, or NULL where the
 * summary proves what the caller needs. The caller is one-based, or zero for
 * the entry. */
static const char *call_opened(const NLSummaries *all, size_t function,
                               size_t caller)
{
    const char *const callee = never_told(all, function);
    return callee                        ? callee
           : !caller                     ? "an entry, and C comes from its body"
           : all->asked[caller - 1].what ? all->asked[caller - 1].what
                                         : all->opened_all;
}

/* What decides a definition, and why it is not the summaries alone. The
 * function that it calls without a summary is at the given byte, if any. */
static void definition_write(NLSummaries *all, const NLFunctionEntry *f,
                             const SummaryAsked *asked, const char *decided,
                             const SummaryAsked *callee)
{
    const SummaryAsked *const by = asked->what ? asked : callee;
    const bool calls = strcmp(decided, "no calls") != 0;
    const char *const opened = !calls ? NULL
                               : !asked->what && all->opened_all
                                   ? all->opened_all
                                   : by->what;
    fprintf(all->lines, "{\"definition\":\"%s\",\"decided\":\"%s\"", f->name,
            decided);
    reason_write(all->lines, "opened", opened);
    if (opened && opened == by->what)
        position_write(all, "asked", f->body, by->at);
    fputs("}\n", all->lines);
    summary_count(&all->decided, decided);
    if (opened && !strcmp(decided, "bodies"))
        summary_count(&all->definitions, opened);
}

static void summary_call_end(Check *check, NLCheckedNodeId id, bool passed,
                             SummaryCall *call)
{
    /* The walk can have replaced the world, and the signature with it. */
    const NLSemanticContext *const c = check->context;
    NLSummaries *const all = c->summaries;
    if (!call->before)
        goto done;
    const NLCheckedNodeView n = *view(check, id);
    const NLFunctionEntry *const f = &c->functions[n.function - 1];
    const FunctionSummary *const s =
        call->function ? summary_of(all, call->function) : NULL;
    const FunctionSummary *const never = s ? NULL : summary_of(all, n.function);
    const char *const code = check->diagnostic.diagnostic.code;
    /* A loop that makes an owner anew forgets what is in it, and that is no
     * effect. Only a function that takes one does so, and nobody uses its
     * summary. */
    if (passed && s)
        compare_storage(check, f, call, &s->effects);
    if (s && passed) {
        compare_call(check, &n, f, s, call);
    } else if (passed && never && never->unused && !call->opens &&
               n.result_count == 1 && !call->lent.failed &&
               arguments_apart(c, f, &call->lent)) {
        /* No caller goes by it, but what it says has to be true where its
         * premises hold. */
        compare_relations(check, f, call, &never->relations,
                          n.results[0].value);
    } else if (s && (check->status == NL_CHECK_RESOURCE_LIMIT ||
                     check->status == NL_CHECK_OUT_OF_MEMORY ||
                     check->status == NL_CHECK_INTERNAL_ERROR)) {
        call->skipped = code;
        summary_count(&all->stopped, code);
    } else if (s) {
        /* The summary accepts what the check of the body refuses. */
        if (paths_may_differ(check->status, &check->diagnostic))
            summary_count(&call->open, code);
        else
            summary_count(&all->denied, call->denied = code);
    }
    all->compared += !call->skipped;
    all->told_wide += !call->skipped && s && s->told_wide;
    all->reused += passed && n.answered;
    all->confirmed += call->confirmed;
    reasons_add(&all->wrong, &call->wrong);
    reasons_add(&all->open, &call->open);
    fprintf(all->lines, "{\"call\":\"%s\",\"from\":\"%s\",\"at\":%zu,", f->name,
            check->body_function ? c->functions[check->body_function - 1].name
                                 : "",
            n.span.start_byte);
    fprintf(all->lines, "\"passed\":%s,\"reused\":%s",
            passed ? "true" : "false", n.answered ? "true" : "false");
    const char *const opened =
        call_opened(all, n.function, check->body_function);
    if (opened)
        summary_count(&all->opened, opened);
    const size_t caller = check->body_function;
    if (caller)
        position_write(all, "place", c->functions[caller - 1].body,
                       n.span.start_byte);
    reason_write(all->lines, "opened", opened);
    if (opened && caller && opened == all->asked[caller - 1].what)
        position_write(all, "asked", c->functions[caller - 1].body,
                       all->asked[caller - 1].at);
    reason_write(all->lines, "not_compared", call->skipped);
    fprintf(all->lines, ",\"confirmed\":%zu", call->confirmed);
    if (call->premises) {
        rewind(call->premises);
        for (int b; (b = fgetc(call->premises)) != EOF;)
            fputc(b, all->lines);
        fclose(call->premises);
        if (!passed)
            reason_write(all->lines, "refused", code);
    }
    if (call->denied)
        reason_write(all->lines, "denied", call->denied);
    if (call->wrong.count)
        reasons_write(all->lines, "SUMMARY-WRONG", &call->wrong);
    if (call->open.count)
        reasons_write(all->lines, "open", &call->open);
    fputs("}\n", all->lines);
done:
    free(call->lent.places);
    free(call->before);
}

/* ---- What the audit found ---- */

bool nl_summaries_render(NLSummaries *all, bool accepted, FILE *out,
                         size_t *wrong)
{
    FILE *const lines = all->lines;
    fprintf(lines, "{\"calls\":%zu,\"compared\":%zu,\"reused\":%zu", all->calls,
            all->compared, all->reused);
    reasons_write(lines, "decided", &all->decided);
    reasons_write(lines, "opened_definitions", &all->definitions);
    reasons_write(lines, "opened_calls", &all->opened);
    reasons_write(lines, "unused", &all->unused);
    reasons_write(lines, "refused", &all->refused);
    reasons_write(lines, "stopped", &all->stopped);
    fprintf(lines, ",\"told_wide\":%zu,\"confirmed\":%zu", all->told_wide,
            all->confirmed);
    reasons_write(lines, "denied", &all->denied);
    reasons_write(lines, "wrong", &all->wrong);
    reasons_write(lines, "open", &all->open);
    fprintf(lines, ",\"untouched_spans\":%zu}\n", all->spans_untouched);
    *wrong = summary_total(&all->wrong) +
             (accepted ? 0 : summary_total(&all->denied));
    if (all->failed || all->log.failed || fseek(lines, 0, SEEK_SET))
        return false;
    char buffer[4096];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), lines)))
        if (fwrite(buffer, 1, count, out) != count)
            return false;
    return !ferror(lines);
}

#endif
