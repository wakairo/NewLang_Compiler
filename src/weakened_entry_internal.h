#ifndef NEWLANG_WEAKENED_ENTRY_INTERNAL_H
#define NEWLANG_WEAKENED_ENTRY_INTERNAL_H

#include "entry_premise_internal.h"

/* ---- No fact is left out that the definition needs (#2596) ----
 *
 * An audit checks every definition that gets to roots once more, in one world
 * from which all is taken that its premises do not ask for:
 * - a pointer leads nowhere, if its target is not said to be live;
 * - a target that is only read can be one with another such target, cannot be
 *   written, and is read by the caller at the same time;
 * - a Domain governs another live root, if it is not said to be alone.
 * It has to pass with the same premises and the same summary. */

/* The same name in the other summary, or zero. */
static size_t name_in(const FunctionSummary *to, const FunctionSummary *s,
                      size_t name)
{
    if (!name)
        return 0;
    const Named n = s->names[name - 1];
    const size_t parent = name_in(to, s, n.parent);
    for (size_t i = 0; (parent || !n.parent) && i < to->name_count; ++i)
        if (to->names[i].how == n.how && to->names[i].step == n.step &&
            to->names[i].parent == parent)
            return i + 1;
    return 0;
}

/* Whether the premises tell this of the Domain. */
static bool domain_told(const FunctionSummary *told, PremiseKind kind,
                        size_t domain)
{
    for (size_t i = 0; i < told->premise_count; ++i)
        if (told->premises[i].kind == kind && told->premises[i].a == domain)
            return true;
    return false;
}

/* A ref that the caller keeps in use, or zero. */
static NLValueId foreign_ref(Check *definition, NLPlaceId place,
                             NLSourceSpan span)
{
    NLSemanticContext *const c = definition->context;
    const NLTypeId type =
        compound(definition, NL_TYPE_REF, c->places[place - 1].type,
                 NL_ACCESS_READ, false, span);
    NLScopeId scope;
    if (!type || !host(definition, nl_sem_new_scope(c, 0, true, &scope), span))
        return 0;
    return new_value(
        definition,
        (NLSemanticValueView){
            .type = type,
            .reference = {.place = place,
                          .incarnation = c->places[place - 1].incarnation,
                          .scope = scope,
                          .provenance = NL_PROVENANCE_VALID,
                          .readable = true}},
        span);
}

/* Weakens the entry of the definition. `refs` are to be bound after the
 * parameters. */
static bool entry_weakened(Check *definition, NLValueId *refs, size_t room,
                           NLSourceSpan span)
{
    NLSemanticContext *const c = definition->context;
    FunctionSummary *const s = premises_of(c);
    const FunctionSummary *const told = s ? c->summaries->weakened : NULL;
    size_t count = 0;
    /* More names can come while the world changes. */
    const size_t names = told ? s->name_count : 0;
    for (size_t i = 0; i < names; ++i) {
        const Named n = s->names[i];
        /* Or the name is of another world. */
        const NLValueId id = n.value;
        if (!id || id > c->value_count || c->values[id - 1].entry_name != i + 1)
            continue;
        const NLSemanticValueView v = c->values[id - 1];
        const size_t name = name_in(told, s, i + 1);
        if (v.type == nl_semantic_domain_type(c)) {
            const bool alone = domain_told(told, PREMISE_ALONE, name);
            NLPlaceId other;
            const NLValueId content =
                alone ? 0
                      : new_value(
                            definition,
                            (NLSemanticValueView){
                                .type = nl_semantic_core_type(c, NL_TYPE_U8)},
                            span);
            if (alone)
                continue;
            if (!content ||
                !host(definition,
                      nl_sem_new_place(c, c->values[content - 1].type, v.domain,
                                       true, content, &other),
                      span))
                return false;
            if (!domain_told(told, PREMISE_QUIET, name) && count < room &&
                !(refs[count++] = foreign_ref(definition, other, span)))
                return false;
            continue;
        }
        const NLPlaceId root = v.reference.place;
        if (c->types[v.type - 1].view.kind != NL_TYPE_PTR || !root ||
            c->places[root - 1].named != i + 1)
            continue;
        size_t domain = 0;
        bool changed = false;
        for (size_t k = 0; k < told->premise_count; ++k) {
            const Premise *const p = &told->premises[k];
            if (p->kind != PREMISE_LIVE || p->a != name)
                continue;
            changed |= p->write || p->ends || (domain && domain != p->b);
            domain = p->b;
        }
        if (!domain) {
            nl_raw_forget_root(c, root);
            c->values[id - 1].reference = (NLReferenceFacts){.named = i + 1};
            continue;
        }
        if (changed)
            continue;
        c->values[id - 1].reference.writable = false;
        for (size_t j = 0; j < i; ++j) {
            const NLValueId before = s->names[j].value;
            const size_t other = before ? name_in(told, s, j + 1) : 0;
            bool same = other && c->values[before - 1].type == v.type &&
                        c->values[before - 1].reference.place &&
                        !c->values[before - 1].reference.writable;
            for (size_t k = 0; same && k < told->premise_count; ++k)
                if (told->premises[k].kind == PREMISE_LIVE &&
                    told->premises[k].a == other)
                    same = told->premises[k].b == domain;
            if (!same)
                continue;
            nl_raw_forget_root(c, root);
            c->values[id - 1].reference = c->values[before - 1].reference;
            break;
        }
        if (c->values[id - 1].reference.place == root && count < room &&
            !domain_told(told, PREMISE_QUIET, domain) &&
            !(refs[count++] = foreign_ref(definition, root, span)))
            return false;
    }
    return true;
}

static bool same_relations(const Relations *a, const Relations *b)
{
    bool same = a->count == b->count;
    for (size_t i = 0; same && i < a->count; ++i) {
        const Relation *const x = &a->parts[i], *const y = &b->parts[i];
        same = effect_same_path(&x->path, &y->path) && x->ranged == y->ranged &&
               x->range.lower == y->range.lower &&
               x->range.upper == y->range.upper && x->same == y->same &&
               x->at_most == y->at_most && x->at_least == y->at_least &&
               x->in_length == y->in_length &&
               x->below_length == y->below_length && x->from == y->from &&
               x->length_from == y->length_from && x->variant == y->variant &&
               x->absent == y->absent;
    }
    return same;
}

static bool same_effects(const EffectSet *a, const EffectSet *b)
{
    bool same = a->count == b->count && a->unknown == b->unknown;
    for (size_t i = 0; same && i < a->count; ++i) {
        bool found = false;
        for (size_t j = 0; !found && j < b->count; ++j)
            found = a->effects[i].parameter == b->effects[j].parameter &&
                    a->effects[i].name == b->effects[j].name &&
                    a->effects[i].kind == b->effects[j].kind &&
                    effect_same_path(&a->effects[i].path, &b->effects[j].path);
        same = found;
    }
    return same;
}

/* Why the second summary asks for more than the first one, or NULL. */
static const char *asks_more(const FunctionSummary *told,
                             const FunctionSummary *s)
{
    for (size_t i = 0; i < s->premise_count; ++i) {
        const Premise *const p = &s->premises[i];
        const size_t a = name_in(told, s, p->a), b = name_in(told, s, p->b);
        bool asked = false;
        for (size_t k = 0; !asked && k < told->premise_count; ++k) {
            const Premise *const q = &told->premises[k];
            asked = p->kind == q->kind && a == q->a && b == q->b &&
                    p->size == q->size && p->what == q->what &&
                    p->write <= q->write && p->ends <= q->ends;
        }
        if (!asked)
            return "it takes more for granted than its premises tell";
    }
    return !same_relations(&told->relations, &s->relations) ||
                   !same_effects(&told->effects, &s->effects) ||
                   told->returns != s->returns
               ? "its summary relies on more than its premises tell"
               : NULL;
}

#endif
