#ifndef NEWLANG_RECURSION_CHECK_INTERNAL_H
#define NEWLANG_RECURSION_CHECK_INTERNAL_H

/* Calls that can enter an active function again (section 34.8). Such a call
 * does not open the body. Its signature tells what it does: the result can be
 * every value of its type, and everything that a ref or span to write names can
 * have changed. In return the body is checked for every value of its
 * parameters, and for every way in which they can name the same storage. */

/* Data that a call can copy and that names no place. */
static bool cycle_data(const NLSemanticContext *c, NLTypeId type)
{
    const NLTypeEntry *const t = &c->types[type - 1];
    if (type == nl_semantic_unit_type(c))
        return true;
    if (!t->view.is_copy || t->foreign)
        return false;
    switch (t->view.kind) {
    case NL_TYPE_PTR:
    case NL_TYPE_REF:
    case NL_TYPE_SPAN:
    case NL_TYPE_SLOT:
    case NL_TYPE_ALLOCATION:
    case NL_TYPE_STORAGE:
        return false;
    case NL_TYPE_ARRAY:
        return nl_fixed_array_type(c, type) && !t->view.unknown_extent &&
               cycle_data(c, t->view.target);
    case NL_TYPE_SUM:
        for (size_t i = 0; i < t->view.variant_count; ++i)
            if (t->variant_types[i] && !cycle_data(c, t->variant_types[i]))
                return false;
        return nl_ordinary_copy_sum_type(c, type);
    default:
        for (size_t i = 0; i < t->view.field_count; ++i)
            if (!cycle_data(c, t->field_types[i]))
                return false;
        return !t->view.field_count || nl_ordinary_copy_product_type(c, type);
    }
}

/* A HeapArray of such data, or a struct with one. */
static bool cycle_owner(const NLSemanticContext *c, NLTypeId type)
{
    const NLTypeEntry *const t = &c->types[type - 1];
    if (nl_heap_array_type(c, type))
        return cycle_data(c, t->view.target);
    if (!t->view.owns_heap || t->foreign || t->linked ||
        !nl_ordinary_copy_product_type(c, type))
        return false;
    for (size_t i = 0; i < t->view.field_count; ++i)
        if (!cycle_data(c, t->field_types[i]) &&
            !cycle_owner(c, t->field_types[i]))
            return false;
    return true;
}

/* A ref or a span of such data. A ref to read can also lend an owner: no body
 * can release, exchange or write what it names by way of this ref. */
static bool cycle_range(const NLSemanticContext *c, NLTypeId type)
{
    const NLSemanticTypeView t = c->types[type - 1].view;
    if (t.kind == NL_TYPE_REF && !t.is_exclusive)
        return cycle_data(c, t.target) ||
               (t.access != NL_ACCESS_WRITE && cycle_owner(c, t.target));
    return t.kind == NL_TYPE_SPAN && cycle_data(c, t.target);
}

static bool cycle_writes(const NLSemanticContext *c, NLTypeId type)
{
    return cycle_range(c, type) &&
           c->types[type - 1].view.access == NL_ACCESS_WRITE;
}

static bool cycle_signature(const NLSemanticContext *c,
                            const NLFunctionEntry *function)
{
    for (size_t i = 0; i < function->count; ++i)
        if (!cycle_data(c, function->parameters[i]) &&
            !cycle_range(c, function->parameters[i]))
            return false;
    return !function->owner_receiver && cycle_data(c, function->result);
}

/* Where one parameter lies inside what another one names. */
enum {
    CYCLE_PART_DEPTH = 8,
    CYCLE_PARTS = 16,   /* of one parameter */
    CYCLE_WORLDS = 1024 /* of one function */
};
#define CYCLE_ELEMENT SIZE_MAX /* some element of an Array */
typedef struct {
    size_t holder; /* the other parameter, from one; zero for its own place */
    size_t steps[CYCLE_PART_DEPTH]; /* the index of a field, or an element */
    size_t depth;
} CyclePart;
typedef struct {
    CyclePart parts[CYCLE_PARTS];
    size_t count;
} CycleParts;

/* Adds every place of this type for the parameter. It returns false if there
 * is one that a formal place cannot stand for. */
static bool cycle_parts(const NLSemanticContext *c, NLTypeId at,
                        NLTypeId parameter, CyclePart *path, bool element,
                        bool hidden, CycleParts *out)
{
    const NLSemanticTypeView t = c->types[at - 1].view;
    const NLSemanticTypeView p = c->types[parameter - 1].view;
    const bool span = p.kind == NL_TYPE_SPAN;
    if (span ? t.kind == NL_TYPE_ARRAY && t.target == p.target
             : at == p.target) {
        if (hidden || (span && element) || out->count == CYCLE_PARTS)
            return false;
        out->parts[out->count++] = *path;
        return true;
    }
    if (t.kind == NL_TYPE_SUM) {
        bool all = true;
        for (size_t i = 0; i < t.variant_count; ++i)
            if (c->types[at - 1].variant_types[i])
                all &= cycle_parts(c, c->types[at - 1].variant_types[i],
                                   parameter, path, element, true, out);
        return all;
    }
    const bool array = t.kind == NL_TYPE_ARRAY;
    const size_t count = array ? t.element_count != 0 : t.field_count;
    const bool deep = path->depth == CYCLE_PART_DEPTH;
    bool all = true;
    for (size_t i = 0; i < count; ++i) {
        if (!deep)
            path->steps[path->depth++] = array ? CYCLE_ELEMENT : i;
        all &= cycle_parts(
            c, array ? t.target : c->types[at - 1].field_types[i], parameter,
            path, element || array, hidden || deep || (array && element), out);
        if (!deep)
            --path->depth;
    }
    return all;
}

/* The ways in which parameter `inner` can lie inside `outer`. All spans of one
 * element type share their place already. */
static bool cycle_holds(const NLSemanticContext *c,
                        const NLFunctionEntry *function, size_t inner,
                        size_t outer, CycleParts *out)
{
    const NLTypeId in = function->parameters[inner];
    const NLTypeId of = function->parameters[outer];
    if (!cycle_range(c, in) || !cycle_range(c, of))
        return true;
    const NLSemanticTypeView o = c->types[of - 1].view;
    if (o.kind == NL_TYPE_REF && c->types[in - 1].view.kind == NL_TYPE_REF &&
        o.target == c->types[in - 1].view.target && outer > inner)
        return true;
    CyclePart path = {.holder = outer + 1};
    return cycle_parts(c, o.target, in, &path, o.kind == NL_TYPE_SPAN, false,
                       out);
}

/* A parameter that names all of what another one does holds nothing itself.
 * The other one holds it instead. */
static bool cycle_repeats(const NLSemanticContext *c,
                          const NLFunctionEntry *function,
                          const CyclePart *parts)
{
    for (size_t i = 0; i < function->count; ++i) {
        const size_t holder = parts[i].holder;
        if (!holder || !parts[holder - 1].holder || parts[holder - 1].depth)
            continue;
        const size_t outer = parts[holder - 1].holder;
        if (c->types[function->parameters[holder - 1] - 1].view.kind ==
                NL_TYPE_REF &&
            c->types[function->parameters[outer - 1] - 1].view.kind ==
                NL_TYPE_REF)
            return true;
    }
    return false;
}

static NLPlaceId cycle_root(const NLSemanticContext *c, NLPlaceId place)
{
    for (;;) {
        const NLSemanticPlaceView p = c->places[place - 1];
        if (p.parent_aggregate)
            place = p.parent_aggregate;
        else if (p.parent_sum)
            place = p.parent_sum;
        else
            return place;
    }
}

/* The body was not checked for an overlap that no formal place stands for, so
 * no call may have one. */
static bool cycle_arguments_covered(Check *check, NLSourceSpan span,
                                    const NLFunctionEntry *function,
                                    const NLCheckedNodeId *arguments)
{
    const NLSemanticContext *const c = check->context;
    for (size_t i = 0; i < function->count; ++i)
        for (size_t j = 0; j < function->count; ++j) {
            CycleParts parts = {0};
            if (i == j ||
                (!cycle_writes(c, function->parameters[i]) &&
                 !cycle_writes(c, function->parameters[j])) ||
                cycle_holds(c, function, i, j, &parts))
                continue;
            /* The caller of this body decides which objects these are. */
            nl_asked_caller(check->artifact);
            const NLSemanticValueView a =
                c->values[view(check, arguments[i])->results[0].value - 1];
            const NLSemanticValueView b =
                c->values[view(check, arguments[j])->results[0].value - 1];
            for (size_t k = 0; k < nl_sem_ref_count(a); ++k)
                for (size_t l = 0; l < nl_sem_ref_count(b); ++l)
                    if (cycle_root(c, nl_sem_ref_fact(a, k).place) ==
                        cycle_root(c, nl_sem_ref_fact(b, l).place)) {
                        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                             "RECURSIVE-OVERLAP",
                             "two arguments of a recursive function can name "
                             "parts of one object here, and one of them is "
                             "written; copy one of them into a local first");
                        return false;
                    }
        }
    return true;
}

/* The place of a parameter that lies inside what another one names. */
static NLValueId cycle_formal(Check *check, NLTypeId type, NLValueId holder,
                              const CyclePart *part, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    const NLSemanticTypeView t = c->types[type - 1].view;
    const NLSemanticValueView outer = c->values[holder - 1];
    const bool elements = c->types[outer.type - 1].view.kind == NL_TYPE_SPAN;
    NLPlaceId *places = malloc(NL_SEMANTIC_MAX_ENTRIES * sizeof(*places));
    NLPlaceId *next = malloc(NL_SEMANTIC_MAX_ENTRIES * sizeof(*next));
    NLValueId result = 0;
    size_t count = 0;
    NLScopeId scope;
    if (!places || !next) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, span);
        goto done;
    }
    for (; count < nl_sem_ref_count(outer); ++count)
        places[count] = nl_sem_ref_fact(outer, count).place;
    for (size_t i = 0; i < part->depth + elements; ++i) {
        const size_t step =
            elements && !i ? CYCLE_ELEMENT : part->steps[i - elements];
        size_t found = 0;
        for (size_t k = 0; k < count; ++k) {
            const NLSemanticPlaceView p = c->places[places[k] - 1];
            for (size_t f = 0; f < p.fixed_field_count; ++f)
                if (step == CYCLE_ELEMENT || step == f) {
                    if (found == NL_SEMANTIC_MAX_ENTRIES) {
                        (void)host(check, NL_CHECK_RESOURCE_LIMIT, span);
                        goto done;
                    }
                    next[found++] = p.fixed_fields[f];
                }
        }
        NLPlaceId *const last = places;
        places = next;
        next = last;
        count = found;
    }
    if (!host(check, nl_sem_new_scope(c, 0, true, &scope), span))
        goto done;
    NLSemanticValueView value = {.type = type};
    NLReferenceFacts *const several =
        count > 1 ? nl_list_draft_references(c, count) : NULL;
    if (!count || (count > 1 && !several)) {
        (void)host(check,
                   count ? NL_CHECK_OUT_OF_MEMORY : NL_CHECK_INTERNAL_ERROR,
                   span);
        goto done;
    }
    for (size_t i = 0; i < count; ++i) {
        const NLReferenceFacts ref = {.place = places[i],
                                      .incarnation =
                                          c->places[places[i] - 1].incarnation,
                                      .scope = scope,
                                      .provenance = NL_PROVENANCE_VALID,
                                      .readable = true,
                                      .writable = t.access == NL_ACCESS_WRITE};
        if (several)
            several[i] = ref;
        else
            value.reference = ref;
    }
    if (several) {
        value.references = several;
        value.reference_count = count;
    }
    if (t.kind == NL_TYPE_SPAN)
        nl_formal_span(c, &value);
    result = new_value(check, value, span);
done:
    free(places);
    free(next);
    return result;
}

/* For each two functions, whether a call in the first one names the second. */
static bool *cycle_calls(const NLSemanticContext *c)
{
    const size_t count = c->function_count;
    bool *const calls = calloc(count * count, sizeof(*calls));
    for (size_t i = 0; calls && i < count; ++i) {
        const NLFunctionBody *const body = c->functions[i].body;
        if (!body || body->foreign)
            continue;
        for (const NLSyntaxNode *n = body->syntax->nodes; n; n = n->owned_next)
            for (size_t j = 0; j < count; ++j)
                if (n->view.kind == NL_SYNTAX_EXPR_CALL &&
                    c->functions[j].body && !c->functions[j].body->foreign &&
                    nl_array4_word(body->source, n->view.data.call.callee,
                                   c->functions[j].name))
                    calls[i * count + j] = true;
    }
    return calls;
}

/* Marks the functions that the calls between them can enter again. */
static NLCheckStatus cycle_mark(NLSemanticContext *c)
{
    const size_t count = c->function_count;
    bool *const reach = calloc(count * count, sizeof(*reach));
    size_t *const stack = malloc(count * sizeof(*stack));
    bool *const calls = cycle_calls(c);
    const NLCheckStatus status =
        reach && stack && calls ? NL_CHECK_OK : NL_CHECK_OUT_OF_MEMORY;
    if (status != NL_CHECK_OK)
        goto done;
    for (size_t i = 0; i < count; ++i) {
        size_t depth = 0;
        stack[depth++] = i;
        while (depth) {
            const size_t at = stack[--depth];
            for (size_t j = 0; j < count; ++j)
                if (calls[at * count + j] && !reach[i * count + j]) {
                    reach[i * count + j] = true;
                    stack[depth++] = j;
                }
        }
    }
    for (size_t i = 0; i < count; ++i)
        for (size_t j = 0; j < count && !c->functions[i].cycle; ++j)
            if (reach[i * count + j] && reach[j * count + i])
                c->functions[i].cycle = j + 1;
    for (size_t i = 0; i < count; ++i)
        for (size_t j = 0; j < count; ++j)
            c->functions[i].enters_cycle |=
                reach[i * count + j] && c->functions[j].cycle;
done:
    free(reach);
    free(stack);
    free(calls);
    return status;
}

/* Lists all functions so that each one follows those that it calls. */
static size_t *callees_first(const NLSemanticContext *c)
{
    const size_t count = c->function_count;
    bool *const calls = cycle_calls(c);
    bool *const met = calloc(count, sizeof(*met));
    size_t *const order = malloc(count * sizeof(*order));
    size_t *const stack = malloc(count * sizeof(*stack));
    size_t *const next = calloc(count, sizeof(*next));
    size_t listed = 0;
    const bool ok = calls && met && order && stack && next;
    for (size_t i = 0; ok && i < count; ++i) {
        size_t depth = 0;
        if (met[i])
            continue;
        met[i] = true;
        stack[depth++] = i;
        while (depth) {
            const size_t at = stack[depth - 1];
            size_t *const j = &next[at];
            while (*j < count && (!calls[at * count + *j] || met[*j]))
                ++*j;
            if (*j == count) {
                order[listed++] = at + 1;
                --depth;
            } else {
                met[*j] = true;
                stack[depth++] = *j;
            }
        }
    }
    free(calls);
    free(met);
    free(stack);
    free(next);
    if (!ok) {
        free(order);
        return NULL;
    }
    return order;
}

#endif
