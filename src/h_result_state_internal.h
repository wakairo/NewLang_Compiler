#ifndef NEWLANG_H_RESULT_STATE_INTERNAL_H
#define NEWLANG_H_RESULT_STATE_INTERNAL_H
#include "function_body_internal.h"
#include "newlang/array4.h"
#include "source_internal.h"
#include "syntax_internal.h"

/* The existing custody result seal also freezes the CHECK-issued storage
 * consumed by a ptr IF. This is byte authentication, not another semantic
 * checker, world, graph, or authority issuer. Verify all array headers before
 * following their original pointed storage. No mutable string is strlen'd
 * during validation. Shared plan reference counts are deliberately excluded. */
typedef struct {
    NLFrozenCopy *out; /* written, or NULL where `in` is compared */
    NLFrozenReader in;
    struct HResultPlans *plans; /* notes each plan of a world read, or NULL */
    NLCheckStatus status;       /* reported if a write fails */
    size_t held;                /* of the next part to write */
    unsigned char part[NL_FROZEN_PART];
} HResultBytes;

static bool result_add(HResultBytes *s, const void *data, size_t count,
                       size_t width)
{
    const NLCheckStatus status = nl_frozen_add(s->out, data, count, width);
    if (status == NL_CHECK_OK)
        return true;
    s->status = status;
    return false;
}
static bool result_flush(HResultBytes *s)
{
    const size_t held = s->held;
    s->held = 0;
    return result_add(s, s->part, held, 1);
}
static bool result_array(HResultBytes *s, const void *data, size_t count,
                         size_t width)
{
    if (width && count > SIZE_MAX / width) {
        s->status = NL_CHECK_RESOURCE_LIMIT;
        return false;
    }
    const size_t size = count * width;
    if (!size)
        return true;
    if (!s->out)
        return nl_frozen_match(&s->in, data, size);
    if (!data)
        return false;
    if (size > sizeof(s->part) - s->held && !result_flush(s))
        return false;
    /* A long array begins a part, so that worlds have its parts in common. */
    if (size > sizeof(s->part))
        return result_add(s, data, count, width);
    memcpy(s->part + s->held, data, size);
    s->held += size;
    return true;
}
static bool result_bytes(HResultBytes *s, const void *data, size_t size)
{
    return result_array(s, data, 1, size);
}
/* Whether everything was written, or compared. */
static bool result_end(HResultBytes *s)
{
    return s->out ? result_flush(s) : nl_frozen_at_end(&s->in);
}

static bool result_string(HResultBytes *s, const char *text)
{
    size_t size = 0;
    if (!s->out) {
        if (!nl_frozen_read(&s->in, &size, sizeof(size)) ||
            (size == 0) != (text == NULL))
            return false;
    } else {
        if (text)
            size = strlen(text) + 1;
        if (!result_bytes(s, &size, sizeof(size)))
            return false;
    }
    return result_bytes(s, text, size);
}

static bool result_source(HResultBytes *s, const NLSource *source)
{
    if (!result_bytes(s, &source, sizeof(source)))
        return false;
    if (!source)
        return true;
    const NLSourceView storage = nl_source_storage_view(source);
    /* Allocation base/extent precede all reads of source bytes. */
    return result_bytes(s, &storage, sizeof(storage)) &&
           result_array(s, storage.bytes, storage.length, 1);
}
static bool result_syntax(HResultBytes *s, const NLSyntaxTree *tree)
{
    if (!result_bytes(s, &tree, sizeof(tree)))
        return false;
    if (!tree)
        return true;
    if (!result_bytes(s, tree, sizeof(*tree)))
        return false;
    const NLSyntaxNode *n = tree->nodes;
    for (size_t i = 0; i < tree->node_count; ++i) {
        if (!n || !result_bytes(s, n, sizeof(*n)))
            return false;
        n = n->owned_next; /* preceding authenticated header owns this edge */
    }
    return n == NULL;
}

/* What a plan consists of. It never changes, and every world of a CHECK names
 * the same plans, so one copy stands for all of them. */
static bool result_plan_bytes(HResultBytes *s, const NLFunctionBody *body)
{
    const size_t start = offsetof(NLFunctionBody, source);
    if (!result_bytes(s, (const unsigned char *)body + start,
                      sizeof(*body) - start) ||
        !result_source(s, body->source) || !result_syntax(s, body->syntax))
        return false;
    for (size_t j = 0; j < NL_SEMANTIC_MAX_PARAMETERS; ++j)
        if (!result_string(s, body->parameter_names[j]))
            return false;
    return true;
}
typedef struct {
    NLFunctionBody *body; /* retained, so that its address stays its own */
    NLFrozenCopy copy;
} HResultPlan;
typedef struct HResultPlans {
    HResultPlan *items;
    size_t count, capacity;
} HResultPlans;
static NLCheckStatus result_plan_add(HResultPlans *plans, NLFrozenParts *parts,
                                     NLFunctionBody *body)
{
    if (plans->count == plans->capacity) {
        const size_t capacity = plans->capacity ? 2 * plans->capacity : 8;
        HResultPlan *const items =
            realloc(plans->items, capacity * sizeof(*items));
        if (!items)
            return NL_CHECK_OUT_OF_MEMORY;
        plans->items = items;
        plans->capacity = capacity;
    }
    NLFrozenCopy copy;
    NLCheckStatus status = nl_frozen_begin(&copy, parts);
    if (status == NL_CHECK_OK) {
        HResultBytes state = {.out = &copy, .status = NL_CHECK_INTERNAL_ERROR};
        if (!result_plan_bytes(&state, body) || !result_end(&state))
            status = state.status;
    }
    if (status == NL_CHECK_OK)
        status = nl_body_retain(body);
    if (status != NL_CHECK_OK) {
        nl_frozen_release(&copy);
        return status;
    }
    plans->items[plans->count++] = (HResultPlan){body, copy};
    return NL_CHECK_OK;
}
static bool result_plan(HResultBytes *s, NLFrozenParts *parts,
                        NLFunctionBody *body)
{
    if (!s->plans)
        return true;
    for (size_t i = 0; i < s->plans->count; ++i)
        if (s->plans->items[i].body == body)
            return true;
    const NLCheckStatus status = result_plan_add(s->plans, parts, body);
    if (status == NL_CHECK_OK)
        return true;
    s->status = status;
    return false;
}
/* Every world that is compared names only these plans. */
static bool result_plans_valid(const HResultPlans *plans)
{
    for (size_t i = 0; i < plans->count; ++i) {
        HResultBytes state = {.in = {.copy = &plans->items[i].copy}};
        if (!result_plan_bytes(&state, plans->items[i].body) ||
            !result_end(&state))
            return false;
    }
    return true;
}
static void result_plans_release(HResultPlans *plans)
{
    for (size_t i = 0; i < plans->count; ++i) {
        nl_body_release(plans->items[i].body);
        nl_frozen_release(&plans->items[i].copy);
    }
    free(plans->items);
    *plans = (HResultPlans){0};
}
/* The world above names the plan that this source belongs to. */
static bool result_planned_source(const NLSemanticContext *c,
                                  const NLSource *source)
{
    for (size_t i = 0; i < c->function_count; ++i)
        if (c->functions[i].body && c->functions[i].body->source == source)
            return true;
    return false;
}
static bool result_world(HResultBytes *s, const NLSemanticContext *c)
{
    if (!c || !result_bytes(s, c, sizeof(*c)))
        return false;
#define ARRAY(member, count)                                                   \
    do {                                                                       \
        if (!result_array(s, c->member, c->count, sizeof(*c->member)))         \
            return false;                                                      \
    } while (0)
    /* Their bases/counts are authenticated by the context header above.
     * All pointed-element headers must match before the nested reads below. */
    ARRAY(types, type_count);
    ARRAY(bindings, binding_count);
    ARRAY(values, value_count);
    ARRAY(places, place_count);
    ARRAY(domains, domain_count);
    ARRAY(scopes, scope_count);
    ARRAY(functions, function_count);
    ARRAY(regions, region_count);
    ARRAY(occurrences, occurrence_count);
#undef ARRAY
    if (c->nominal_family) {
        const NLNominalFamily *family = c->nominal_family;
        const size_t start = offsetof(NLNominalFamily, name);
        if (!result_bytes(s, (const unsigned char *)family + start,
                          sizeof(*family) - start) ||
            !result_string(s, family->name) ||
            !result_string(s, family->formal))
            return false;
        for (size_t i = 0; i < NL_SEMANTIC_MAX_FIELDS; ++i)
            if (!result_string(s, family->fields[i].name))
                return false;
    }
    for (size_t i = 0; i < c->region_count; ++i)
        if (!result_array(s, c->regions[i].intervals, c->regions[i].count,
                          sizeof(*c->regions[i].intervals)))
            return false;
    for (size_t i = 0; i < c->type_count; ++i) {
        const NLTypeEntry *t = &c->types[i];
        if (!result_string(s, t->name))
            return false;
        for (size_t j = 0; j < NL_SEMANTIC_MAX_FIELDS; ++j)
            if (!result_string(s, t->field_names[j]))
                return false;
        for (size_t j = 0; j < NL_SEMANTIC_MAX_VARIANTS; ++j)
            if (!result_string(s, t->variant_names[j]))
                return false;
    }
    for (size_t i = 0; i < c->binding_count; ++i)
        if (!result_string(s, c->bindings[i].name))
            return false;
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *fn = &c->functions[i];
        if (!result_string(s, fn->name) ||
            (fn->parameters && !result_array(s, fn->parameters, fn->count,
                                             sizeof(*fn->parameters))))
            return false;
        /* The function entry above holds the address of the plan. */
        if (fn->body && !result_plan(s, c->frozen, fn->body))
            return false;
    }
    return true;
}

/* A whole-value result also uses the existing owned producer worlds and
 * the actual exit, where present. Compare owner pointers before reading
 * their storage, just as for an allocation arm or the main world. */
static bool result_transport_state(HResultBytes *s, const NLCheckedFragment *f,
                                   const NLSemanticContext *c)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    const NLTypeId type =
        root ? (root->terminates ? root->returned.type : root->type) : 0;
    if (!f->producer_entry && !f->producer_return &&
        !nl_transport_target(c, type))
        return true;
    if (!result_bytes(s, &f->producer_entry, sizeof(f->producer_entry)) ||
        !result_bytes(s, &f->producer_return, sizeof(f->producer_return)) ||
        !result_bytes(s, &f->function_target, sizeof(f->function_target)) ||
        !result_bytes(s, &f->exits, sizeof(f->exits)))
        return false;
    if ((f->producer_entry && !result_world(s, f->producer_entry)) ||
        (f->producer_return && !result_world(s, f->producer_return)))
        return false;
    const size_t count = nl_control_exits_count(f->exits);
    if (!result_bytes(s, &count, sizeof(count)))
        return false;
    for (size_t i = 0; i < count; ++i) {
        const NLControlExitView *exit = nl_control_exit_view(f->exits, i);
        if (!exit || !result_bytes(s, exit, sizeof(*exit)))
            return false;
        const NLSemanticContext *world =
            nl_control_state_context((NLControlState *)exit->state);
        if (!result_bytes(s, &world, sizeof(world)) || !result_world(s, world))
            return false;
    }
    return true;
}

/* What a fragment adds to the world `c` that the caller has read before it. */
static bool result_fragment(HResultBytes *s, const NLCheckedFragment *f,
                            const NLSemanticContext *c)
{
#define PART(x)                                                                \
    do {                                                                       \
        if (!result_bytes(s, &(x), sizeof(x)))                                 \
            return false;                                                      \
    } while (0)
    PART(f->if_parent);
    PART(f->if_parent_node);
    PART(f->if_arm_index);
    PART(f->result_match_parent);
    PART(f->result_match_node);
    PART(f->result_match_arm_index);
    PART(f->result_match_payload);
    PART(f->result_match_variant);
    PART(f->grant_parent);
    PART(f->branch_value_prefix);
    PART(f->branch_fact_prefix);
    /* The Array read's retained pre-arm world and original capture belong
     * to this same body. Authenticate their storage before following it. */
    PART(f->array4_binding);
    PART(f->array4_issued);
    PART(f->array4_world);
    PART(f->array4_more);
    PART(f->array4_read);
    PART(f->array4_read_world);
#undef PART
    return (result_planned_source(c, f->source)
                ? result_bytes(s, &f->source, sizeof(f->source))
                : result_source(s, f->source)) &&
           result_transport_state(s, f, c) &&
           (!f->array4_issued ||
            result_bytes(s, f->array4_issued, sizeof(*f->array4_issued))) &&
           (!f->array4_world || result_world(s, f->array4_world)) &&
           (!f->array4_read_world || result_world(s, f->array4_read_world));
}
#endif
