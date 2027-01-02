#ifndef NEWLANG_TOLD_CALL_INTERNAL_H
#define NEWLANG_TOLD_CALL_INTERNAL_H

#include "function_summary_internal.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>

/* ---- A call that goes by the summary of the function (#2596) ----
 *
 * Such a call walks a short body that this file writes. The body does what the
 * summary tells and nothing more: it changes the storage that the effects name
 * and gives back a value of which only the relations are known. So whatever
 * holds after it also holds after the function itself.
 *
 * A caller that needs more than that is checked again from the start, with the
 * bodies of all that it calls. Nothing of the first check stays. */

static void summary_forget(FunctionSummary *s)
{
    premises_free(s);
    free(s->effects.effects);
    free(s->relations.parts);
    nl_body_release(s->body);
    *s = (FunctionSummary){0};
}

typedef struct {
    char text[NL_SEMANTIC_MAX_PARAMETERS * 256];
    size_t size;
    bool full; /* it has no room for all */
} BodyText;

static void body_write(BodyText *out, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    const int length =
        vsnprintf(out->text + out->size, sizeof(out->text) - out->size, format,
                  arguments);
    va_end(arguments);
    if (length < 0 || (size_t)length >= sizeof(out->text) - out->size)
        out->full = true;
    else
        out->size += (size_t)length;
}

/* The name of a type in the source, if it has a short one. */
static bool type_named(const NLSemanticContext *c, NLTypeId type, char *out,
                       size_t room)
{
    const NLTypeEntry *const t = &c->types[type - 1];
    if (t->option_target) {
        const NLIntegerType *const held =
            nl_integer_kind(c->types[t->option_target - 1].view.kind);
        return held && snprintf(out, room, "Option<%s>", held->name) > 0;
    }
    const char *const name = t->name;
    for (size_t i = 0; name && name[i]; ++i)
        if (!isalnum((unsigned char)name[i]) && name[i] != '_')
            return false;
    return name && *name && strlen(name) < room && strcpy(out, name);
}

/* Whether the source has a function with the name of one that a told length
 * needs. The body would call that one. */
static bool length_named(const NLSemanticContext *c)
{
    for (size_t i = 0; i < c->function_count; ++i)
        if (strcmp(c->functions[i].name, "len") == 0 ||
            strcmp(c->functions[i].name, "assert") == 0)
            return true;
    return false;
}

/* What the definition showed of a number. The other arm is never entered: a
 * caller sees the facts of an arm that a value came out of, and not those of
 * the statements before it. Gives the name of the number after that. */
static const char *length_told(BodyText *out, const Relation *r,
                               const char *name, size_t *next, char told[32])
{
    (void)snprintf(told, 32, "%s", name);
    for (size_t i = 0; r && i < 32; ++i)
        if (r->in_length >> i & 1) {
            const char *const order = r->below_length >> i & 1 ? "<" : "<=";
            const size_t last = (*next)++;
            body_write(out,
                       "let q%zu=if(%s%slen(p%zu)){%s}else{assert(false);%s};",
                       last, told, order, i, told, told);
            (void)snprintf(told, 32, "q%zu", last);
        }
    return told;
}

/* Gives back the same value, and tells of its parts. */
static bool parts_told(BodyText *out, const NLSemanticContext *c, NLTypeId type,
                       const Relations *all, size_t known)
{
    char name[128], told[32];
    size_t next = 32; /* after those of the whole number */
    bool any = false;
    for (size_t i = 0; i < all->count; ++i)
        any |= all->parts[i].path.depth == 1 && all->parts[i].in_length;
    const NLTypeEntry *const t = &c->types[type - 1];
    if (!any || !type_named(c, type, name, sizeof(name)) || !t->view.is_copy ||
        !t->view.is_discardable)
        return false;
    if (t->view.kind != NL_TYPE_SUM) {
        BodyText whole = {.size = 0};
        body_write(&whole, "%s{", name);
        for (size_t i = 0; i < t->view.field_count; ++i) {
            const EffectPath path = {.depth = 1, .steps = {i}};
            body_write(out, "let f%zu=r%zu@%s;", i, known, t->field_names[i]);
            (void)snprintf(name, sizeof(name), "f%zu", i);
            body_write(
                &whole, "%s%s:%s", i ? "," : "", t->field_names[i],
                length_told(out, relation_at(all, &path), name, &next, told));
        }
        body_write(out, "%s}}", whole.text);
        out->full |= whole.full;
        return true;
    }
    body_write(out, "match r%zu{", known);
    for (size_t i = 0; i < t->view.variant_count; ++i) {
        body_write(out, t->variant_types[i] ? "%s(v)=>{" : "%s=>{",
                   t->variant_names[i]);
        const EffectPath path = {.depth = 1, .steps = {i}};
        if (t->variant_types[i])
            body_write(
                out, "%s::%s(%s)},", name, t->variant_names[i],
                length_told(out, relation_at(all, &path), "v", &next, told));
        else
            body_write(out, "%s::%s},", name, t->variant_names[i]);
    }
    body_write(out, "}}");
    return true;
}

/* The lesser or the greater one of the result and a parameter tells their
 * order. */
static void body_order(BodyText *out, const char *compare, uint32_t parameters,
                       size_t *known)
{
    for (size_t i = 0; i < 32; ++i)
        if (parameters >> i & 1) {
            const size_t last = (*known)++;
            body_write(out, "let r%zu=if(r%zu%sp%zu){r%zu}else{p%zu};", *known,
                       last, compare, i, last, i);
        }
}

/* Writes the body for the calls. A function with no return or with an effect
 * that the summary cannot apply needs its own body. */
static bool summary_body(const NLSemanticContext *c, const NLFunctionEntry *f,
                         FunctionSummary *s)
{
    if ((s->unused && !s->shown) || !s->returns)
        return true;
    for (size_t i = 0; i < s->effects.count; ++i)
        if (s->effects.effects[i].kind != EFFECT_CHANGE &&
            s->effects.effects[i].kind != EFFECT_EXCHANGE)
            return true;
    char names[NL_SEMANTIC_MAX_PARAMETERS][24];
    NLFunctionParameter parameters[NL_SEMANTIC_MAX_PARAMETERS];
    BodyText out = {.size = 0};
    size_t known = 0;
    const bool unit = f->result == nl_semantic_unit_type(c);
    body_write(&out, unit ? "{c(" : "{let r0=c(");
    for (size_t i = 0; i < f->count; ++i) {
        (void)snprintf(names[i], sizeof(names[i]), "p%zu", i);
        parameters[i] = (NLFunctionParameter){names[i], f->parameters[i]};
        body_write(&out, "%s%s", i ? "," : "", names[i]);
    }
    body_write(&out, unit ? ")}" : ");");
    const EffectPath whole = {0};
    const Relation *const r = relation_at(&s->relations, &whole);
    if (!unit && r && r->same) {
        body_write(&out, "p%zu}", r->same - 1);
    } else if (!unit) {
        if (r) {
            body_order(&out, "<=", r->at_most, &known);
            body_order(&out, ">=", r->at_least, &known);
        }
        char name[32], told[32];
        size_t next = 0;
        (void)snprintf(name, sizeof(name), "r%zu", known);
        const bool other = length_named(c);
        if (other || !parts_told(&out, c, f->result, &s->relations, known))
            body_write(&out, "%s}",
                       length_told(&out, other ? NULL : r, name, &next, told));
    }
    if (out.full)
        return true;
    if (nl_body_create_told(out.text, parameters, f->count, &s->body) !=
        NL_CHECK_OK)
        return false;
    return true;
}

/* The body that a call goes by, or NULL where it needs the function's own. */
static NLFunctionBody *told_body(const NLSemanticContext *c, size_t function)
{
    const NLSummaries *const all = c->summaries;
    return all && all->telling && function <= all->function_count
               ? all->functions[function - 1].body
               : NULL;
}

static bool effect_forget(Check *check, NLPlaceId place, const LentPlace *lent,
                          NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    if (c->types[c->places[place - 1].type - 1].view.owns_heap) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "SUMMARY-OWNER",
             "an effect of the call covers a whole owner");
        return false;
    }
    return element_change_allowed(check, place, lent->value, span) &&
           forget_place(check, place, span);
}

/* Forgets what an effect can change below a place. What a sum holds goes with
 * the whole sum. */
static bool effect_apply(Check *check, NLPlaceId place, const LentPlace *lent,
                         const EffectPath *path, size_t depth,
                         NLSourceSpan span)
{
    const size_t count = check->context->places[place - 1].fixed_field_count;
    const bool inside = depth < path->depth;
    const size_t step = inside ? path->steps[depth] : EFFECT_ELEMENT;
    if (step == EFFECT_PAYLOAD || !count)
        /* Elements that the Array does not have are no place at all. */
        return (inside && step == EFFECT_ELEMENT) ||
               effect_forget(check, place, lent, span);
    for (size_t i = 0; i < count; ++i) {
        if (step != EFFECT_ELEMENT
                ? i != step
                : !depth && lent->span && (i < lent->start || i >= lent->end))
            continue;
        const NLPlaceId part =
            check->context->places[place - 1].fixed_fields[i];
        if (!(inside ? effect_apply(check, part, lent, path, depth + 1, span)
                     : effect_forget(check, part, lent, span)))
            return false;
    }
    return true;
}

static bool apply_summary_effect(Check *check, const LentPlace *lent,
                                 const SummaryEffect *effect, NLSourceSpan span)
{
    if (effect->kind != EFFECT_EXCHANGE)
        return effect_apply(check, lent->place, lent, &effect->path, 0, span);

    NLSemanticContext *const c = check->context;
    const NLPlaceId place = exchange_place(c, lent, &effect->path);
    if (!place) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "SUMMARY-PREMISE",
             "the replaced heap array is not a known field of the argument");
        return false;
    }
    if (!element_change_allowed(check, place, lent->value, span) ||
        !heap_array_idle(check, place, span))
        return false;
    /* The actual callee accounts for the old owner and its replacement.
     * Leave an unknown current array, with its own length and elements. */
    drop_marks(c, place);
    if (!forget_element(check, place, c->places[place - 1].type, span))
        return false;
    /* Callers of this function need the same loan check and loss of facts. */
    note_effect(check, place, EFFECT_EXCHANGE);
    return true;
}

/* What the callee changes of a root that one of its pointers leads to. */
static bool told_root_effect(Check *check, const FunctionSummary *s,
                             const NLValueId *values,
                             const SummaryEffect *effect, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    if (name_absent(c, s, values, effect->name))
        return true;
    const LentPlace at = {.place = named_root(c, s, values, effect->name)};
    if (at.place) {
        if (!effect_apply(check, at.place, &at, &effect->path, 0, span))
            return false;
        refresh_sum_bindings(check, at.place);
        return true;
    }
    if (c->premises_given)
        return true;
    /* The caller received the pointer, and it is not known where it leads. Its
     * own callers are told. What the caller itself knows of the root comes from
     * a second way there, and then its premises do not suffice. */
    FunctionSummary *const mine = premises_of(c);
    const size_t name =
        mine ? carried_name(c, mine, s, values, effect->name).name : 0;
    if (!name) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "SUMMARY-PREMISE",
             "the caller does not know what the call changes");
        return false;
    }
    effect_note_path(&c->summaries->log, 0, name, &effect->path, effect->kind);
    return true;
}

/* Shows the premises of the call, and then takes its effects. */
static bool told_effects(Check *check, size_t function, const NLValueId *values,
                         NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    const NLFunctionEntry *const f = &c->functions[function - 1];
    const FunctionSummary *const s = summary_of(c->summaries, function);
    Lent lent = lent_places(c, f->parameters, values, f->count);
    /* The premises were shown before the call began. */
    const char *const refused =
        s->shown ? NULL : summary_refuses(check, f, s, &lent, span);
    bool ok = !refused;
    if (refused)
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "SUMMARY-PREMISE",
             refused);
    for (size_t i = 0; ok && i < s->effects.count; ++i)
        for (size_t j = 0; ok && j < lent.count; ++j)
            if (lent.places[j].parameter == s->effects.effects[i].parameter) {
                ok = apply_summary_effect(check, &lent.places[j],
                                          &s->effects.effects[i], span);
                if (ok)
                    refresh_sum_bindings(check, lent.places[j].place);
            }
    free(lent.places);
    for (size_t i = 0; ok && i < s->effects.count; ++i)
        if (s->effects.effects[i].name)
            ok = told_root_effect(check, s, values, &s->effects.effects[i],
                                  span);
    return ok;
}

/* An integer that is a Copy of one of these has what holds of all of them,
 * as at a join of arms that give them. */
static void told_origins(const NLSemanticContext *c, NLValueId id,
                         const ArgumentInteger *origins, size_t count,
                         uint32_t from)
{
    if (!id || !from)
        return;
    NLSemanticValueView *const v = &c->values[id - 1];
    NLSemanticValueView joined = {0};
    for (size_t i = 0; i < SUMMARY_ORIGINS; ++i) {
        if (!(from >> i & 1))
            continue;
        if (i >= count || !origins[i].value)
            return;
        const NLSemanticValueView *const o = &c->values[origins[i].value - 1];
        if (o->type != v->type)
            return;
        if (!joined.type)
            joined = *o;
        else
            joined.scalar_bounds = nl_integer_join_bounds(
                nl_integer_kind(c->types[v->type - 1].view.kind), joined, *o);
    }
    v->scalar_bounds = joined.scalar_bounds;
}

/* The ranges of the numbers in a result. Which variant a sum has is not used.
 */
static void told_ranges(Check *check, size_t function, const NLValueId *values,
                        NLValueId result, NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    ArgumentInteger origins[SUMMARY_ORIGINS];
    const size_t count =
        argument_integers(c, &c->functions[function - 1], values, origins);
    const Relations *const known =
        &summary_of(c->summaries, function)->relations;
    for (size_t i = 0; i < known->count; ++i) {
        const Relation *const r = &known->parts[i];
        const NLValueId id = r->from || r->length_from || r->ranged
                                 ? symbolic_part(check, result, &r->path, span)
                                 : 0;
        if (!id)
            continue;
        NLSemanticValueView *const v = &c->values[id - 1];
        told_origins(c, id, origins, count, r->from);
        told_origins(c, v->length_value, origins, count, r->length_from);
        if (!r->ranged)
            continue;
        if (nl_integer_kind(c->types[v->type - 1].view.kind)) {
            /* Nothing gets to a call whose arguments contradict the range. */
            const NLIntegerRange range = nl_integer_carried_range(*v, r->range);
            v->scalar_bounds.present = true;
            v->scalar_bounds.lower = range.lower;
            v->scalar_bounds.upper = range.upper;
        } else if (r->range.lower == r->range.upper) {
            v->scalar_known = true;
            v->scalar_value = r->range.lower;
        }
    }
}

#endif
