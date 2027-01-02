#ifndef NEWLANG_CARRIED_PREMISE_INTERNAL_H
#define NEWLANG_CARRIED_PREMISE_INTERNAL_H

#include "call_premise_internal.h"

/* ---- What a caller takes for granted for its callee (#2596) ----
 *
 * A call inside of a definition that an audit checks. What the callee takes for
 * granted is shown by the caller here, or the caller takes it for granted in
 * its turn, under its own names. Else the body of the callee has to be opened.
 * So the premises of a definition follow from those of its callees.
 *
 * The body is walked all the same. What the walk takes for granted or changes,
 * and the premises of the callee do not tell, is written down: none may be. */

/* What a name of the callee is for the caller: a value, and the name that the
 * entry of the caller has for it. Each can be zero. */
typedef struct {
    NLValueId value;
    size_t name;
} Carried;

static size_t name_known(const NLSemanticContext *c, NLValueId value)
{
    if (!value)
        return 0;
    const NLSemanticValueView v = c->values[value - 1];
    const size_t named =
        v.reference.place && c->types[v.type - 1].view.kind == NL_TYPE_PTR
            ? c->places[v.reference.place - 1].named
            : v.reference.named;
    return named ? named : v.entry_name;
}

/* The name of a part of something that has a name. The caller can know nothing
 * of the part yet. */
static size_t name_part(NLSemanticContext *c, FunctionSummary *s, Named n)
{
    for (size_t i = 0; i < s->name_count; ++i)
        if (s->names[i].how == n.how && s->names[i].parent == n.parent &&
            s->names[i].step == n.step)
            return i + 1;
    return name_add(c, s, n);
}

static Carried carried_name(NLSemanticContext *c, FunctionSummary *mine,
                            const FunctionSummary *s, const NLValueId *values,
                            size_t name)
{
    if (!name)
        return (Carried){0};
    const Named n = s->names[name - 1];
    if (n.how == NAMED_PARAMETER)
        return (Carried){values[n.step], name_known(c, values[n.step])};
    const Carried whole = carried_name(c, mine, s, values, n.parent);
    Carried part = {0};
    if (whole.value) {
        const NLSemanticValueView v = c->values[whole.value - 1];
        if (n.how == NAMED_FIELD)
            part.value = n.step < v.field_count ? v.fields[n.step] : 0;
        else if (n.how == NAMED_VARIANT)
            part.value = v.variant == n.step + 1 ? v.sum_payload
                         : v.variant ? 0
                                     : nl_sem_payload_bounds(&v, n.step + 1);
        else if (v.reference.place)
            part.value = c->places[v.reference.place - 1].current_value;
    }
    if (part.value)
        part.name = name_known(c, part.value);
    else if (whole.name)
        part.name = name_part(c, mine,
                              (Named){.how = n.how,
                                      .parent = whole.name,
                                      .step = n.step,
                                      .type = n.type});
    return part;
}

/* A Domain of the callee, as the caller names it. */
static size_t carried_domain(const NLSemanticContext *c, Carried domain)
{
    const size_t name = name_of_domain(c, domain_in(c, domain.value));
    return name ? name : domain.name;
}

static void carry(NLSemanticContext *c, SummaryCall *call, Premise p)
{
    /* LIVE, BACKS, SIZE, ALONE, QUIET */
    if (p.kind <= PREMISE_QUIET && !door(DOOR_CARRY + p.kind))
        return;
    if (grow(&call->carried, &call->carried_count, sizeof(p),
             &c->summaries->failed))
        call->carried[call->carried_count - 1] = p;
}

/* Why the caller neither shows this nor can take it for granted, or NULL. */
static const char *carry_root(NLSemanticContext *c, const FunctionSummary *mine,
                              const FunctionSummary *s, const Premise *p,
                              Carried pointer, Carried domain,
                              SummaryCall *call)
{
    const NLReferenceFacts ref = pointer.value
                                     ? c->values[pointer.value - 1].reference
                                     : (NLReferenceFacts){0};
    const size_t name =
        ref.place ? c->places[ref.place - 1].named : pointer.name;
    if (name) {
        Premise q = *p;
        q.a = name;
        q.b = carried_domain(c, domain);
        if (ref.assumed)
            return "it is not known where the pointer leads";
        if (!q.b)
            return "another Domain governs the target";
        carry(c, call, q);
        if (!ref.place)
            return door(DOOR_CARRY_TWICE) &&
                           root_again(c, mine, name, 0, p->write || p->ends)
                       ? "a pointer is followed twice"
                       : NULL;
    }
    bool open = false;
    return pointer.value && domain.value
               ? premise_root_broken(c, s, p, pointer.value, domain.value,
                                     name != 0, &open)
               : "the caller does not know it";
}

static const char *carry_premise(NLSemanticContext *c, FunctionSummary *mine,
                                 const FunctionSummary *s, const Premise *p,
                                 SummaryCall *call)
{
    const NLValueId *const values = call->values;
    bool open;
    if (p->kind == PREMISE_ASSERT) {
        carry(c, call, *p);
        return NULL;
    }
    if (p->kind == PREMISE_PROMISE || p->kind == PREMISE_UNNAMED ||
        name_absent(c, s, values, p->a) || name_absent(c, s, values, p->b))
        return premise_broken(c, s, values, p, &open);
    const Carried a = carried_name(c, mine, s, values, p->a),
                  b = carried_name(c, mine, s, values, p->b);
    if (!p->a ||
        (!p->b && (p->kind == PREMISE_LIVE || p->kind == PREMISE_BACKS)))
        return "there is no name for it";
    if (p->kind == PREMISE_LIVE)
        return carry_root(c, mine, s, p, a, b, call);
    Premise q = *p;
    if (p->kind == PREMISE_ALONE || p->kind == PREMISE_QUIET) {
        q.a = carried_domain(c, a);
        q.ended = 0;
        for (size_t i = 0; p->kind == PREMISE_ALONE && i < 64; ++i) {
            const size_t name =
                p->ended >> i & 1 ? carried_name(c, mine, s, values, i + 1).name
                                  : 0;
            const NLPlaceId root =
                p->ended >> i & 1 ? named_root(c, s, values, i + 1) : 0;
            const size_t at = root ? c->places[root - 1].named : name;
            if (at && at <= 64)
                q.ended |= UINT64_C(1) << (at - 1);
        }
        for (size_t i = 0; p->kind == PREMISE_ALONE && door(DOOR_CARRY_ENDED) &&
                           i < c->place_count;
             ++i)
            if (!c->places[i].live && c->places[i].named &&
                c->places[i].named <= 64)
                q.ended |= UINT64_C(1) << (c->places[i].named - 1);
    } else {
        q.a = a.name;
        if (p->kind == PREMISE_BACKS) {
            const NLPlaceId root =
                b.value ? c->values[b.value - 1].reference.place : 0;
            q.b = root ? c->places[root - 1].named : b.name;
        }
    }
    /* What the caller received, it knows no more of than its own callers say.
     * What is its own it can show. */
    const bool given = q.a && (p->kind != PREMISE_BACKS || q.b);
    if (given)
        carry(c, call, q);
    if (given && (p->kind == PREMISE_BACKS || p->kind == PREMISE_SIZE))
        return NULL;
    const char *const why = premise_broken(c, s, values, p, &open);
    return given && open ? NULL : why;
}

/* One root under two names of the callee, which took them for two. */
static bool carried_meet(NLSemanticContext *c, FunctionSummary *mine,
                         const FunctionSummary *s, const SummaryCall *call)
{
    for (size_t i = 0; i < s->premise_count; ++i)
        for (size_t j = 0; j < i; ++j) {
            const Premise *const p = &s->premises[i], *const q =
                                                          &s->premises[j];
            if (p->kind != PREMISE_LIVE || q->kind != PREMISE_LIVE ||
                p->a == q->a || !(p->write || p->ends || q->write || q->ends))
                continue;
            const size_t a = carried_name(c, mine, s, call->values, p->a).name;
            if (a && a == carried_name(c, mine, s, call->values, q->a).name)
                return true;
        }
    return false;
}

/* Shows each premise of the callee, or takes it for granted in turn. Returns
 * why one can be neither, or NULL. */
static const char *carry_all(Check *check, const NLFunctionEntry *f,
                             const FunctionSummary *s, SummaryCall *call,
                             NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    FunctionSummary *const mine = premises_of(c);
    const char *why = f->body && f->body->foreign ? "a function of C"
                      : s->collected && (s->returns || !s->walked)
                          ? s->more
                          : "its own check is refused";
    /* The walk can add names, and `s` can be `mine` in a cycle of calls. */
    for (size_t i = 0; !why && i < s->premise_count; ++i) {
        const Premise *const p = &s->premises[i];
        why = carry_premise(c, mine, s, p, call);
        if (!why && premise_meets(c, s, call->values, p))
            why = "another name that is changed leads to the same root";
    }
    size_t a, b;
    if (!why && door(DOOR_CARRY_MEET) && carried_meet(c, mine, s, call))
        why = "two names lead to one root";
    if (!why && domains_meet(c, s, call->values, &a, &b))
        why = "two names are one Domain";
    if (!why && s->unused)
        why = arguments_broken(check, f, s, call, span);
    else if (!why)
        why = summary_refuses(check, f, s, &call->lent, span);
    return why;
}

/* The same for an entry, which has nobody to take anything from. */
static const char *show_all(Check *check, const NLFunctionEntry *f,
                            const FunctionSummary *s, const SummaryCall *call,
                            NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    const char *why = s->more;
    bool open;
    for (size_t i = 0; !why && i < s->premise_count; ++i) {
        why = premise_broken(c, s, call->values, &s->premises[i], &open);
        if (!why && premise_meets(c, s, call->values, &s->premises[i]))
            why = "another name that is changed leads to the same root";
    }
    size_t a, b;
    if (!why && domains_meet(c, s, call->values, &a, &b))
        why = "two names are one Domain";
    return why ? why : arguments_broken(check, f, s, call, span);
}

static bool call_arguments(Check *check, const NLFunctionEntry *f,
                           const NLCheckedNodeId *arguments, SummaryCall *call)
{
    bool all = true;
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *const a = view(check, arguments[i]);
        call->values[i] = a->result_count == 1 ? a->results[0].value : 0;
        all &= call->values[i] != 0;
    }
    call->lent =
        lent_places(check->context, f->parameters, call->values, f->count);
    return all;
}

/* The callee follows pointers that the caller received. So the caller knows
 * from now on which Domain governs each root, and that it is live, as it would
 * after a walk of the body. */
static bool roots_followed(Check *check, const FunctionSummary *s,
                           const NLValueId *values, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    for (size_t i = 0; i < s->premise_count; ++i) {
        const Premise *const p = &s->premises[i];
        bool gone = false;
        if (p->kind != PREMISE_LIVE || name_absent(c, s, values, p->a))
            continue;
        const NLValueId pointer = named_value(c, s, values, p->a, &gone);
        const NLDomainId domain =
            domain_in(c, named_value(c, s, values, p->b, &gone));
        if (!pointer || !domain || domain > check->symbolic_domains)
            continue;
        const NLSemanticValueView v = c->values[pointer - 1];
        if (symbolic_owner_pointer(check, &v)) {
            learn_governor(check, v.reference.place, domain);
        } else if (check->definition && !v.reference.place &&
                   !v.reference_count &&
                   v.reference.provenance == NL_PROVENANCE_UNKNOWN &&
                   ordinary_root_pointer(c, v.type)) {
            const NLTypeId target = c->types[v.type - 1].view.target;
            const NLValueId held =
                unknown_product_member(check, target, span, 0);
            NLPlaceId root;
            if (!held ||
                !host(check,
                      nl_sem_new_place(c, target, domain, true, held, &root),
                      span))
                return false;
            premise_link(c, pointer, domain, p->write, root);
        }
    }
    return true;
}

/* Before a call that goes by a summary whose premises the signature does not
 * tell. The premises that the caller takes for granted are its own after it. */
static bool premises_shown(Check *check, NLCheckedNodeId id,
                           const NLFunctionEntry *f,
                           const NLCheckedNodeId *arguments)
{
    NLSemanticContext *const c = check->context;
    const NLSourceSpan span = view(check, id)->span;
    const size_t function = view(check, id)->function;
    if (c->premises_given)
        return true;
    const FunctionSummary *const mine = premises_of(c), *const s = summary_of(
                                                            c->summaries,
                                                            function);
    SummaryCall call = {0};
    const char *const why = !call_arguments(check, f, arguments, &call)
                                ? "an argument has no value"
                            : mine ? carry_all(check, f, s, &call, span)
                                   : show_all(check, f, s, &call, span);
    for (size_t i = 0; !why && i < call.carried_count; ++i)
        premise_add(c, call.carried[i]);
    const bool followed =
        why || !mine || roots_followed(check, s, call.values, span);
    free(call.carried);
    free(call.lent.places);
    if (why)
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "SUMMARY-PREMISE",
             why);
    return !why && followed;
}

/* Before the walk of a call, while the summaries are collected. */
static void carried_begin(Check *check, NLCheckedNodeId id,
                          const NLFunctionEntry *f,
                          const NLCheckedNodeId *arguments, SummaryCall *call)
{
    NLSemanticContext *const c = check->context;
    const NLSourceSpan span = view(check, id)->span;
    /* Each can be the first to ask, which moves the other one. */
    if (!premises_of(c) || !c->summaries->lines ||
        !summary_of(c->summaries, view(check, id)->function))
        return;
    FunctionSummary *const mine = premises_of(c);
    const FunctionSummary *const s =
        summary_of(c->summaries, view(check, id)->function);
    (void)call_arguments(check, f, arguments, call);
    call->places = c->place_count;
    call->before = malloc((c->place_count + 1) * sizeof(*call->before));
    if (!call->before) {
        c->summaries->failed = true;
        return;
    }
    for (size_t i = 0; i < c->place_count; ++i)
        call->before[i] = c->places[i].current_value;
    call->inside = true;
    call->carries = carry_all(check, f, s, call, span);
    /* Which places the callee can change. */
    call->touched = calloc(c->place_count + 1, sizeof(*call->touched));
    call->lived = calloc(c->place_count + 1, sizeof(*call->lived));
    if (!call->touched || !call->lived)
        c->summaries->failed = true;
    for (size_t i = 0; !c->summaries->failed && i < c->place_count; ++i) {
        call->lived[i] = c->places[i].live;
        for (size_t k = 0; !call->touched[i] && k < s->premise_count; ++k) {
            const Premise *const p = &s->premises[k];
            const NLPlaceId root =
                p->kind == PREMISE_LIVE && (p->write || p->ends)
                    ? named_root(c, s, call->values, p->a)
                    : 0;
            call->touched[i] = door(DOOR_CARRY_LEFT) && root &&
                               nl_fixed_overlap(c, root, i + 1);
        }
        for (size_t k = 0; !call->touched[i] && k < call->lent.count; ++k)
            call->touched[i] =
                call->lent.places[k].writable &&
                nl_fixed_overlap(c, call->lent.places[k].place, i + 1);
    }
    /* The premises of the walk are told apart from those before it. */
    call->earlier = mine->premises;
    call->earlier_count = mine->premise_count;
    mine->premises = NULL;
    mine->premise_count = 0;
    /* An arm of the caller says nothing of the arms of the callee. */
    call->unreached = premises_unreached(c, false);
}

static bool premise_covered(const Premise *p, const SummaryCall *call)
{
    for (size_t i = 0; i < call->carried_count; ++i) {
        const Premise *const q = &call->carried[i];
        if (p->kind == q->kind && p->a == q->a && p->b == q->b &&
            p->what == q->what && p->write <= q->write && p->ends <= q->ends &&
            !(q->ended & ~p->ended) && (p->size == q->size || !p->size) &&
            p->alignment <= q->alignment)
            return true;
    }
    return false;
}

/* After the walk. The premises of the caller are those that the callee has, if
 * they can be told, and else those of the walk. */
static void carried_end(Check *check, NLCheckedNodeId id, bool passed,
                        SummaryCall *call)
{
    const NLSemanticContext *const c = check->context;
    FunctionSummary *const mine = call->inside ? premises_of(c) : NULL;
    if (!mine)
        goto done;
    FILE *const out = c->summaries->lines;
    const size_t callee = view(check, id)->function;
    const NLFunctionEntry *const f =
        &c->functions[c->summaries->draft->function - 1];
    Premise *const walk = mine->premises;
    const size_t count = mine->premise_count;
    mine->premises = call->earlier;
    mine->premise_count = call->earlier_count;
    (void)premises_unreached(c, call->unreached);
    fprintf(out,
            "{\"inside\":\"%s\",\"callee\":\"%s\",\"at\":%zu,\"again\":%s,"
            "\"passed\":%s,\"carried\":%zu",
            f->name, c->functions[callee - 1].name,
            view(check, id)->span.start_byte,
            c->summaries->weakened ? "true" : "false",
            passed ? "true" : "false", call->carried_count);
    if (check->body_function)
        position_write(c->summaries, "place",
                       c->functions[check->body_function - 1].body,
                       view(check, id)->span.start_byte);
    reason_write(out, "not_carried", call->carries);
    if (!passed) {
        reason_write(out, "refused", check->diagnostic.diagnostic.code);
        reason_write(out, "category", check->diagnostic.diagnostic.category);
    }
    /* First those that the summary had to tell, and then those of arms that no
     * execution enters here. */
    size_t missing = 0;
    for (int unreached = 0; passed && !call->carries && unreached < 2;
         ++unreached) {
        size_t written = 0;
        for (size_t i = 0; i < count; ++i)
            if (!walk[i].own && walk[i].unreached == unreached &&
                !premise_covered(&walk[i], call)) {
                fputs(written++   ? ","
                      : unreached ? ",\"carried_unreached\":["
                                  : ",\"carried_lacks\":[",
                      out);
                premise_write(out, c, f, mine, &walk[i]);
            }
        if (written)
            fputc(']', out);
        missing += written;
    }
    size_t changed = 0;
    for (size_t i = 0;
         passed && !call->carries && !c->summaries->failed && i < call->places;
         ++i)
        changed += !call->touched[i] &&
                   ((c->places[i].current_value != call->before[i] &&
                     !(c->places[i].fixed_field_count &&
                       c->places[i].current_value)) ||
                    c->places[i].live != call->lived[i]);
    if (changed)
        fprintf(out, ",\"carried_changed\":%zu", changed);
    const bool told = passed && !call->carries && !missing && !changed;
    for (size_t i = 0; told && i < call->carried_count; ++i)
        premise_add(c, call->carried[i]);
    for (size_t i = 0; i < count; ++i)
        if (!told || walk[i].own)
            premise_add(c, walk[i]);
    fputs("}\n", out);
    free(walk);
done:
    free(call->lent.places);
    free(call->before);
    free(call->carried);
    free(call->touched);
    free(call->lived);
}

#endif
