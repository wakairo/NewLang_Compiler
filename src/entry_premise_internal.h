#ifndef NEWLANG_ENTRY_PREMISE_INTERNAL_H
#define NEWLANG_ENTRY_PREMISE_INTERNAL_H

#include "premise_door_internal.h"

/* ---- What a definition takes for granted (#2596) ----
 *
 * The world in which a definition is checked starts from nothing. So what the
 * check relies on, and no caller has shown, comes in at one of four places:
 * what check_definition_path puts there, what an operation learns of it later,
 * a question to the whole world that is answered with "nothing else", and a
 * rule that is weaker for a definition. Each of them is a door below. To pass
 * one leaves a premise. A premise that no name of the entry can tell stays, as
 * one that no call shows: the body has to be opened.
 *
 * What a trial takes for granted stays when the trial is not kept. A loop that
 * replaces an owner is checked again with a new one in its place, and only the
 * first pass has seen what the loop does to the owner of the caller. To keep
 * too much opens a body, and no more.
 *
 * A call that shows all of them goes by the summary (told_call_internal.h). */

static FunctionSummary *premises_of(const NLSemanticContext *c)
{
    return c->summaries && c->summaries->collecting && c->summaries->draft
               ? summary_of(c->summaries, c->summaries->draft->function)
               : NULL;
}

/* The arms of a match on a known variant are all checked. What only another arm
 * than the one that runs asks for is kept, and told apart. Returns what was. */
static bool premises_unreached(const NLSemanticContext *c, bool unreached)
{
    const bool before = c->summaries && c->summaries->unreached;
    if (c->summaries)
        c->summaries->unreached = unreached;
    return before;
}

static void premise_add(const NLSemanticContext *c, Premise p)
{
    FunctionSummary *const s = premises_of(c);
    if (!s)
        return;
    p.unreached |= c->summaries->unreached;
    for (size_t i = 0; i < s->premise_count; ++i) {
        Premise *const o = &s->premises[i];
        if (o->kind == p.kind && o->a == p.a && o->b == p.b &&
            o->size == p.size && o->what == p.what) {
            o->write |= p.write;
            o->ends |= p.ends;
            o->unreached &= p.unreached;
            o->own &= p.own;
            o->ended &= p.ended;
            if (o->alignment < p.alignment)
                o->alignment = p.alignment;
            return;
        }
    }
    if (grow(&s->premises, &s->premise_count, sizeof(p), &c->summaries->failed))
        s->premises[s->premise_count - 1] = p;
}

static void premise_unnamed(const NLSemanticContext *c, size_t d,
                            const char *what)
{
    if (door(d))
        premise_add(c, (Premise){.kind = PREMISE_UNNAMED, .what = what});
}

/* A rule that is weaker for a definition, and that no call asks in full. */
static bool premise_loose(const NLSemanticContext *c, const char *what)
{
    premise_unnamed(c, DOOR_LOOSE, what);
    return true;
}

/* What a parameter of the definition gives to a call inside of it. The callee
 * does not rest on it. */
static bool premise_own(const NLSemanticContext *c, const char *what)
{
    if (door(DOOR_LOOSE))
        premise_add(
            c, (Premise){.kind = PREMISE_UNNAMED, .what = what, .own = true});
    return true;
}

static void premise_promise(const NLSemanticContext *c, size_t d,
                            const char *what)
{
    if (door(d))
        premise_add(c, (Premise){.kind = d == DOOR_ASSERT ? PREMISE_ASSERT
                                                          : PREMISE_PROMISE,
                                 .what = what});
}

/* ---- The names ---- */

static size_t name_add(NLSemanticContext *c, FunctionSummary *s, Named n)
{
    if (n.value) {
        const NLSemanticValueView v = c->values[n.value - 1];
        n.type = v.type;
    }
    size_t name = 1;
    while (name <= s->name_count && (s->names[name - 1].how != n.how ||
                                     s->names[name - 1].parent != n.parent ||
                                     s->names[name - 1].step != n.step))
        ++name;
    if (name > s->name_count &&
        !grow(&s->names, &s->name_count, sizeof(n), &c->summaries->failed))
        return 0;
    s->names[name - 1] = n;
    /* The value says its name. Another arm gives the same number to another
     * value, so the name does not say the number. */
    if (n.value) {
        NLSemanticValueView *const v = &c->values[n.value - 1];
        v->entry_name = (uint32_t)name;
        if (v->type == nl_semantic_domain_type(c) && v->domain)
            c->domains[v->domain - 1].entry_name = (uint32_t)name;
    }
    return name;
}

enum {
    NAME_DEPTH = 8 /* what lies deeper has no name */
};
static void name_parts(NLSemanticContext *c, FunctionSummary *s, Named n,
                       size_t depth)
{
    if (!n.value || depth > NAME_DEPTH)
        return;
    const size_t name = name_add(c, s, n);
    if (!name)
        return;
    const NLSemanticValueView v = c->values[n.value - 1];
    const NLSemanticTypeKind kind = c->types[v.type - 1].view.kind;
    if (kind == NL_TYPE_PTR || kind == NL_TYPE_SUM)
        c->values[n.value - 1].reference.named = name;
    if ((kind == NL_TYPE_PTR || kind == NL_TYPE_REF) && v.reference.place &&
        v.reference.provenance == NL_PROVENANCE_VALID) {
        NLSemanticPlaceView *const root = &c->places[v.reference.place - 1];
        root->named = name;
        name_parts(c, s,
                   (Named){.how = NAMED_TARGET,
                           .parent = name,
                           .value = root->current_value},
                   depth + 1);
    }
    if (kind == NL_TYPE_SUM && v.variant && v.sum_payload)
        name_parts(c, s,
                   (Named){.how = NAMED_VARIANT,
                           .parent = name,
                           .step = v.variant - 1,
                           .value = v.sum_payload},
                   depth + 1);
    for (size_t i = 0; i < v.field_count; ++i)
        name_parts(c, s,
                   (Named){.how = NAMED_FIELD,
                           .parent = name,
                           .step = i,
                           .value = v.fields[i]},
                   depth + 1);
}

/* A variant of a named sum that nobody knows. */
static size_t premise_variant(NLSemanticContext *c, size_t sum, size_t variant,
                              NLTypeId type)
{
    FunctionSummary *const s = premises_of(c);
    if (!s || !sum || sum > s->name_count)
        return 0;
    return name_add(c, s,
                    (Named){.how = NAMED_VARIANT,
                            .parent = sum,
                            .step = variant - 1,
                            .type = type});
}

static size_t name_of_domain(const NLSemanticContext *c, NLDomainId domain)
{
    return domain ? c->domains[domain - 1].entry_name : 0;
}

static size_t name_of_value(const NLSemanticContext *c, NLValueId value)
{
    return value ? c->values[value - 1].entry_name : 0;
}

/* A parameter whose parts all have a name, a fact that is unknown, or a rule
 * of its own at a call. Every other type is refused here, so that a new one
 * cannot pass unseen. */
static bool type_named_whole(const NLSemanticContext *c, NLTypeId type,
                             size_t depth)
{
    const NLTypeEntry *const t = &c->types[type - 1];
    const NLSemanticTypeKind kind = t->view.kind;
    if (depth > NAME_DEPTH)
        return false;
    if (nl_integer_kind(kind) || kind == NL_TYPE_BOOL || kind == NL_TYPE_UNIT ||
        kind == NL_TYPE_BYTE || kind == NL_TYPE_UINTPTR ||
        kind == NL_TYPE_ALLOCATION || kind == NL_TYPE_STORAGE ||
        type == nl_semantic_domain_type(c))
        return true;
    /* A pointer leads on to what the definition asks of it. */
    if (kind == NL_TYPE_PTR)
        return nl_allocated_type(c, t->view.target);
    if (kind == NL_TYPE_ARRAY)
        return type_named_whole(c, t->view.target, depth + 1);
    if (kind == NL_TYPE_SUM) {
        for (size_t i = 0; i < t->view.variant_count; ++i)
            if (t->variant_types[i] &&
                !type_named_whole(c, t->variant_types[i], depth + 1))
                return false;
        return true;
    }
    for (size_t i = 0; t->view.field_count && i < t->view.field_count; ++i)
        if (!type_named_whole(c, t->field_types[i], depth + 1))
            return false;
    return t->view.field_count != 0;
}

static bool parameter_named(const NLSemanticContext *c, NLTypeId type)
{
    const NLTypeId carrier =
        nl_span_option_type(c, type) ? c->types[type - 1].option_target : type;
    const NLSemanticTypeView t = c->types[carrier - 1].view;
    if (t.kind != NL_TYPE_REF && t.kind != NL_TYPE_SPAN)
        return type_named_whole(c, carrier, 0);
    return !t.is_exclusive && type_named_whole(c, t.target, 0);
}

static bool type_leads_to_roots(const NLSemanticContext *c, NLTypeId type,
                                size_t depth)
{
    const NLTypeEntry *const t = &c->types[type - 1];
    const NLSemanticTypeKind kind = t->view.kind;
    if (depth > NAME_DEPTH || kind == NL_TYPE_PTR ||
        kind == NL_TYPE_ALLOCATION || kind == NL_TYPE_STORAGE ||
        type == nl_semantic_domain_type(c))
        return true;
    if (kind == NL_TYPE_REF || kind == NL_TYPE_SPAN || kind == NL_TYPE_ARRAY)
        return type_leads_to_roots(c, t->view.target, depth + 1);
    for (size_t i = 0; i < t->view.variant_count; ++i)
        if (t->variant_types[i] &&
            type_leads_to_roots(c, t->variant_types[i], depth + 1))
            return true;
    for (size_t i = 0; i < t->view.field_count; ++i)
        if (type_leads_to_roots(c, t->field_types[i], depth + 1))
            return true;
    return false;
}

/* The answer to a call is used again for other arguments. It does not say what
 * the body took for granted of the first ones, so the body is walked again. */
static bool premises_need_body(const NLSemanticContext *c, size_t function)
{
    const NLFunctionEntry *const f = &c->functions[function - 1];
    for (size_t i = 0; premises_of(c) && i < f->count; ++i)
        if (type_leads_to_roots(c, f->parameters[i], 0))
            return true;
    return false;
}

/* ---- The doors ---- */

/* Each time that a pointer is followed whose target nobody knows, it leads to
 * a new root. They are all one, so after a change no more is known of them. */
static bool root_again(const NLSemanticContext *c, const FunctionSummary *s,
                       size_t name, NLPlaceId but, bool changed)
{
    bool again = false;
    for (size_t i = 0; name && !again && i < c->place_count; ++i)
        again = i + 1 != but && c->places[i].named == name;
    for (size_t i = 0; again && !changed && i < s->premise_count; ++i) {
        const Premise *const p = &s->premises[i];
        changed =
            p->kind == PREMISE_LIVE && p->a == name && (p->write || p->ends);
    }
    return again && changed;
}

static void premise_root(const NLSemanticContext *c, NLPlaceId place,
                         NLDomainId domain, size_t d)
{
    const FunctionSummary *const s = premises_of(c);
    if (s && door(d))
        premise_add(c,
                    (Premise){.kind = PREMISE_LIVE,
                              .a = c->places[place - 1].named,
                              .b = name_of_domain(c, domain),
                              .write = d == DOOR_WRITE || d == DOOR_LOOP_OWNER,
                              .ends = d == DOOR_END});
    if (s && root_again(c, s, c->places[place - 1].named, place, false))
        premise_unnamed(c, DOOR_LOOSE, "a pointer is followed twice");
}

static void premise_alone(const NLSemanticContext *c, NLDomainId domain,
                          NLPlaceId but, size_t d)
{
    const FunctionSummary *const s = premises_of(c);
    if (!s || !door(d))
        return;
    Premise p = {.kind = PREMISE_ALONE, .a = name_of_domain(c, domain)};
    for (size_t i = 0; i < c->place_count; ++i) {
        const size_t name = c->places[i].named;
        if (name && name <= 64 && (!c->places[i].live || i + 1 == but))
            p.ended |= UINT64_C(1) << (name - 1);
    }
    premise_add(c, p);
}

static void premise_quiet(const NLSemanticContext *c, NLDomainId domain)
{
    const FunctionSummary *const s = premises_of(c);
    if (s && door(DOOR_EXCLUSIVE))
        premise_add(c, (Premise){.kind = PREMISE_QUIET,
                                 .a = name_of_domain(c, domain)});
}

/* Whether the definition changed, on some way, what this pointer leads to. The
 * root can be new here all the same: an arm that ended knew it, or a call. */
static bool name_changed(const NLSemanticContext *c, size_t name)
{
    const Effect *e = c->summaries->log.newest;
    const size_t since = c->summaries->draft->since;
    while (e && e->last > since && e->name != name)
        e = e->older;
    return e && e->last > since;
}

/* `pointer` leads to this new root, which only the caller knows. */
static void premise_link(NLSemanticContext *c, NLValueId pointer,
                         NLDomainId domain, bool write, NLPlaceId root)
{
    FunctionSummary *const s = premises_of(c);
    if (!s)
        return;
    const size_t name = c->values[pointer - 1].reference.named;
    c->places[root - 1].named = name;
    premise_root(c, root, domain, DOOR_LINK);
    if (write)
        premise_root(c, root, domain, DOOR_WRITE);
    if (name && name_changed(c, name))
        premise_unnamed(c, DOOR_LOOSE, "a pointer is followed twice");
    if (name)
        name_parts(c, s,
                   (Named){.how = NAMED_TARGET,
                           .parent = name,
                           .value = c->places[root - 1].current_value},
                   0);
}

static void premise_backs(const NLSemanticContext *c, NLValueId allocation,
                          NLBackingRegionId region)
{
    const FunctionSummary *const s = premises_of(c);
    if (!s || !door(DOOR_BACKING))
        return;
    premise_add(c, (Premise){.kind = PREMISE_BACKS,
                             .a = name_of_value(c, allocation),
                             .b = c->regions[region - 1].named});
}

static void premise_size(NLSemanticContext *c, NLValueId storage, size_t size,
                         size_t alignment)
{
    const FunctionSummary *const s = premises_of(c);
    if (s)
        c->regions[c->values[storage - 1].occupancy.region - 1].named =
            name_of_value(c, storage);
    if (s && door(DOOR_STORAGE))
        premise_add(c, (Premise){.kind = PREMISE_SIZE,
                                 .a = name_of_value(c, storage),
                                 .size = size,
                                 .alignment = alignment});
}

/* Starts one case of a definition. What is said of the other cases stays. */
static void premises_begin(Check *definition, size_t function,
                           const NLValueId *values, SummaryDraft *draft)
{
    NLSemanticContext *const c = definition->context;
    if (!c->summaries || !c->summaries->collecting)
        return;
    const NLFunctionEntry *const f = &c->functions[function - 1];
    draft->function = function;
    c->summaries->draft = draft;
    FunctionSummary *const s = premises_of(c);
    if (!s)
        return;
    s->walked = true;
    for (size_t i = 0; i < f->count; ++i) {
        name_parts(
            c, s,
            (Named){.how = NAMED_PARAMETER, .step = i, .value = values[i]}, 0);
        if (!parameter_named(c, f->parameters[i]))
            premise_unnamed(c, DOOR_TYPE, "a parameter of this type");
    }
    if (f->summary)
        premise_unnamed(c, DOOR_ROUTE, "a cycle of calls");
}

/* A definition that passes by a check of its own has told nothing. */
static void premises_end(const NLSemanticContext *c, FunctionSummary *s)
{
    if (!s->walked && door(DOOR_ROUTE) &&
        grow(&s->premises, &s->premise_count, sizeof(*s->premises),
             &c->summaries->failed))
        s->premises[s->premise_count - 1] =
            (Premise){.kind = PREMISE_UNNAMED,
                      .what = "a rule for this shape of function"};
}

/* Whether a call that shows the premises needs no more than the summary. So far
 * only where the function ends nothing that it gets to: it reads and changes
 * roots that live on, and gives back what has no link. */
static bool premises_suffice(const NLSemanticContext *c,
                             const NLFunctionEntry *f, const FunctionSummary *s)
{
    if (!s->walked || s->more || s->effects.unknown || f->summary ||
        f->body->foreign || !summarized_value_type(c, f->result))
        return false;
    /* Nobody has looked yet at what else a signature can leave out. C, which
     * shows nothing, has neither of these two to pass. */
    bool follows = false;
    for (size_t i = 0; i < f->count; ++i) {
        const NLSemanticTypeView t = c->types[f->parameters[i] - 1].view;
        follows |=
            t.kind == NL_TYPE_PTR ||
            (t.kind == NL_TYPE_REF && t.target == nl_semantic_domain_type(c));
    }
    if (!follows)
        return false;
    for (size_t i = 0; i < s->premise_count; ++i) {
        const Premise *const p = &s->premises[i];
        if (p->kind != PREMISE_ASSERT &&
            (p->kind != PREMISE_LIVE || !p->a || !p->b || p->ends))
            return false;
    }
    for (size_t i = 0; i < s->effects.count; ++i) {
        const SummaryEffect *const e = &s->effects.effects[i];
        bool known = !e->name;
        for (size_t k = 0; !known && k < s->premise_count; ++k)
            known = s->premises[k].kind == PREMISE_LIVE &&
                    s->premises[k].a == e->name && s->premises[k].write;
        if (e->kind != EFFECT_CHANGE || !known)
            return false;
    }
    return true;
}

static void premises_free(FunctionSummary *s)
{
    free(s->names);
    free(s->premises);
    free(s->relies_on);
}

/* This definition holds only as long as that of the other function does. */
static void premise_relies(const NLSemanticContext *c, size_t function)
{
    FunctionSummary *const s = premises_of(c);
    if (!s)
        return;
    if (!s->relies_on &&
        !(s->relies_on = calloc(c->function_count, sizeof(*s->relies_on))))
        c->summaries->failed = true;
    else
        s->relies_on[function - 1] = true;
}

static void name_write(FILE *out, const NLSemanticContext *c,
                       const NLFunctionEntry *f, const FunctionSummary *s,
                       size_t name)
{
    if (!name) {
        fputs("(no name)", out);
        return;
    }
    const Named n = s->names[name - 1];
    if (n.how == NAMED_PARAMETER) {
        fputs(f->body->parameter_names[n.step], out);
        return;
    }
    if (n.how == NAMED_TARGET)
        fputs("(*", out);
    name_write(out, c, f, s, n.parent);
    const NLTypeEntry *const t = &c->types[s->names[n.parent - 1].type - 1];
    if (n.how == NAMED_TARGET)
        fputc(')', out);
    else if (n.how == NAMED_VARIANT)
        fprintf(out, "?%s", t->variant_names[n.step]);
    else if (t->view.kind == NL_TYPE_ARRAY)
        fprintf(out, "[%zu]", n.step);
    else
        fprintf(out, ".%s", t->field_names[n.step]);
}

static void premise_write(FILE *out, const NLSemanticContext *c,
                          const NLFunctionEntry *f, const FunctionSummary *s,
                          const Premise *p)
{
    fputc('"', out);
    if (p->what) {
        fprintf(out, "%s%s\"",
                p->kind == PREMISE_UNNAMED   ? "no name: "
                : p->kind == PREMISE_PROMISE ? "promised: "
                                             : "asserted: ",
                p->what);
        return;
    }
    name_write(out, c, f, s, p->a);
    if (p->kind == PREMISE_SIZE && p->size)
        fprintf(out, " has size %zu and is a whole backing", p->size);
    else if (p->kind == PREMISE_SIZE)
        fputs(" is a whole backing", out);
    else if (p->kind == PREMISE_QUIET)
        fputs(" governs nothing that is in use", out);
    else if (p->kind == PREMISE_ALONE)
        fputs(" governs nothing but what is ended here", out);
    else {
        fputs(p->kind == PREMISE_BACKS ? " is the backing of "
              : p->ends && p->write    ? " is live to write and to end under "
              : p->ends                ? " is live to end under "
              : p->write               ? " is live to write under "
                                       : " is live to read under ",
              out);
        name_write(out, c, f, s, p->b);
    }
    const char *next = ":";
    for (size_t i = 0; p->kind == PREMISE_ALONE && i < 64; ++i)
        if (p->ended >> i & 1) {
            fputs(next, out);
            fputc(' ', out);
            name_write(out, c, f, s, i + 1);
            next = ",";
        }
    fputc('"', out);
}

static void premises_write(FILE *out, const NLSemanticContext *c,
                           const NLFunctionEntry *f, const FunctionSummary *s)
{
    const char *next = "";
    for (size_t i = 0; i < s->premise_count; ++i) {
        fputs(next, out);
        premise_write(out, c, f, s, &s->premises[i]);
        next = ",";
    }
    for (size_t i = 0; i < s->premise_count; ++i)
        for (size_t j = 0; j < i; ++j) {
            const Premise *const p = &s->premises[i], *const q =
                                                          &s->premises[j];
            if (p->kind != PREMISE_LIVE || q->kind != PREMISE_LIVE ||
                p->a == q->a || !p->a || !q->a ||
                !(p->write || p->ends || q->write || q->ends))
                continue;
            fprintf(out, "%s\"", next);
            name_write(out, c, f, s, q->a);
            fputs(" and ", out);
            name_write(out, c, f, s, p->a);
            fputs(" lead to different roots\"", out);
            next = ",";
        }
    for (size_t i = 0; i < s->name_count; ++i)
        for (size_t j = 0; j < i; ++j)
            if (s->names[i].type == nl_semantic_domain_type(c) &&
                s->names[j].type == s->names[i].type) {
                fprintf(out, "%s\"", next);
                name_write(out, c, f, s, j + 1);
                fputs(" and ", out);
                name_write(out, c, f, s, i + 1);
                fputs(" are different Domains\"", out);
                next = ",";
            }
    fputs("],\"relies_on\":[", out);
    next = "";
    for (size_t i = 0; s->relies_on && i < c->function_count; ++i)
        if (s->relies_on[i]) {
            fprintf(out, "%s\"%s\"", next, c->functions[i].name);
            next = ",";
        }
}

#endif
