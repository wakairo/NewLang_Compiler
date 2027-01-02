#ifndef NEWLANG_CALL_PREMISE_INTERNAL_H
#define NEWLANG_CALL_PREMISE_INTERNAL_H

#include "entry_premise_internal.h"

/* ---- At a call ---- */

/* The value that a name has in the world of a call. `*gone` says that a link on
 * the way leads to nothing that lives. */
static NLValueId named_value(const NLSemanticContext *c,
                             const FunctionSummary *s, const NLValueId *values,
                             size_t name, bool *gone)
{
    if (!name)
        return 0;
    const Named n = s->names[name - 1];
    if (n.how == NAMED_PARAMETER)
        return values[n.step];
    const NLValueId id = named_value(c, s, values, n.parent, gone);
    if (!id)
        return 0;
    const NLSemanticValueView v = c->values[id - 1];
    if (n.how == NAMED_FIELD)
        return n.step < v.field_count ? v.fields[n.step] : 0;
    if (n.how == NAMED_VARIANT)
        return v.variant == n.step + 1 ? v.sum_payload
               : v.variant             ? 0
                                       : nl_sem_payload_bounds(&v, n.step + 1);
    if (!v.reference.place)
        return 0;
    const NLSemanticPlaceView p = c->places[v.reference.place - 1];
    if (!p.live || p.incarnation != v.reference.incarnation) {
        *gone = true;
        return 0;
    }
    return p.current_value;
}

/* A variant that this call does not have asks for nothing. */
static bool name_absent(const NLSemanticContext *c, const FunctionSummary *s,
                        const NLValueId *values, size_t name)
{
    bool gone = false;
    for (; name; name = s->names[name - 1].parent) {
        const Named n = s->names[name - 1];
        if (n.how != NAMED_VARIANT)
            continue;
        const NLValueId id = named_value(c, s, values, n.parent, &gone);
        if (id && (nl_sem_absent_variant(&c->values[id - 1], n.step + 1) ||
                   (c->values[id - 1].variant &&
                    c->values[id - 1].variant != n.step + 1)))
            return true;
    }
    return false;
}

static NLDomainId domain_in(const NLSemanticContext *c, NLValueId id)
{
    if (!id)
        return 0;
    const NLSemanticValueView v = c->values[id - 1];
    if (c->types[v.type - 1].view.kind != NL_TYPE_REF)
        return v.domain;
    const NLValueId held =
        v.reference.place ? c->places[v.reference.place - 1].current_value : 0;
    return held ? c->values[held - 1].domain : 0;
}

/* The root that a name of a pointer leads to, or zero. */
static NLPlaceId named_root(const NLSemanticContext *c,
                            const FunctionSummary *s, const NLValueId *values,
                            size_t name)
{
    bool gone = false;
    const NLValueId id = named_value(c, s, values, name, &gone);
    return id ? c->values[id - 1].reference.place : 0;
}

/* Some ref or span that is in use sees a part of this place. */
static bool place_used(const NLSemanticContext *c, NLPlaceId place,
                       bool contents)
{
    for (size_t i = 0; i < c->value_count; ++i) {
        const NLSemanticValueView v = c->values[i];
        if (v.carrier == NL_CARRIER_ENDED)
            continue;
        const NLSemanticTypeKind kind = c->types[v.type - 1].view.kind;
        if (kind != NL_TYPE_REF && kind != NL_TYPE_SPAN)
            continue;
        for (size_t k = 0; k < nl_sem_ref_count(v); ++k) {
            const NLReferenceFacts ref = nl_sem_ref_fact(v, k);
            if (ref.scope && !scope_active(c, ref.scope))
                continue;
            /* A plain ref does not mind a new value. One to the payload of a
             * sum does, and one to the elements of a heap array. */
            if (ref.place && contents && !ref.occurrence_dependency &&
                kind != NL_TYPE_SPAN)
                continue;
            if (!ref.place || nl_fixed_overlap(c, place, ref.place))
                return true;
        }
    }
    return false;
}

/* NULL: it holds. Else why it does not, and `*open` where nothing is known to
 * deny it. What the caller is `given` itself, it cannot know more of. */
static const char *premise_root_broken(const NLSemanticContext *c,
                                       const FunctionSummary *s,
                                       const Premise *p, NLValueId pointer,
                                       NLValueId domain, bool given, bool *open)
{
    const NLReferenceFacts ref = c->values[pointer - 1].reference;
    (void)s;
    *open = true;
    if (!ref.place || ref.assumed)
        return "it is not known where the pointer leads";
    *open = false;
    const NLSemanticPlaceView at = c->places[ref.place - 1];
    if (!at.live || at.incarnation != ref.incarnation)
        return "the target is not live";
    if (!at.governing_domain && !given) {
        *open = true; /* also a formal that nobody used yet */
        return "no Domain is known to govern the target";
    }
    if (at.governing_domain && at.governing_domain != domain_in(c, domain))
        return "another Domain governs the target";
    if (door(DOOR_RIGHT) && (!ref.readable || (p->write && !ref.writable)))
        return "the pointer gives no right to do that";
    const NLBackingRange range = at.placement;
    if (door(DOOR_WHOLE) && (p->write || p->ends) &&
        (!at.independent_root || at.parent_aggregate || at.parent_sum ||
         (range.region &&
          (range.start ||
           (p->ends &&
            range.length != c->regions[range.region - 1].view.size)))))
        return "the target is only a part";
    if (door(DOOR_WHOLE) && !given && !range.region && (p->write || p->ends)) {
        *open = true;
        return "no backing of the target is known";
    }
    if (door(DOOR_USED) && p->ends && place_used(c, ref.place, false))
        return "the caller still uses the target";
    if (door(DOOR_USED) && p->write &&
        (place_used(c, ref.place, true) ||
         nl_fixed_change_dependencies(c, ref.place, 0) != NL_CHECK_OK))
        return "the caller still uses what is in the target";
    return NULL;
}

static const char *premise_alone_broken(const NLSemanticContext *c,
                                        const FunctionSummary *s,
                                        const NLValueId *values,
                                        const Premise *p, NLDomainId domain)
{
    for (NLPlaceId at = 1; at <= c->place_count; ++at) {
        const NLSemanticPlaceView root = c->places[at - 1];
        if (!root.live || !root.independent_root ||
            root.governing_domain != domain)
            continue;
        bool ended = false;
        for (size_t i = 0; !ended && i < 64 && i < s->name_count; ++i)
            ended = (!door(DOOR_ENDED) || p->ended >> i & 1) &&
                    named_root(c, s, values, i + 1) == at &&
                    !name_absent(c, s, values, i + 1);
        if (!ended)
            return "the Domain governs another live root";
    }
    return NULL;
}

static const char *premise_broken(const NLSemanticContext *c,
                                  const FunctionSummary *s,
                                  const NLValueId *values, const Premise *p,
                                  bool *open)
{
    bool gone = false;
    *open = false;
    if (p->kind == PREMISE_ASSERT)
        return NULL;
    if (p->kind == PREMISE_PROMISE || p->kind == PREMISE_UNNAMED) {
        *open = true;
        return p->kind == PREMISE_PROMISE ? "an author vouches for it"
                                          : "there is no name for it";
    }
    const bool two = p->kind == PREMISE_LIVE || p->kind == PREMISE_BACKS;
    if (!p->a || (two && !p->b)) {
        *open = true;
        return "there is no name for it";
    }
    if (name_absent(c, s, values, p->a) || name_absent(c, s, values, p->b))
        return NULL;
    const NLValueId a = named_value(c, s, values, p->a, &gone),
                    b = named_value(c, s, values, p->b, &gone);
    if (gone)
        return "a link on the way leads to nothing live";
    if (!a || (two && !b)) {
        *open = true;
        return "the caller does not know it";
    }
    if (p->kind == PREMISE_LIVE)
        return premise_root_broken(c, s, p, a, b, false, open);
    if (p->kind == PREMISE_ALONE || p->kind == PREMISE_QUIET) {
        const NLDomainId domain = domain_in(c, a);
        if (!domain) {
            *open = true;
            return "the caller does not know it";
        }
        if (p->kind == PREMISE_ALONE)
            return premise_alone_broken(c, s, values, p, domain);
        for (size_t i = 0; i < c->place_count; ++i)
            if (c->places[i].live && c->places[i].governing_domain == domain &&
                place_used(c, i + 1, false))
                return "the caller still uses what the Domain governs";
        return NULL;
    }
    const NLSemanticValueView v = c->values[a - 1];
    const NLSemanticValueView w = b ? c->values[b - 1] : v;
    const NLBackingRange range =
        p->kind == PREMISE_SIZE || !w.reference.place
            ? w.occupancy
            : c->places[w.reference.place - 1].placement;
    if (!range.region || (p->kind == PREMISE_BACKS && !v.allocation_region)) {
        *open = true;
        return "no backing is known";
    }
    const NLSemanticBackingView backing = c->regions[range.region - 1].view;
    if (p->kind == PREMISE_BACKS && v.allocation_region != range.region)
        return "the Allocation has another backing";
    if (door(DOOR_WHOLE) &&
        (!backing.live || range.start || range.length != backing.size))
        return "it is only a part of the backing";
    if (p->kind == PREMISE_SIZE && p->size &&
        (range.length != p->size || backing.alignment < p->alignment))
        return "the Storage has another size";
    return NULL;
}

/* What the definition says of a root holds only if nothing was written or ended
 * there under another name. */
static size_t premise_meets(const NLSemanticContext *c,
                            const FunctionSummary *s, const NLValueId *values,
                            const Premise *p)
{
    if (p->kind != PREMISE_LIVE || !p->a || !door(DOOR_APART))
        return 0;
    const NLPlaceId root = named_root(c, s, values, p->a);
    for (const Premise *q = s->premises; root && q != p; ++q) {
        if (q->kind != PREMISE_LIVE || !q->a || q->a == p->a ||
            !(q->write || q->ends || p->write || p->ends))
            continue;
        const NLPlaceId other = named_root(c, s, values, q->a);
        if (other && nl_fixed_overlap(c, root, other))
            return q->a;
    }
    return 0;
}

/* Two names of one Domain. The check took them for two. */
static bool domains_meet(const NLSemanticContext *c, const FunctionSummary *s,
                         const NLValueId *values, size_t *a, size_t *b)
{
    bool gone = false;
    for (size_t i = 0; door(DOOR_DOMAINS) && i < s->name_count; ++i) {
        if (s->names[i].type != nl_semantic_domain_type(c))
            continue;
        const NLDomainId x =
            domain_in(c, named_value(c, s, values, i + 1, &gone));
        for (size_t j = 0; x && j < i; ++j)
            if (s->names[j].type == nl_semantic_domain_type(c) &&
                domain_in(c, named_value(c, s, values, j + 1, &gone)) == x) {
                *a = j + 1;
                *b = i + 1;
                return true;
            }
    }
    return false;
}

static bool value_free(const NLSemanticContext *c, NLValueId id, size_t depth)
{
    if (!id)
        return true;
    const NLSemanticValueView v = c->values[id - 1];
    if (depth > NAME_DEPTH || v.dependencies != NL_DEPENDENCY_FREE)
        return false;
    for (size_t i = 0; i < v.field_count; ++i)
        if (!value_free(c, v.fields[i], depth + 1))
            return false;
    return value_free(c, v.sum_payload, depth + 1);
}

/* What the definition took for granted of the storage that the refs and spans
 * lend. A summary that is used today asks this itself (`summary_refuses`). */
static const char *lent_broken(Check *probe, const NLFunctionEntry *f,
                               const FunctionSummary *s,
                               const SummaryCall *call, NLSourceSpan span)
{
    const NLSemanticContext *const c = probe->context;
    if (call->lent.failed)
        return "an argument names no single place";
    if (door(DOOR_LENT) && !arguments_apart(c, f, &call->lent))
        return "two arguments can name the same storage";
    for (size_t i = 0; i < call->lent.count; ++i) {
        const LentPlace *const at = &call->lent.places[i];
        const NLSemanticPlaceView place = c->places[at->place - 1];
        if (place.type == nl_semantic_domain_type(c))
            continue;
        if (!reference_live(probe, at->value, span) ||
            conflicts(probe, at->place, PLACE_ACCESS, at->value, span))
            return "an argument is not live";
        if (door(DOOR_PART) &&
            (!place.independent_root || place.parent_aggregate ||
             place.parent_sum || place.governing_domain ||
             !place.implicit_local))
            return "an argument lends a part of something";
        if (door(DOOR_USED) && at->writable &&
            (place_used(c, at->place, true) ||
             nl_fixed_change_dependencies(c, at->place, 0) != NL_CHECK_OK))
            return "the caller still uses what an argument lends";
        for (size_t k = 0; door(DOOR_LENT) && k < s->premise_count; ++k) {
            const Premise *const p = &s->premises[k];
            const NLPlaceId root = p->kind == PREMISE_LIVE
                                       ? named_root(c, s, call->values, p->a)
                                       : 0;
            if (root && (at->writable || p->write || p->ends) &&
                nl_fixed_overlap(c, root, at->place))
                return "an argument lends a part of a root";
        }
    }
    return NULL;
}

/* The same, and what the arguments themselves depend on. */
static const char *arguments_broken(const Check *check,
                                    const NLFunctionEntry *f,
                                    const FunctionSummary *s,
                                    const SummaryCall *call, NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    /* The questions tell their answer as a diagnostic. */
    Check probe = *check;
    const char *why = lent_broken(&probe, f, s, call, span);
    for (size_t i = 0; !why && door(DOOR_DEPENDENCY) && i < f->count; ++i)
        if (!value_free(c, call->values[i], 0))
            why = "an argument depends on something";
    c->summaries->failed |= probe.status == NL_CHECK_OUT_OF_MEMORY;
    return why;
}

/* What no name tells, in the callee and in all that its check relies on. The
 * premises of a definition do not repeat those of a callee whose summary was
 * enough. */
static void rests_on_write(FILE *out, const NLSemanticContext *c,
                           size_t function)
{
    const NLSummaries *const all = c->summaries;
    bool *const seen = calloc(c->function_count + 1, sizeof(*seen));
    size_t *const todo = calloc(c->function_count + 1, sizeof(*todo));
    size_t count = 0;
    if (!seen || !todo)
        c->summaries->failed = true;
    else
        seen[todo[count++] = function] = true;
    fputs(",\"rests_on\":[", out);
    const char *next = "";
    for (size_t at = 0; at < count; ++at) {
        if (todo[at] > all->function_count)
            continue;
        const FunctionSummary *const s = &all->functions[todo[at] - 1];
        const NLFunctionEntry *const f = &c->functions[todo[at] - 1];
        for (size_t i = 0; i < s->premise_count; ++i)
            if (s->premises[i].what && door(DOOR_BELOW)) {
                fprintf(out, "%s[\"%s\",", next, f->name);
                premise_write(out, c, f, s, &s->premises[i]);
                fputc(']', out);
                next = ",";
            }
        for (size_t i = 1; s->relies_on && i <= c->function_count; ++i)
            if (s->relies_on[i - 1] && !seen[i])
                seen[todo[count++] = i] = true;
    }
    fputc(']', out);
    free(seen);
    free(todo);
}

/* Says of every premise whether the caller shows it. `by_premises` is null if
 * it shows all of them. Else the body has to be opened, for that reason. */
static void call_premises(const Check *check, const NLFunctionEntry *f,
                          const FunctionSummary *s, SummaryCall *call,
                          NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    FILE *const out = call->premises = tmpfile();
    if (!out)
        return;
    const char *first = s->collected && (s->returns || !s->walked)
                            ? s->more
                            : "its own check is refused";
    size_t held = 0, opens = 0;
    const char *next = ",\"premises_not_held\":[";
    for (size_t i = 0; i < s->premise_count; ++i) {
        bool open;
        const char *why =
            premise_broken(c, s, call->values, &s->premises[i], &open);
        if (!why && premise_meets(c, s, call->values, &s->premises[i]))
            why = "another name that is changed leads to the same root";
        if (!why) {
            ++held;
            continue;
        }
        opens += open;
        fprintf(out, "%s[", next);
        premise_write(out, c, f, s, &s->premises[i]);
        fprintf(out, ",\"%s\",\"%s\"]", why, open ? "open" : "denied");
        next = ",";
        first = first ? first : why;
    }
    size_t a, b;
    if (domains_meet(c, s, call->values, &a, &b)) {
        fprintf(out, "%s[\"", next);
        name_write(out, c, f, s, a);
        fputs(" and ", out);
        name_write(out, c, f, s, b);
        fputs(" are different Domains\",\"they are one\",\"denied\"]", out);
        next = ",";
        first = first ? first : "two names are one Domain";
    }
    const char *const lent =
        s->unused ? arguments_broken(check, f, s, call, span) : NULL;
    if (lent) {
        fprintf(out, "%s[\"the arguments\",\"%s\",\"denied\"]", next, lent);
        next = ",";
        first = first ? first : lent;
    }
    fprintf(out, "%s,\"premises_held\":%zu,\"premises_open\":%zu",
            next[1] ? "" : "]", held, opens);
    rests_on_write(out, c, (size_t)(s - c->summaries->functions) + 1);
    call->opens = first != NULL;
    reason_write(out, "by_premises", first);
}

#endif
